"""Material registry and original indexed resource art."""
from build import pack, OUT, HERE, styles, texture, lookup, DIR
from PIL import Image,ImageDraw,ImageFont
import json,base64,subprocess

ROOT=OUT/'resources'
# name, style, tones, hardness. IDs match OwMat and OwItem.
rock='181828 303048 505878 7888a0 '
rows={
1:('Grass','earth',styles[0][2],8),
2:('Dirt','res_dirt',styles[0][2],8),
3:('Stone','rock',styles[4][2],20),
4:('Sand','sand',styles[12][2],6),
5:('Gravel','res_gravel','282030 504850 787070 a09888 c0b098 e8d8c0',10),
6:('Clay','res_clay','501830 803838 b05038 e07850 f89868 f8b888',10),
7:('Mud','res_mud','201820 382028 583830 805038 a07848 c8a060',8),
8:('Snow','res_snow','384870 7098c8 b8d8f8 e0f0f8 c8e0f8 e8f8f8',6),
9:('Ice','res_ice','182858 3058a8 4890c8 70c0e8 98e0f8 d8f8f8',14),
10:('Copper ore','res_copper',rock+'d85820 f8a058',30),
11:('Iron ore','res_iron',rock+'988888 d0c0a8',40),
12:('Silver ore','res_silver',rock+'80a8d8 d8f0f8',50),
13:('Gold ore','res_gold',rock+'e89008 f8e848',60),
14:('Gem','res_gem',rock+'089888 38f8d8',80),
15:('Bedrock','res_bedrock','080818 181828 282838 484860 606078 9898b0',0),
19:('Coal','res_coal',rock+'080810 90b8d8',25),
23:('Wood','res_wood','301820 582830 904828 d89040 b86830 f0b858',16),
24:('Crafting bench','res_bench','281828 603028 985030 d08038 f8b850 b0d0e0',15),
25:('Furnace','res_furnace','181020 382838 584858 908898 e84810 f8c030',15),
26:('Brick','brick','381830 702830 b84030 d86848 e88058 f8a070',15),
27:('Glass','res_glass','285078 387898 68a8c8 88c8e0 a0d8f0 d8f8f8',15),
31:('Nova ore','res_nova',rock+'9830f0 f890e8',90)}
depths=[(130,250),(180,350),(250,450),(330,500),(420,500)]
def artwork(k,v):
    im=Image.new('P',(16,16),4)
    d=ImageDraw.Draw(im)
    def stamp(x,y,rows):
        for j,row in enumerate(rows.split()):
            for i,c in enumerate(row):
                if c!='.':d.point((x+i,y+j),int(c))
    if k=='dirt':return texture('earth',v)
    if k=='gravel':
        for j in range(4):
            for i in range(4):
                stamp(4*i,4*j,['.55. 5643 4433 .33.','.3.. 353. 33..','...5 .553 .33.'][(i+j*j+v)%3])
    elif k in ('clay','mud'):
        for y in [1,6,11]:
            x=(y+v*3)%8
            if k=='clay':
                d.line((0,y,4,y,6,y+1,13,y+1,15,y),3)
                d.line((x,y+2,x+4,y+2,x+6,y+1),5)
            else:
                stamp(x,y,'.55555.. 53333353 .333333.')
                stamp((x+8)%15,y+2,'66 53')
    elif k=='wood':
        # The furrows return to the same columns at both ends of every log.
        for i,x in enumerate((1,6,12)):
            bend=(i+v)%3
            y=(3,7,5)[bend]
            dx=(1,-1,1)[bend]
            for j in range(16):
                a=x+(dx if y<=j<y+5 else 0)
                if bend==2 and 1<=j<4:
                    continue
                d.point((a,j),3)
                if bend==0 and 5<=j<=11:
                    d.point((a-1,j),3)
                if bend!=1 or j<10 or j==15:
                    d.point((a+1,j),5)
                if y-2<=j<y+2:
                    d.point((a+2,j),6)
                if y+1<=j<y+4:
                    d.point((a+1,j),7)
        stamp((9,3,4)[v],(8,3,9)[v],'..3 .35 .35 35. 3..')
        if v!=1:
            stamp(4 if v==0 else 9,4 if v==0 else 7,
                  '..35.. .3445. 345435 343235 343235 .3335. ..55..')
    elif k=='snow':
        d.rectangle((0,0,15,15),5)
        for x,y in [(1,3),(7,10),(10,2)]:
            stamp(x,y+v,'..111. .11111 11444. .44...')
    elif k in ('ice','glass'):
        if k=='glass':
            d.rectangle((0,0,15,15),0)
            d.rectangle((0,0,15,15),outline=5)
        for a in [-9,3+v,7+v,16]:
            d.line((a,15,a+15,0),7 if k=='ice' else 1,2 if a==3+v else 1)
        if k=='ice':stamp(3+v*3,5,'..7.. ..1.. 71117 ..1.. ..7..')
    elif k=='bedrock':
        for y in [0,8]:
            for x in range(-4 if y else 0,16,8):
                stamp(x,y,'..2222.. .255552. 25444432 24433432 24322432 23433332 .233332. ..2222..')
    elif k=='bench':
        im.paste(0,(0,0,16,16))
        stamp(0,0,'..........222... ...222.222772... ...2722277772... ...2222222222... 2222222222222222 2666666666666662 2544455554444552 2222222222222222 .27523333332752. .25422222222542. .2542......2542. .25422222222542. .25445555554442. .24322222222432. .2432......2432. .2222......2222.')
    elif k=='furnace':
        im.paste(0,(0,0,16,16))
        stamp(0,0,'..222222222222.. .25555555555552. 2544434444344432 2333333333333332 2544522222254452 2445223333225442 2432232222322342 2332222272222332 2542222676222452 2442266676262442 2432676777662342 2332677717762332 2222222222222222 2554554554554552 2343343343343342 2222222222222222')
    else:
        im=texture('rock',v)
        d=ImageDraw.Draw(im)
        if k in ('coal','nova'):
            # Keep the large facet and the chip clear of the two-pixel air rim.
            big,small,chip={
              'coal':('..2222. .277322 2733362 2336662 266662. .2222..',
                      '.222. 27732 23662 26662 .222.', '.22 276 262 .2.'),
              'nova':('...2... ..2722. .271762 2711162 2671762 .26662. ..222..',
                      '..22. .2712 27172 27662 .262. ..2..', '.2. 272 262 .2.')
            }[k]
            for (x,y),shape in zip([((2,2),(9,8),(3,10)),
                                    ((7,2),(2,8),(10,10)),
                                    ((3,7),(9,2),(2,2))][v],(big,small,chip)):
                stamp(x,y,shape)
            return im
        nugget={
          'copper':'.222. 27762 27662 2662. .22..',
          'iron':'..2222 .27772 277662 26662. 2222..',
          'silver':'...22 ..272 .2712 21762 2762. 262.. .2...',
          'gold':'.222. 27172 27762 26662 .222.',
          'gem':'..2.. .272. 27172 21762 27662 .262. ..2..'}[k]
        for x,y in [[(2,3),(9,8)],[(3,8),(8,2)],[(5,5),(10,9)]][v]:
            stamp(x,y,nugget)
        stamp([9,2,2][v],[2,2,10][v],'.22 276 .62')
    return im

