"""Cinder • A full 18-second skull animation.
Run with python3 caveira.py. The player requires pygame (python3 -m pip install pygame).
Space pauses, C toggles the LAN and terminal eye symbols, Q quits. Try --scale 2.
"""
from math import sin, cos, pi, exp
W, H = 280,350
TAU=pi*2
# The digits here describe the amount of ink in each small type cell.
# Dots are empty. Each half of the face is 24 columns from temple to nose.
BONE = [
#012345678901234567890123  4   8   12  16  20  24
('..................122333','3','..................111122'), # 0
('..............2333444444','4','..............1222222333'),
('...........2334444555555','5','...........2223323233444'),
('.........334455566666666','6','.........233334344444445'),
('.......34455667889999987','7','.......23344445554545555'),
('......34567899abbbbcba98','8','......234555666676666655'),
('.....346789bcdddcccbba98','8','.....2344556778888766655'),
('....345679bddeecdcbbb987','7','....3344556789aaa9866655'),
('...3455789abccccba998765','6','...233345667899aa9865544'),
('...34446788aaaa998765544','5','...233344566677887654444'),
('..2344445666777765644345','5','..2233444445555443433334'), #10
('..2233222333443333434655','5','..2332112233333333343444'),
('..2233545678999977653345','4','..2333444555556544433344'),
('..345899bccbbba999876533','4','..3345799aaaa99a87766433'),
('..47886432.....23479a985','5','..45765432.....223467865'),
('..4764.............258a9','7','..5653.............24898'),#15
('..562...............1468','8','..452...............1457'),
('..63..................46','8','..43..................45'),
('..64..................35','8','..53..................34'),
('..75.................247','7','..54..................36'),
('..775...............2468','5','..663...............2357'),#20
('.579987654322234455689a6','2','.46788554322222344456784'),
('.79aaaa99aaaaa998889984.','.','.35789aaaaaaaa999887762.'),
('..65445677889887778883..','.','..44434567888876667774..'),
('...32...3455676667784...','.','...32...2345555556673...'),
('...........345677874...1','1','...........245555754...1'),#25
('............334456654333','3','............334555544333'),
('.............22233334443','3','.............22333334443'),
]
HORN=[
 (0,4,'7'),(1,3,'a6'),(2,2,'a6'),(3,1,'b74'),(4,1,'983'),
 (5,1,'8763'),(6,1,'7a751'),(7,2,'68b854'),(8,3,'2699743'),(9,4,'14688542'),(10,6,'346543'),(11,8,'132')
]
# Jawbone remains separate from the teeth, so the mouth can open.
CHIN=[
('..........33............','.'),('..........462...........','.'),
('..........5732..........','.'),('...........5632.........','.'),
('............764334456665','6'),('.............46888789887','8'),
('...............467899989','9'),('.................2345566','7'),
('....................2334','4')]
FISSURE=[
 (0,32,'1..'),(1,32,'1.4'),(2,31,'1..6'),(3,30,'2..9'),
 (4,29,'..a3'),(5,27,'1..b2'),(6,26,'..a4'),(7,25,'..b3'),
 (8,24,'...73'),(9,23,'1..73'),(10,23,'..62'),(11,24,'.3')]
