"""Build original indexed terrain, packed banks and a portable paint sandbox."""
import json, base64, random
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
OUT = HERE.parents[1]/'out/graphics-atlas/terrain'
OUT.mkdir(exist_ok=True, parents=True)
# Ink, shade, body, facet, surface, glint. Index 1 is reserved for white.
styles = [
 ('Grassland','earth','382038 804038 b86840 f0a858 58b840 c8f858','87ccef'),
 ('Forest','leaf','102838 184038 286048 409050 78c838 e0f870','578c85'),
 ('Sky heights','cap','502040 983848 d85850 f89068 f8c888 f8e8b8','86c6ed'),
 ('Night garden','bloom','181838 382058 583078 9850a8 e858a0 f8c878','252045'),
 ('Cave','rock','181830 303050 505878 7888a0 9898c8 c0d8f8','373452'),
 ('Flooded crystal maze','gem','101838 182858 285088 3078a8 28c8d8 98f8f0','12628b'),
 ('Ghost cellar','wood','201830 402838 704050 a06860 d09870 e8c890','544463'),
 ('Castle ruins','brick','181828 303048 505060 787880 a8a098 d8d0b8','625266'),
 ('Lava cave','lava','200f28 401830 682838 984038 f86020 f8d050','451523'),
 ('Mushroom grotto','gill','281838 582058 982868 d84878 f89880 f8d8a8','332249'),
 ('Forest-root hollow','root','201828 483028 785038 a07840 889838 d0d850','473e3c'),
 ('Jungle','vine','082838 105048 107058 18a068 78d848 f0f868','438f92'),
 ('Desert','sand','602838 a85038 d88040 e8a850 f8c868 f8e898','f1bb8a'),
 ('Frozen tundra','ice','182858 304878 4878b8 70b8e0 a0e8f8 e8f8f8','94b7da'),
 ('Volcanic','basalt','180f20 302038 503040 704048 c03828 f88830','73404a'),
 ('Mushroom forest','spore','301838 582840 984030 c86828 f8a028 f8e880','729685')]
DIR = [(0,-1),(1,0),(0,1),(-1,0),(1,-1),(1,1),(-1,1),(-1,-1)]
def norm(m):
    for i in range(4):
        if not (m>>i&1 and m>>((i+1)%4)&1):
            m &= ~(16<<i)
    return m
masks=sorted(set(map(norm,range(256))))
assert len(masks)==47
lookup=[masks.index(norm(i)) for i in range(256)]