def masks():
    data=json.loads(subprocess.check_output(['node',str(HERE/'masks.cjs')]))
    raw=bytes(data.pop('bytes'))
    assert len(raw)==56*3*4*8*8
    (ROOT/'transition-masks.bin').write_bytes(raw)
    (ROOT/'transition-masks.json').write_text(json.dumps(data,indent=2))
    sheet=Image.new('1',(192,56*32))
    for i in range(len(raw)//8):
        tile=Image.frombytes('1',(8,8),raw[i*8:i*8+8])
        sheet.paste(tile,((i//32%3*8+i%8)*8,(i//96*4+i//8%4)*8))
    sheet.save(ROOT/'transition-masks.png')

def generate():
    assets=[]
    registry={0:dict(name='Air',source='empty')}
    for i,(name,kind,pal,hardness) in rows.items():
        p=pack(name,kind,pal,'81bbdd',ROOT)
        info=dict(name=name,source='placed' if 24<=i<=27 else 'generated',hardness=hardness,
                  min_pick=None if i==15 else ['none','copper','iron','silver','gold'][max(0,i-10) if i<=14 else 0],
                  folder=name.lower().replace(' ','-'))
        if 10<=i<=14:info['rows']=depths[i-10]
        if i==15:info['rows']=[508,511]
        if i==31:info.update(rows=[450,507],min_pick='gold')
        registry[i]=info
        palette=json.loads((ROOT/info['folder']/'map16.json').read_text())['palette_patch']
        assets.append(dict(id=i,**info,src=p['src'],palette=palette))
    (ROOT/'registry.json').write_text(json.dumps(registry,indent=2))
    masks()
    if not (HERE/'sample.bin').exists():
        return
    sample=(HERE/'sample.bin').read_bytes()
    assert len(sample)==1024*512 and set(sample)==set(range(16))
    assert set(sample[508*1024:])=={15} and 15 not in sample[:508*1024]
    for i,(a,b) in enumerate(depths,10):
        assert a<=sample.index(i)//1024<=sample.rindex(i)//1024<=b
    page=(HERE/'resources.html').read_text().replace('/*DATA*/',json.dumps([assets,lookup,DIR,base64.b64encode(sample).decode()]))
    blend=(HERE/'blend.js').read_text()
    (ROOT/'index.html').write_text(page.replace('/*BLEND*/',blend))
if __name__=='__main__':generate()
