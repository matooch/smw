from build import *

def check(folder):
    data=json.loads((folder/'map16.json').read_text())
    assert data['used_tiles']<=64, folder
    sheet=Image.open(folder/'terrain.png')
    assert sheet.mode=='P' and sheet.size==(256,144)
    decoded=[]
    for stem in ('FG3','FG4'):
        png=Image.open(folder/(stem+'.png'))
        raw=(folder/(stem+'.3bpp')).read_bytes()
        assert png.size==(128,64) and png.mode=='P' and png.getextrema()[1]<=7 and len(raw)==3072
        for i in range(128):
            t=raw[i*24:i*24+24]
            buf=bytes(sum(((t[j]>>(7-x))&1)<<p for p,j in enumerate((2*y,2*y+1,16+y))) for y in range(8) for x in range(8))
            a,b=i%16*8,i//16*8
            assert buf==png.crop((a,b,a+8,b+8)).tobytes()
            decoded.append(buf)
    for m in range(256):
        idx=data['mask_to_frame'][m]
        assert masks[idx]&15==m&15
        for i in range(4):
            assert bool(masks[idx]&(16<<i))==all(m&(1<<k) for k in (i,(i+1)%4,i+4))
        for v in range(3):
            n=idx+v*47
            a,b=n%16*16,n//16*16
            tile=sheet.crop((a,b,a+16,b+16))
            for q,(x,y) in zip(data['blocks'][f'{256+n:03X}'],[(0,0),(0,8),(8,0),(8,8)],strict=True):
                assert q['pal']==4 and decoded[int(q['tile'],16)-256]==tile.crop((x,y,x+8,y+8)).tobytes()
            for i,(dx,dy) in enumerate(DIR[:4]):
                if m&(1<<i) and folder.name not in ('crafting-bench','furnace'):
                    assert all(tile.getpixel((k if not dx else (15 if dx>0 else 0),k if not dy else (15 if dy>0 else 0))) for k in range(16))
    return sheet.convert('RGBA')

board=Image.new('RGB',(1260,1080),'#10141c')
d=ImageDraw.Draw(board)
font=ImageFont.truetype('/System/Library/Fonts/Helvetica.ttc',19)
for j,(name,kind,pal,sky) in enumerate(styles):
    sh=check(OUT/name.lower().replace(' ','-'))
    bx,by=18+310*(j%4),12+266*(j//4)
    d.text((bx,by),name,font=font,fill='white')
    scene=Image.new('RGB',(96,72),'#'+sky)
    def solid(x,y):
        return 0<=x<6 and 0<=y<5 and (y>=[2,2,1,1,1,3][x] or (x==0 and y==0)) and (x,y) not in [(2,4),(2,3),(3,3)]
    for y in range(5):
        for x in range(6):
            if solid(x,y):
                m=sum(1<<i for i,(dx,dy) in enumerate(DIR) if solid(x+dx,y+dy))
                n=lookup[m]+47*((x*7+y*5+x*y)%3)
                a,b=n%16*16,n//16*16
                tile=sh.crop((a,b,a+16,b+16))
                scene.paste(tile,(16*x,16*y),tile)
    board.paste(scene.resize((288,216),Image.Resampling.NEAREST),(bx,by+31))
board.save(OUT/'overview.png')
print('Passed all masks, variations, bank round trips and Map16 reconstructions')

from materials import ROOT,rows
order=[1,2,4,8,3,5,6,7,9,15,10,11,12,13,14,19,23,31,26,27,24,25]
assert set(order)==set(rows)
board=Image.new('RGB',(1040,20+180*((len(order)+4)//5)),'#10141c')
d=ImageDraw.Draw(board)
for j,i in enumerate(order):
    name=rows[i][0]
    sh=check(ROOT/name.lower().replace(' ','-'))
    bx,by=20+204*(j%5),16+180*(j//5)
    d.text((bx,by),name,font=font,fill='white')
    scene=Image.new('RGB',(48,32),'#222937')
    for y in range(2):
        for x in range(3):
            if i in (24,25) and (y or x!=1):continue
            m=sum(1<<j for j,(u,v) in enumerate(DIR) if 0<=x+u<3 and 0<=y+v<2)
            n=lookup[m]+47*((x+y)%3)
            a,b=n%16*16,n//16*16
            tile=sh.crop((a,b,a+16,b+16))
            scene.paste(tile,(16*x,16*y if i<24 or i>25 else 8),tile)
    board.paste(scene.resize((180,120),Image.Resampling.NEAREST),(bx,by+31))
board.save(ROOT/'overview.png')
print(f'{len(rows)} resource and construction sets passed')