def texture(kind,v):
    if kind.startswith('res_'):
        from materials import artwork
        return artwork(kind[4:],v)
    im=Image.new('P',(16,16),4)
    d=ImageDraw.Draw(im)
    r=random.Random(137+v)
    def stamp(x,y,rows):
        for j,row in enumerate(rows.split()):
            for i,c in enumerate(row):
                if c!='.': d.point((x+i,y+j),int(c))
    if kind in ('brick','wood'):
        for y in (0,8):
            x=(2 if y else 10)
            d.line((0,y,15,y),2)
            d.line((0,y+1,15,y+1),5)
            d.line((0,y+7,15,y+7),3)
            d.line((x,y,x,y+7),2)
            d.line((x+1,y+1,x+1,y+6),5)
            if kind=='wood':
                d.line((1,y+4,6,y+4,8,y+3,13,y+3),3)
                stamp(4+v*2,y+3,'.333. 34553 .333.')
                if v==0: stamp(12,y+4,'62 22')
            else:
                stamp(4+v*2,y+3,['...3 3.3.','33. ..3','.5 3.'][v])
                stamp(x-2,y+1,'32 .3')
    elif kind=='sand':
        for y in (2,9):
            d.line((0,y,4,y,7,y+2,11,y+2,15,y),3,2)
            d.line((0,y-1,4,y-1,7,y+1,11,y+1,15,y-1),5)
            stamp(2+3*v,y+4,'..55 3...')
    elif kind=='root':
        for x in (1,9):
            d.line((x,0,x,3,x+3,7,x+3,10,x,15),3,3)
            d.line((x+2,0,x+2,3,x+5,7,x+5,10,x+2,15),5)
        stamp(3+v*3,5,'..33. .3553 35243 34243 .343. ..3..')
    elif kind in ('rock','lava','basalt','ice','gem'):
        for x,y in [(0,1),(9,-3),(-4,10),(5,9),(13,6)]:
            k=r.randrange(3)
            d.polygon([(x,y+3),(x+3,y),(x+7,y),(x+8,y+4),(x+5,y+7),(x,y+6)],3)
            d.polygon([(x,y+3),(x+3,y),(x+7,y),(x+5,y+3+k),(x+1,y+5)],4)
            d.line((x,y+3,x+3,y,x+6,y),5)
        if kind in ('lava','basalt'):
            x=4+3*v
            d.line((x-2,2,x+2,5,x,8,x+4,11,x+3,13),2,3)
            d.line((x-2,2,x+2,5,x,8,x+4,11,x+3,13),6)
            if kind=='lava':stamp(x,5,'.7 77 7.')
        if kind in ('ice','gem') and v!=1:
            stamp(4+v*2,4,'..2.. .272. 21762 27652 27652 26532 .232. ..2..')
    elif kind=='vine':
        for y in (0,8):
            for x in (0,8):
                stamp(x,y,'...5555. ..554443 .5544433 55445443 54454433 4454333. 45333... 53......')
        if v==1:stamp(5,5,'..33... .3663.. 367663. .36663. ..333..')
    elif kind=='gill':
        for x in range(0,16,4):
            d.line((x,0,x+1,4,x+1,10,x,15),3)
            d.line((x+1,1,x+2,5,x+2,9,x+1,14),5)
        stamp(2+4*v,4,'.333. 37773 37663 .363. ..3..')
    elif kind=='spore':
        for x,y in [(2,1),(9,8),(2,12)]:
            stamp(x,y+r.randrange(2),'..55.. .5775. 571175 571175 .5775. ..33..')
        stamp(10-v,3,'75 53')
    elif kind=='leaf':
        for y in (0,6,12):
            for x in range(-4 if y==6 else 0,16,8):
                stamp(x,y+r.randrange(2),'..5555. .554443 5444433 444433. 44333.. 333....')
        if v==2:stamp(6,7,'..66. .674. 664..')
    elif kind=='cap':
        for x,y in [(2,3),(10,9),(1,13)]:
            stamp(x+r.randrange(2),y,'.777. 71177 71776 .666. .333.')
    else:
        for i in range(12):
            stamp(r.randrange(16),r.randrange(16),r.choice(['3','55','33','5 3']))
        for x,y in [[(1,8),(9,2)],[(6,10)],[(9,6),(2,1)]][v]:
            stamp(x,y,'.555. 54443 34433 .333.')
    return im

def frame(kind,v,m,base):
    if kind in ('res_bench','res_furnace'):
        return base
    im=base.copy()
    for y in range(16):
        for x in range(16):
            u,w=min(x,15-x),min(y,15-y)
            side=not m&(2 if x>=8 else 8)
            vert=not m&(4 if y>=8 else 1)
            diag=m&((32 if y>=8 else 16) if x>=8 else (64 if y>=8 else 128))
            top=y<8
            a,b=(u if side else 99),(w if vert else 99)
            if side and vert:
                # Trim outer corners without piercing any occupied seams.
                radius=1 if kind in ('wood','brick') else 3
                if u+w<radius:
                    im.putpixel((x,y),0)
                    continue
                a=min(a,u+w-radius)
            if not side and not vert and not diag:
                a=u+w+1
                if u==w==0:a=0
                if u>w:b=a
            c=im.getpixel((x,y))
            if min(a,b)==0:c=2
            elif kind.startswith('res_'):
                if min(a,b)==1:
                    c=5 if (b<=a and top) or (a<b and x<8) else 3
                if kind=='res_snow' and b<=3 and top:c=1
                if kind=='res_glass' and min(a,b)==1:c=7
            elif top and b<=a:
                t=(x+v*5)%16
                depth=[4,4,5,6,5,4,4,3,3,4,5,5,4,3,4,4][t]
                if kind in ('brick','wood','rock','basalt'):depth=3
                if kind=='sand':depth=4
                if b==1:c=7
                elif b<depth:c=6
                elif b==depth:c=3
                if kind in ('earth','leaf','root','bloom') and b==2 and t in (2,3,10):c=7
                if kind=='bloom' and 1<=t<=5 and 1<=b<=4:
                    c=int(['66166','61716','66166','33633'][b-1][t-1])
                if kind in ('cap','gill','spore') and t in (4,5,6,12,13) and b==2:c=1
                if kind=='ice' and b==2:c=1
                if kind=='gem' and b==2 and t%5==1:c=7
            elif a<b:
                if a==1:c=5 if x<8 else 3
                elif a==2 and x>=8:c=3
                if kind in ('lava','ice','gem') and a==1:c=6
            elif b==1:c=3
            elif b==2 and (x+v)%5<3:c=3
            im.putpixel((x,y),c)
    return im