# A small, square-cornered three-by-five terminal typeface.
TYPE = ('111101101101111','010110010010111')
FONT=[[(i%3-1,i//3-2) for i,b in enumerate(mask) if b=='1'] for mask in TYPE]
EMBER='000000 24090c 380c0e 4d1012 651517 7e211e 95372a b2583e c18458 c89c71 d7b086 e1c49f e4cfa9 efdcb4 f5e8c7 fff4d8'.split()
LIME='000000 102811 183e19 23531c 34691e 408123 519427 64a42f 76b63f 88c643 96d445 aada52 bce65e c9f67a d8ff83 e3ffa5'.split()
def color_table(colors):
    return [bytes.fromhex(c) for c in colors]
PALETTES = [color_table(EMBER),color_table(LIME)]
def read_art():
    cap=[]
    for y, (left,mid,right) in enumerate(BONE):
        assert len(left)==len(right)==24, (y,len(left),len(right))
        cap.append(list(left+mid+right[::-1]))
    for y,x,pat in FISSURE:
        cap[y][x:x+len(pat)] = list(pat)
    for y,x,pat in [(6,30,'1..52'),(7,28,'..62'),(8,27,'.62'),(9,26,'.3'),(8,14,'4'),(7,12,'35'),(14,16,'1')]:
        cap[y][x:x+len(pat)]=list(pat)
    return cap
CAP=read_art()
def fixed(x,y):
    return ((x*1531+y*193+1207) * (1709+x*2333+y*3373))%7919
def design(green):
    cells=[]
    def add(i,j,tone,part=0,depth=0,bias=0):
        if tone=='.':return
        n=fixed(round(i*11),round(j*11))
        q=max(1,min(15,int(tone,16)+bias+(n%7==0)-(n%4==0)))
        cells.append((i-24,j,q,n//15%2,part,depth))
    for j,row in enumerate(CAP):
        for i,q in enumerate(row):
            add(i,j,q,0,0)
    for sign in (-1,1):
        # The thin bridge above the hinge and a pair of curling hornlets.
        for j,s in enumerate(['22','232','342','452','361','45','46','35','23','23','13']):
            for off,v in enumerate(s): add(24+sign*(14-off-.051*j),24+j,v,1,-.5)
        if not green:
            for j,i,pat in HORN:
                for off,v in enumerate(pat):add(24+sign*(23.18-i-off),j-.67,v,3,.2)
        # Irregular paired incisors. Gaps are cut into the silhouette.
        for k,(x,height,b) in enumerate([(1.66,3,0),(4.88,3,0),(7.94,3,-1),(10.64,3,-1)]):
            rise=.012*x*x
            for m in range(height):
                for v in (-.5,.5):
                    u=(x+v*(1 if k<3 else .8))
                    add(24+sign*u,27.91+m*.91-rise,('cdd' if sign*v<0 else '9ab')[m],1,1,b)
                    add(24+sign*u*.934,31.04+m*.90-rise*.58,('edb' if sign*v<0 else 'cb8')[m],2,1,b)
    for j,(half,mid) in enumerate(CHIN):
        for i,v in enumerate(half+mid+half[::-1]):
            add(i,j+29.21,v,2,.17)
    return sorted(cells,key=lambda cell: cell[5]==1)
FORMS=(design(False),design(True))

# Side portrait, facing left. Coordinates are relative to column 28.
LEFT = [
(21,"11223334444333332211"),
(16,"123344555555554444444333322211"),
(13,"23345556777888887777766554444333221"),
(10,"224456788999aaa99998888877666.554443221"),
(9,"23456789aabbcccbbaaa999888861.65554433222"),
(8,"2456789abccddccbbbbaa9999982.77555544433221"),
(7,"345689abcddcbbbbaaaaaaaa9971.665555554443322"),
(6,"3556789bbbbbba998888889987.8655555554444443222"),
(5,"4556789aabb9987766666778872.6555444444444443321"),
(4,"4567889999877655443344556661.5444444444444433321"),
(4,"5678888876554432222223334554.65555444445554433221"),
(4,"45666555543222111111112233541.65554445555444433221"),
(3,"45677765432211....111112233545.65544554444444333221"),
(2,"68aba98876432.......11112234554.5655554444444333321"),
(2,"76544568a97631...........1234443.555444444443333221"),
(3,"4....1468a8742...........12234356.55444444433332211"),
(3,"......1268a851...........123344336.5454444433333211"),
(3,".......24799731.........12223333336.54444433333221"),
(3,".......13589a6431.....11234454333346.544333333221"),
(2,"3.......2479a976432223445567543333345.54333333221"),
(1,"74.......4689aa9a987766555554323333346.433333221"),
(1,"7643...1579aa99876655433222122333223336.3333221"),
(3,"45677889a998775432221.....23344322333335.3321"),
(4,"4677889876544321..........344653233333334.21"),
(4,".36778765543221..........135565411234443321"),
(3,".267887655443221.........1356754111123321"),
(3,".5666666555565432........24667531....11"),
(3,".3344543344534332.......135776431"),
(3,".cb.ac.ab.98.86.75....12346665431"),
(3,".dd.cb.ba.98.76.64...123466765431"),
(4,".b9.a9.87.65.......12345566754321"),
(5,".eb.b9.98.86.74...23456778874321"),
(5,".db.ba.99.88.732334567899986421"),
(5,".a9.98.7756644455667899875432"),
(5,".5688877667777788999765432"),
(5,".578a99999888876554432"),
(6,".5689a98766544321"),
(7,".234555432"),
]

"""Occipital view of Cinder. Each hex digit sets the ink for one type cell."""
BACK = [
    "..................122332.222111..................",
    "..............2334455662.2443332221..............",
    "...........34566778899982.255444333322...........",
    ".........45667889999993.5556555544443322.........",
    ".......456889abbcba998872.7655555544443322.......",
    "......45689abccdcbba9887.355555555544443332......",
    ".....4569bbcccddbbbaa9973.555556555444433322.....",
    "....4569aabcccccbbaaa982.75556666555544433322....",
    "...3568aabbbccbbbba998877.35555566555444333321...",
    "...4678aaabbbbaaa9998763.535555555555444433322...",
    "..34578999aaaa999998862.71355555555544443333221..",
    "..3567889999988888754.9676.12455555444443333221..",
    "..34567888988887763.87778557.225555444443343321..",
    ".2355677777776655.878899854445.32555444433433211.",
    ".24556666766663.7689999885544446.245443333333221.",
    ".234566666654.95678888877554554336.1254333332211.",
    ".23455555563.8567888877775554444337.224333333221.",
    ".234555545.84556667777766455444443335.3133332211.",
    ".13444433.7566666666666564444444333336.222233211.",
    "..24424.96666555565555556544443333333336.112221..",
    "..2353.84454444455568899a88765433332222227.2221..",
    "...2432222334556778998647434555665543222111221...",
    "...2621356667655544432368542223333344554221231...",
    "....57312234333333334567855443322222222211242....",
    "....47342112334444345677765443332222211123252....",
    ".....588521123344444566664444333222211123553.....",
    "......4753..1233333344545343333222211..2453......",
    ".......4622111...122233333322111...1111233.......",
    ".........216621...................123312.........",
    ".........257631...................124421.........",
    ".........258642...................123421.........",
    ".........23765311...............11234321.........",
    "..........24677532111111111111112344321..........",
    "...........245687543333322222233445321...........",
    "............2456677655454333444554321............",
    "..............234566676655555543321..............",
    ".................233445554433321.................",
    "....................122232211....................",
]

# Sixteen shades of each colour share one indexed bitmap.
FPS, SECONDS = 20,18
def smooth(p):
    p=max(0.,min(1.,p))
    return p*p*(3-2*p)

def scene(t):
    if t < 1.65: return 0
    if t < 8.70: return 1
    if t < 10.45: return 2
    if t < 11.95: return 3
    if t < 12.85: return 2
    if t < 16.45: return 1
    return 0

def ignition(t):
    heat=0
    spans=[(1.65,8.7),(12.85,16.45)]
    for start,stop in spans:
        up=smooth((t-start)/.63)
        down=smooth((t-stop)/.60)
        heat+=up-down
    return heat

BEATS=[(2.52,.27,3.8),(3.14,.20,2.2),
           (3.68,.21,2.8),(6.57,.30,4.3),
           (7.24,.22,2.7),(7.91,.33,3.9),
           (13.55,.23,3.1),(14.12,.18,2.0),
           (15.37,.41,4.5),(16.01,.19,2.4)]

def hinge(t):
    lift = 0
    for center, size, amp in BEATS:
        d = (t - center) / size
        pulse = exp(-d*d)
        lift += amp * pulse
    return lift

def spin(t):
    start = 4.02
    duration = 2.36
    phase = (t - start) / duration
    lead = smooth(phase)
    degrees = 360 * lead
    return degrees

def flicker(u, a, side):
    wav = 4.15*u + side*1.2
    size = 1.39 + .43*sin(wav+7*a)
    size += .45*(1+sin(wav*2+11*a))
    tip = 2.57 + 1.8*sin(wav*1.53-8*a)
    size += tip*(1-abs(u))
    size += .75*cos(wav*4-17*a)
    return size*.86

# Corresponding landmarks for the silhouette, orbital rim, temple and vault.
# The turn uses in-between drawings, with a separate pass for the horn tips.
def keyset(entries):
    rows=[{} for y in range(38)]
    for x,y,light,digit,*_ in entries:
        if 0<=round(y)<38:
            rows[round(y)][round(x)]=(x,y,light,digit)
    return [sorted(row.values()) for row in rows]

FRONT=keyset(FORMS[True])
def portrait(lines,origin):
    cells=[]
    for j,row in enumerate(lines):
        for i,ink in enumerate(row):
            if ink=='.': continue
            seed=fixed(i,j)
            cells.append((i-origin,j,max(1,int(ink,16)+(seed%8==1)-(seed%5==2)),seed//97%2))
    return keyset(cells)
PROFILE=portrait(['.'*n+row for n,row in LEFT],28)
REAR=portrait(BACK,24)
def lerp(a,b,u):
    return a+(b-a)*u

def tween(rows,targets,u,start,end,flip,stage):
    # Each landmark travels with a row of type. Vary the number of type
    # cells to avoid crowding at the turns of the silhouette.
    for y,(row,dest) in enumerate(zip(rows,targets)):
        mouth=smooth((y-22)/6)
        a,b,hi=start
        c,d,hh=end
        xa=[lerp(x,z,mouth) for x,z in zip(a,b)]
        xb=[lerp(x,z,mouth) for x,z in zip(c,d)]
        for i in range(len(xa)-1):
            aa,ab=xa[i:i+2];ba,bb=xb[i:i+2]
            n=round(lerp(ab-aa,bb-ba,u))
            for j in range(n):
                frac=(j+.5)/n
                x1=lerp(aa,ab,frac);x2=lerp(ba,bb,frac)
                src=hi[y].get(round(-x1 if flip<0 and stage==0 else x1))
                dst=hh[y].get(round(-x2 if flip<0 and stage==1 else x2))
                if not src and not dst:continue
                q=lerp(x1,x2,u)
                # Stagger exposed strokes by one or two frames.
                chance=fixed(i*20+j,y)/7919
                mix=smooth((u-.16-.21*chance)/.48)
                if i==0 and stage==0:mix=smooth((u-.58)/.4)
                if i==len(xa)-2 and stage==0:mix=smooth(u/.36)
                v=lerp(src[2] if src else 0,dst[2] if dst else 0,mix)
                if v<.99:continue
                subx=lerp(src[0]-round(src[0]) if src else 0,dst[0]-round(dst[0]) if dst else 0,u)
                suby=lerp(src[1] if src else y,dst[1] if dst else y,u)
                digit=(dst if dst and (not src or u>.5) else src)[3]
                part=2 if y>=31 else 0
                yield flip*(q+subx),suby,round(v),digit,part,0

def landmarks(pose,upper,lower):
    return upper,lower,[{round(x): (x,y,l,d) for x,y,l,d in row} for row in pose]
FACE=landmarks(FRONT,[-24.5,-3.5,3.5,21.5,22.5,24.5],[-15.5,-.5,3.5,11.5,14.5,15.5])
SIDE=landmarks(PROFILE,[-27,-26.5,-25.5,-14.5,4.5,28.5],[-25.5,-24.5,-20.5,-8.5,1.5,9.5])
BACKSIDE=landmarks(PROFILE,[-27,-14.5,2.5,12.5,26.5,28.5],[-25.5,-11.5,0.5,5.5,8.5,10.5])
AWAY=landmarks(REAR,[-24.5,-24,-23.5,-17.5,-.5,24.5],[-16.5,-16,-15.5,-11.5,0.5,16.5])

def turning(angle):
    flip=1 if angle<=180 else -1
    deg=min(angle,360-angle)
    if deg<90:
        u=deg/90
        yield from tween(FRONT,PROFILE,u,FACE,SIDE,flip,0)
    else:
        u=(deg-90)/90
        yield from tween(PROFILE,REAR,u,BACKSIDE,AWAY,flip,1)
    # Horns travel from the front to the temple and slip behind the skull.
    for sign in [-1,1]:
        hidden=smooth((deg-(28 if sign==-1 else 123))/35)
        for j,i,pat in HORN:
            if hidden>=.999 or j<10.98*hidden: continue
            for k,code in enumerate(pat):
                x=sign*(23.18-i-k)
                mid=sign*15
                u=deg*pi/180
                xx=mid*cos(u)-16*sin(u)+(x-mid)*(.69+.31*cos(u))
                yy=j-.67-.48*sin(u)
                light=int(code,16)
                yield flip*xx,yy,light,fixed(k,j)%2,3,.2

LETTERS={
'L':('1000','1000','1000','1000','1000','1000','1111'),
'A':('01110','11011','10001','11111','10001','10001','10001'),
'N':('10001','11001','11001','10101','10011','10011','10001'),
'>':('10000','01000','00100','00010','00100','01000','10000'),
'_':('00000','00000','00000','00000','00000','00000','11111')}

def animate(frame,menu_symbols=True):
    t=(frame/FPS)%SECONDS
    a=t*TAU/6
    color=ignition(t)
    angle=spin(t)
    degree=min(angle,360-angle)
    side=1 if angle<=180 else -1
    rotating=degree>4.2
    # Lead the motion with the chin, then let the skull settle.
    jaw=.13+.12*sin(3*a+.2)+hinge(t)
    turn=(.65*sin(a-.54)+.50*sin(5*a/3+.6))*(1-smooth(degree/20))
    tilt=(-.115*cos(2*a-.55)+.052*sin(a)+.019*sin(3*a))* (.55+.45*color)
    lift=3.6*sin(2*a+.4)-jaw*2.42
    cx,cy=W*.5-2.6*turn,H*.5+3+lift
    c,s=cos(tilt),sin(tilt)
    zoom=.94+.021*sin(2*a+.4)+.017*jaw+.032*color-.072*smooth(degree/80)
    pixels=bytearray(W*H)
    def mark(x,y,light,d,erase=False):
        u=round(cx+x*c-y*s)
        v=round(cy+x*s+y*c)
        if 3<=u<W-3 and 4<=v<H-4:
            k=v*W+u
            if erase:
                for dy in range(-3,4):
                    z=k+dy*W
                    pixels[z-2:z+3]=b'\0'*5
            for dx,dy in FONT[d]:
                pixels[k+dx+dy*W]=light
    def xy(x,y,part,depth):
        width=(1-.023*turn*turn)
        bulge=1-(x/24)**2
        px=4.31*x*width+turn*(bulge*13.4+depth*2)
        if part!=3:
            px-=.003*x*abs(x)*max(0,1.-y*.027)
            px-=.22*x*max(0,(8-y)/8)**2
        if part==1 and depth<0:px*=.966
        py=(y-18.77)*6.92+(.72-.038*y)*bulge*9
        py-=7*max(0.,1.-y*.094)*bulge
        browz=max(0,1-abs(y-14)*.28)
        py+=browz*(max(-.86,min(1.,(11.5-abs(x))*.124))*4.15+max(0,abs(x)-16)*.94)*(1-smooth(degree/85))
        py+=x*turn*.074*cos(y*.22)
        py+=.77*sin(.51*x+.21*y)
        if part==1 and depth<0:
            py+=jaw*min(1,max(0,(y-24)/10))*5.8
        if part==2:
            py+=jaw*6.69-.016*x*x
            px*=(1-.006*jaw)
        return px*zoom,py*zoom

    shape=turning(angle) if rotating else FORMS[color<=.005]
    for x,y,l,d,part,depth in shape:
        if part==3 and y<10.9-12.5*color:continue
        u,v=xy(x,y,part,depth)
        if 0<=y<=12:
            l+=round(.7*sin(a*2-x*.07)*min(1,l/8))
        # A ragged scan travels across the skull at each menu change.
        red=1
        if color<1:
            seed=fixed(round(x*15),round(y*19))
            edge=color*50-6-y+2.1*sin(x*.41+a)+(seed%25)/8-1.5
            red=edge>0
            if abs(edge)<2.3:
                l+=5
                u+=(seed%15-7)*sin(frame*.73)
                v-=(seed%8)
        ink=max(1,min(15,l))+(0 if red else 16)
        mark(u,v,ink,d,part==3 or depth==1)
    if degree<102:
        for sign in (-1,1):
            if color<.42:
                if sign==-1 and menu_symbols and scene(t) in (0,2):
                    title='LAN' if scene(t)==0 else '>_'
                    u,v=xy(-12,18,0,0)
                    origin=round(cx+u*c-v*s- (24 if title=='LAN' else 18))
                    top=round(cy+u*s+v*c-10)
                    for letter in title:
                        for j,row in enumerate(LETTERS[letter]):
                            for i,bit in enumerate(row):
                                if bit=='0' or (letter=='_' and .52<t%1<.87):continue
                                for k in range(3):
                                    pos=(top+j*3+k)*W+origin+i*3
                                    pixels[pos:pos+3]=bytes([30])*3
                        origin+=len(LETTERS[letter][0])*3+3
                else:
                    for j in (-1,0,1):
                        for i in (-2,-1,0,1,2):
                            if i*i+j*j*2>4:continue
                            u,v=xy(12*sign+i+sin(a*2)*.76,18+j,0,0)
                            mark(u,v,16+14-i*i-j*j,(i+j+sign)%2)
                continue
            # The trailing flame disappears behind the bridge first.
            dr=degree/90
            far=side*sign<0
            if far and dr>.76:continue
            if far:
                center=lerp(-12,-24,min(1,dr*1.32))
                width=max(0,1-dr*1.32)
            else:
                center=lerp(12,-20,min(1,dr))
                width=max(0,1-dr*.45)*max(0,1-8*max(0,dr-1))
            cols=round(width*15)
            for j in range(cols):
                frac=2*(j-(cols-1)/2)/max(2,cols-1)
                floor=20.1-.20*frac*frac-.22*frac
                wave=4.15*frac+sign*1.2
                size=flicker(frac,a,sign)*smooth((color-.42)/.58)
                for rise in range(6):
                    if rise>size:break
                    f=rise/6
                    h=floor-rise-.36*((t*6+j*.412)%1.)
                    i=side*center+sign*frac*(cols-1)*.5+.44*f*sin(9*a+wave-2*f)
                    u,v=xy(i,h,0,0)
                    light=round(13.7-1.06*rise+1.7*sin(rise*3+wave*5-17*a)-1.88*abs(frac))
                    if rise+.75>size:light-=3
                    d=fixed(j,((rise+int(t*14))%84)+sign*6)//13%2
                    mark(u,v,max(2,min(15,light)),d)
    return pixels

ALL_INKS=PALETTES[0]+PALETTES[1]
def rgb(frame,menu_symbols=True):
    return b''.join(map(ALL_INKS.__getitem__,animate(frame,menu_symbols)))

def main():
    import argparse
    import os
    os.environ.setdefault("PYGAME_HIDE_SUPPORT_PROMPT", "1")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--scale', default=1, type=int, choices=range(1,7))
    parser.add_argument('--plain', action='store_true', help='omit LAN and prompt symbols')
    args = parser.parse_args()
    try:
        import pygame as pg
    except ImportError:
        parser.error('This player needs pygame. Run python3 -m pip install pygame')
    pg.display.init()
    size=(W*args.scale,H*args.scale)
    screen=pg.display.set_mode(size)
    pg.display.set_caption('Cinder')
    timer=pg.time.Clock()
    symbols,paused,frame,dirty=not args.plain,False,0,True
    try:
        while True:
            for event in pg.event.get():
                if event.type==pg.QUIT:
                    return
                if event.type==pg.KEYDOWN:
                    if event.key in (pg.K_ESCAPE,pg.K_q):
                        return
                    if event.key==pg.K_SPACE:
                        paused=not paused
                    if event.key==pg.K_c:
                        symbols=not symbols
                        dirty=True
                if event.type==pg.MOUSEBUTTONDOWN:
                    symbols=not symbols
                    dirty=True
            if not paused or dirty:
                surface=pg.image.frombuffer(animate(frame,symbols),(W,H),'P')
                surface.set_palette([tuple(c) for c in ALL_INKS])
                screen.blit(pg.transform.scale(surface,size),(0,0))
                pg.display.flip()
                dirty=False
            timer.tick(FPS)
            if not paused:
                frame=(frame+1)%(FPS*SECONDS)
    finally:
        pg.display.quit()

if __name__=='__main__':
    main()