def encode(tile):
    rows=[sum(((tile[y*8+x]>>p)&1)<<(7-x) for x in range(8)) for y in range(8) for p in range(3)]
    return bytes([n for i,n in enumerate(rows) if i%3!=2]+rows[2::3])

def pack(name,kind,colors,sky,root=OUT):
    folder=root/name.lower().replace(' ','-')
    folder.mkdir(exist_ok=True,parents=True)
    pal=[tuple(bytes.fromhex(c)) for c in ('000000 f8f8f8 '+colors).split()]
    pal=[tuple(n&248 for n in rgb) for rgb in pal]
    palette=[n for rgb in pal for n in rgb]
    tiles={}
    blocks={}
    sheet=Image.new('P',(256,144))
    sheet.putpalette(palette)
    for v in range(3):
        base=texture(kind,v)
        for i,m in enumerate(masks):
            f=frame(kind,v,m,base)
            idx=v*47+i
            sheet.paste(f,(idx%16*16,idx//16*16))
            entries=[]
            for x,y in [(0,0),(0,8),(8,0),(8,8)]:
                tile=f.crop((x,y,x+8,y+8)).tobytes()
                slot=tiles.setdefault(tile,len(tiles))
                entries.append(dict(tile=f'{256+slot:03X}',pal=4,h=False,v=False))
            blocks[f'{256+idx:03X}']=entries
    assert len(tiles)<=256
    bank=Image.new('P',(128,128))
    bank.putpalette(palette)
    raw=bytearray(6144)
    for tile,i in tiles.items():
        bank.paste(Image.frombytes('P',(8,8),tile),(i%16*8,i//16*8))
        raw[24*i:24*i+24]=encode(tile)
    for j in range(2):
        stem=folder/f'FG{3+j}'
        bank.crop((0,j*64,128,j*64+64)).save(stem.with_suffix('.png'),transparency=0)
        stem.with_suffix('.3bpp').write_bytes(raw[j*3072:j*3072+3072])
    sheet.save(folder/'terrain.png',transparency=0)
    data=dict(name=name,gfx=['14','17','FG3','FG4'],palette_row=4,palette_patch=pal[1:],blocks=blocks,
              mask_to_frame=lookup,variant_stride=47,block_base=256,used_tiles=len(tiles))
    (folder/'map16.json').write_text(json.dumps(data,indent=1))
    print(name,len(tiles))
    return dict(name=name,sky='#'+sky,src='data:image/png;base64,'+base64.b64encode((folder/'terrain.png').read_bytes()).decode())

if __name__=='__main__':
    (OUT/'terrain.h').write_text("""#ifndef TERRAIN_H
#define TERRAIN_H
#include <stdint.h>
/* Bits 0..7 represent solid N E S W NE SE SW NW. */
static inline uint16_t terrain_frame(uint8_t mask, int32_t x, int32_t y) {
  static const uint8_t frames[256] = {
""" + ''.join('    '+','.join(map(str,lookup[i:i+16]))+',\n' for i in range(0,256,16)) + """  };
  uint32_t h = (uint32_t)x * 0x9e3779b1u ^ (uint32_t)y * 0x85ebca77u;
  h ^= h >> 16;
  h *= 0x7feb352du;
  h ^= h >> 15;
  return frames[mask] + 47u * (h % 3u);
}
#endif
""")
    packs=[pack(*s) for s in styles]
    page=(HERE/'editor.html').read_text().replace('/*DATA*/',json.dumps([packs,lookup,DIR]))
    (OUT/'index.html').write_text(page)
