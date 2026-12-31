#!/usr/bin/env python3
"""Draws the M5Shark icon set, 22x22, one bit, flat, and writes m5shark/SharkIcons.h.
Every tile gets its icon by name (NAMES). The first 74 keep the numbers of the old set,
because other screens use them. usage: draw.py [icons.json for the phone app]    needs nothing but Python."""
import math,os,sys
N=22
class G:
    def __init__(s): s.p=set()
    def d(s,x,y,on=1):
        x,y=int(x),int(y)
        if 0<=x<N and 0<=y<N: (s.p.add if on else s.p.discard)((x,y))
        return s
    def f(s,x,y,w,h,on=1):
        for j in range(h):
            for i in range(w): s.d(x+i,y+j,on)
        return s
    def e(s,x,y,w,h): return s.f(x,y,w,h,0)
    def r(s,x,y,w,h,t=2,cut=1):
        s.f(x,y,w,t).f(x,y+h-t,w,t).f(x,y,t,h).f(x+w-t,y,t,h)
        if cut:
            for a,b in((x,y),(x+w-1,y),(x,y+h-1),(x+w-1,y+h-1)): s.d(a,b,0)
        return s
    def l(s,x0,y0,x1,y1,t=2,on=1):
        n=max(abs(x1-x0),abs(y1-y0),1)
        for i in range(int(n)+1): s.f(round(x0+(x1-x0)*i/n),round(y0+(y1-y0)*i/n),t,t,on)
        return s
    def pl(s,pts,t=2,on=1):
        for a,b in zip(pts,pts[1:]): s.l(*a,*b,t,on)
        return s
    def c(s,cx,cy,r,t=2,a0=0,a1=360,on=1):          # ring or arc, angles clockwise from the right
        for y in range(N):
            for x in range(N):
                q=math.hypot(x-cx,y-cy)
                if r-t<q<=r and (a1-a0>=360 or (math.degrees(math.atan2(y-cy,x-cx))-a0)%360<=(a1-a0)): s.d(x,y,on)
        return s
    def o(s,cx,cy,r,on=1): return s.c(cx,cy,r,99,on=on)
    def poly(s,pts,on=1):
        for y in range(N):
            for x in range(N):
                k=False; j=len(pts)-1
                for i in range(len(pts)):
                    (xi,yi),(xj,yj)=pts[i],pts[j]
                    if (yi>y+.01)!=(yj>y+.01) and x<(xj-xi)*(y+.01-yi)/(yj-yi)+xi: k=not k
                    j=i
                if k: s.d(x,y,on)
        return s
    def a(s,x,y,rows,on=1):
        for j,row in enumerate(rows.split('/')):
            for i,ch in enumerate(row):
                if ch=='#': s.d(x+i,y+j,on)
        return s
    def t(s,x,y,text,on=1):
        for k,ch in enumerate(text): s.a(x+k*4,y,FONT[ch],on)
        return s
FONT={'A':'.#./#.#/###/#.#/#.#','B':'##./#.#/##./#.#/##.','C':'.##/#../#../#../.##','D':'##./#.#/#.#/#.#/##.','E':'###/#../##./#../###','F':'###/#../##./#../#..','G':'.##/#../#.#/#.#/.##','H':'#.#/#.#/###/#.#/#.#','I':'###/.#./.#./.#./###','L':'#../#../#../#../###','M':'#.#/###/###/#.#/#.#','N':'##./#.#/#.#/#.#/#.#','P':'##./#.#/##./#../#..','Q':'###/#.#/#.#/###/..#','R':'##./#.#/##./#.#/#.#','S':'.##/#../.#./..#/##.','T':'###/.#./.#./.#./.#.','V':'#.#/#.#/#.#/#.#/.#.','Y':'#.#/#.#/.#./.#./.#.','1':'.#./##./.#./.#./###','0':'###/#.#/#.#/#.#/###'}

# ---- parts
def wifi(g,cx=10.5,cy=18.5,rs=(16,11.4,6.8)):
    for r in rs: g.c(cx,cy,r,2.2,225,315)
    return g.f(int(cx-.5),int(cy-1),2,2) if len(rs)<3 or rs[0]<14 else g.o(cx,cy-.5,1.9)
def bt(g,x=5,y=1):                                    # 11 x 20
    return g.f(x+5,y,2,20).pl([(x,y+5),(x+9,y+13)]).pl([(x,y+13),(x+9,y+5)]).pl([(x+5,y),(x+9,y+4)]).pl([(x+5,y+18),(x+9,y+14)])
def bts(g,x=1,y=1): return g.a(x,y,'...#.../...##../#..###./##.#.##/.###.#./..###../...#.../..###../.###.#./##.#.##/#..###./...##../...#...')   # small, 7 x 13
def shield(g): return g.pl([(2,3),(6,3),(10,1),(11,1),(14,3),(18,3),(18,11),(15,16),(11,19),(10,19),(5,16),(2,11),(2,3)])
def doc(g): return g.pl([(4,1),(12,1),(17,6),(17,19),(4,19),(4,1)]).pl([(12,1),(12,6),(17,6)],1)
def browser(g): return g.r(1,2,20,18).f(2,6,18,1).f(4,4,1,1).f(6,4,1,1).f(8,4,1,1)
def router(g,y=12): return g.r(1,y,20,8).f(4,y+4,2,1).f(7,y+4,2,1).f(15,y+3,3,2).f(4,y-7,2,7).f(16,y-7,2,7)
def tower(g,x=10): 
    return g.o(x+.5,6.5,2.2).l(x,9,x-4,20,1).l(x+1,9,x+5,20,1).f(x-2,14,6,1).f(x-3,18,8,1).c(x+.5,6.5,5.6,1.6,140,220).c(x+.5,6.5,5.6,1.6,-40,40).c(x+.5,6.5,9.2,1.6,140,220).c(x+.5,6.5,9.2,1.6,-40,40)
def person(g,x=10.5,y=4.5): return g.o(x,y,3.6).pl([(x-5.5,18),(x-5.5,13),(x-3.5,10),(x+2.5,10),(x+4.5,13),(x+4.5,18)]).f(int(x-1.5),12,4,8)
def face(g,x=10.5,y=10.5,r=10): return g.c(x,y,r).f(int(x-4),int(y-3),2,3).f(int(x+3),int(y-3),2,3)
def smile(g,x=10.5,y=10.5): return g.c(x,y,6.2,2,20,160)
def skull(g): return g.o(10.5,8.5,8.6).f(5,14,12,6).e(5,7,4,4).e(13,7,4,4).e(10,12,2,2).e(8,17,1,3).e(11,17,1,3).e(14,17,1,3).d(5,19,0).d(16,19,0)
def laptop(g): return g.r(3,3,16,12).f(0,17,22,2).e(9,17,4,1)
def card(g): return g.r(1,4,20,14).f(1,8,20,3).f(4,14,5,1)
def sd(g): return g.pl([(3,5),(6,1),(17,1),(17,19),(3,19),(3,5)]).f(8,4,1,4).f(11,4,1,4).f(14,4,1,4)
def floppy(g): return g.pl([(2,2),(16,2),(18,4),(18,18),(2,18),(2,2)]).f(6,2,9,5).e(11,3,2,3).r(6,11,10,9,1,0)
def tag(g): return g.c(10.5,10.5,10).o(10.5,10.5,4)
def fin(g): return g.poly([(3,14),(9,7),(15,2),(14,8),(18,14)]).pl([(1,17),(4,16),(7,18),(10,16),(13,18),(16,16),(19,18)])
def cam(g): return g.poly([(1,5),(14,2),(17,9),(4,13)]).l(14,6,18,8).f(6,13,2,5).f(1,17,12,2).e(12,5,2,2)
def key(g,x=0,y=0): return g.c(6+x,10.5+y,5.6).f(11+x,9+y,10,3).f(15+x,12+y,2,3).f(19+x,12+y,2,3)
def env(g): return g.r(1,4,20,14).pl([(2,5),(10,12),(18,5)])
def server(g,text):
    w=len(text)*4-1; g.r(0,1,22,8).f(3,4,2,2).f(6,4,2,2).f(12,4,7,2); return g.t((N-w)//2,13,text).f(0,11,22,1).f(0,20,22,1)
def server2(g,a,b): return g.r(1,1,20,6).f(3,3,2,2).f(6,3,2,2).f(12,3,6,2).t((N-len(a)*4+1)//2,9,a).t((N-len(b)*4+1)//2,16,b)
def radar(g): return g.c(10.5,10.5,10.4,1.8).c(10.5,10.5,5.6,1.2).poly([(10.5,10.5),(11,3),(16,5),(19,10.5)]).f(5,13,2,2).f(9,15,2,2)
def rot(g): return g.c(10.5,10.5,8.6,2.2,200,340).c(10.5,10.5,8.6,2.2,20,160).poly([(21,3),(21,10),(14,10)]).poly([(0,18),(0,11),(7,11)])
def chain(g): return g.r(1,7,11,8).r(10,7,11,8).e(9,10,4,2).f(7,10,8,2)
def pin(g,y=0): return g.o(10.5,7.5+y,7.4).poly([(4,10+y),(18,10+y),(11,20+y)]).o(10.5,7.5+y,3,0)
def bars(g,hs=(5,9,14,18,12,7),y=20):
    for i,h in enumerate(hs): g.f(1+i*3+i//2,y-h,3 if i%2==0 else 2,h)
    return g
def flag(g): return g.f(4,1,2,20).poly([(6,2),(19,6),(6,11)]).f(1,19,8,2)
def globe(g): return g.c(10.5,10.5,10).c(10.5,10.5,10,1.4).f(1,10,20,1).f(10,1,1,20).f(3,5,16,1).f(3,15,16,1).c(3.5,10.5,10,1.3,-60,60).c(17.5,10.5,10,1.3,120,240)
def pad(g): return g.r(1,6,20,11).f(5,9,1,5).f(3,11,5,1).f(14,9,2,2).f(17,12,2,2)
def handheld(g): return g.r(0,5,22,12).r(3,8,9,6,1,0).f(16,8,1,5).f(14,10,5,1)
def sat(g): return g.r(0,3,8,9).f(2,7,4,1).r(14,3,8,9).f(16,7,4,1).f(9,1,4,13).f(8,7,6,2).f(10,14,2,3).c(10.5,12,8.6,2,55,125)
def tree(g): return g.r(7,1,8,6).f(10,7,2,5).f(3,11,16,2).f(3,11,2,4).f(17,11,2,4).f(10,11,2,4).r(1,15,6,6).r(8,15,6,6).r(15,15,6,6)
def boxes(g): return g.r(0,3,9,8).r(13,11,9,8).pl([(11,5),(17,5),(17,8)]).pl([(4,13),(4,16),(9,16)])
def tri(g): return g.pl([(10,2),(1,18),(19,18),(10,2)]).f(10,8,2,6).f(10,15,2,2)
def lock(g): return g.r(3,9,16,12).c(10.5,8,6.4,2.2,180,360).f(4,8,2,3).f(15,8,2,3).f(10,13,2,4)
def cloud(g): return g.c(6,12,5,2,90,290).c(11,8,6,2,190,350).c(16,12.5,4.8,2,250,450).f(6,15,11,2)
def apple(g): return g.o(7.5,12.5,6.4).o(13.5,12.5,6.4).e(17,8,4,6).f(11,3,2,4).l(13,3,15,1).d(10,18,0).d(11,18,0)
def gear(g):
    for a in range(0,360,45): g.f(round(10.5+8.6*math.cos(math.radians(a)))-1,round(10.5+8.6*math.sin(math.radians(a)))-1,3 if a%90 else 4,3 if a%90 else 4)
    return g.o(10.5,10.5,8).o(10.5,10.5,3.4,0)
def zz(g): return g.pl([(1,9),(11,9),(1,19),(11,19)]).pl([(13,1),(19,1),(13,7),(19,7)])
def spk(g): return g.poly([(1,8),(5,8),(10,3),(10,19),(5,14),(1,14)])

# ---- badge in the lower right corner
def badge(g,b):
    x=y=12; g.e(x-1,y-1,11,11)
    if b=='find': g.c(15.5,15.5,4,1.6).l(18,18,20,20)
    elif b=='plus': g.f(15,12,3,9).f(12,15,9,3)
    elif b=='x': g.l(12,12,19,19).l(19,12,12,19)
    elif b=='ok': g.pl([(12,16),(15,19),(20,12)])
    elif b=='!': g.f(15,11,3,6).f(15,18,3,3)
    elif b=='bolt': g.poly([(17,11),(12,17),(16,17),(14,22),(21,15),(17,15),(19,11)])
    elif b=='aim': g.c(16,16,4.2,1.3).f(16,11,1,3).f(16,19,1,3).f(11,16,3,1).f(19,16,3,1).d(16,16)
    elif b=='up': g.poly([(16,11),(21,16),(18,16),(18,22),(15,22),(15,16),(11,16)])
    elif b=='down': g.poly([(15,11),(18,11),(18,16),(22,16),(16.5,22),(11,16),(15,16)])
    elif b=='smile': g.o(16,16,5.2).e(14,14,1,2).e(17,14,1,2).e(13,17,1,1).e(18,17,1,1).e(14,18,4,1)
    elif b=='i': g.f(15,11,3,2).f(14,14,4,2).f(15,14,3,6).f(14,19,5,2)
    elif b=='star': g.poly([(16.5,11),(18,15),(22,15),(19,17.4),(20,22),(16.5,19),(13,22),(14,17.4),(11,15),(15,15)])
    elif b=='dice': g.r(12,12,9,9,1).f(14,14,2,2).f(18,14,1,1).f(16,16,1,1).f(17,17,2,2)
    elif b=='copy': g.r(11,11,7,7,1,0).f(14,14,7,7)
    elif b=='pen': g.l(19,12,13,18).d(12,20).d(12,19).d(13,20)
    elif b=='clock': g.c(16,16,5,1.4).f(16,13,1,4).f(16,16,3,1)
    elif b=='waves': g.c(11,16,4,1.4,-50,50).c(11,16,7.4,1.4,-50,50).c(11,16,10.6,1.4,-40,40)
    elif b=='person': g.o(16,13,2.4).f(12,17,9,4).d(12,17,0).d(20,17,0)
    elif b=='horns': g.f(12,11,2,3).f(19,11,2,3).f(13,13,7,3).f(14,16,5,3).f(15,19,3,2).e(14,15,2,1).e(17,15,2,1)
    return g
def w(b): return lambda g: badge(wifi(g,8.5,14.5,(13,8.4)).f(7,12,3,3),b)
def b(bd): return lambda g: badge(bts(g,2,2),bd)
def on(part,bd): return lambda g: badge(part(g) or g,bd)

ICONS=[]; ID={}
def icon(name,fn,number=None):
    g=G(); fn(g)
    if number is None: number=max([i for i,_,_ in ICONS]+[73])+1
    ICONS.append((number,name,g)); ID[name]=number

# ---- the old numbers, redrawn
OLD=[('ATTACKS',skull),('BEACON_SNIFF',tower),('BLUETOOTH',bt),('BLUETOOTH_SNIFF',b('find')),('DEAUTH_SNIFF',tri),
('DRAW',lambda g:g.c(10.5,10.5,10).f(5,6,3,3).f(10,4,3,3).f(15,7,3,3).f(4,12,3,3).e(11,14,10,7).c(12,16,4,2,90,300)),
('PACKET_MONITOR',lambda g:g.r(0,1,22,15).pl([(3,9),(6,9),(8,5),(11,12),(13,7),(15,9),(18,9)],1).f(9,16,4,2).f(5,19,12,2)),
('PROBE_SNIFF',lambda g:g.pl([(3,6),(5,2),(10,2),(12,5),(11,9),(8,11),(8,14)]).f(8,17,3,3).c(8,9,10,2,-40,40).c(8,9,13.5,2,-35,35)),
('SCANNERS',lambda g:g.c(8.5,8.5,8).l(14,14,19,19,3).f(8,5,2,7).f(5,8,7,2)),
('CC_SKIMMERS',on(card,'!')),('SNIFFERS',lambda g:g.c(8.5,8.5,8).l(14,14,19,19,3).f(5,8,7,1).f(6,6,1,5).f(8,4,1,9).f(10,6,1,5)),('WIFI',wifi),
('BEACON_SPAM',on(tower,'waves')),('RICK_ROLL',lambda g:g.o(5,17,3.6).o(15,15,3.6).f(7,3,2,14).f(17,1,2,14).poly([(7,3),(19,1),(19,5),(7,7)])),
('REBOOT',rot),('GENERAL_APPS',lambda g:g.r(1,1,9,9).r(12,1,9,9).r(1,12,9,9).r(12,12,9,9)),
('UPDATE',lambda g:[g.r(4,4,14,14)]+[g.f(x,0,2,3).f(x,19,2,3).f(0,x,3,2).f(19,x,3,2) for x in(6,10,14)]+[g.f(10,7,2,5).poly([(7,11),(15,11),(11,16)])]),
('DEVICE',lambda g:g.r(3,0,16,22).r(6,4,10,11,1,0).f(9,17,4,2)),('DEVICE_INFO',lambda g:g.c(10.5,10.5,10).f(9,5,3,3).f(9,10,3,7)),
('SD_UPDATE',sd),('WEB_UPDATE',on(globe,'down')),('EAPOL',chain),('STATUS_BAT',lambda g:g.f(8,0,6,2).r(5,2,12,20).f(8,8,6,11)),('STATUS_SD',sd),
('PWNAGOTCHI',lambda g:g.r(0,3,22,16).f(4,8,4,2).f(14,8,4,2).f(5,10,2,2).f(15,10,2,2).f(9,13,4,1).d(8,12).d(13,12)),
('SHUTDOWN',lambda g:g.c(10.5,11.5,9.4,2.2).e(6,0,10,8).f(10,1,2,11)),
('BEACON_LIST',lambda g:[g.f(1,y,3,3).f(6,y,15,3) for y in(2,7,12,17)]),
('GENERATE',lambda g:g.r(1,1,20,20).f(5,5,3,3).f(14,5,3,3).f(10,10,3,3).f(5,14,3,3).f(14,14,3,3)),
('CLEAR_ICO',lambda g:g.f(8,1,6,2).f(2,3,18,2).r(4,6,14,15).f(8,9,1,9).f(11,9,1,9).f(13,9,1,9)),
('KEYBOARD_ICO',lambda g:[g.r(0,4,22,14)]+[g.f(x,7,2,2).f(x+1,10,2,2) for x in(3,7,11,15)]+[g.f(6,14,10,1)]),
('JOIN_WIFI',w('plus')),('LANGUAGE',lambda g:g.pl([(6,4),(1,10),(6,16)]).pl([(14,4),(19,10),(14,16)]).l(12,3,8,17)),
('STATUS_GPS',sat),
('GPS_MENU',pin),('DISABLE_TOUCH',lambda g:g.f(8,2,3,11).f(11,8,3,5).f(14,9,3,4).f(8,12,10,7).f(5,11,3,5).l(1,1,19,19,2,0).l(2,1,20,19)),
('FLIPPER',handheld),('BLANK',lambda g:g.r(1,1,20,20)),
('PINESCAN_SNIFF',lambda g:[g.o(10.5,14,6.2).f(10,0,2,8).l(6,2,9,7).l(15,2,12,7).l(3,5,8,8,1).l(18,5,13,8,1)]+[g.l(4+i,12-i//2,12+i,20,1,0) for i in(0,4)]+[g.l(17-i,12-i//2,9-i,20,1,0) for i in(0,4)]),
('JOINED',w('ok')),('FORCE',lambda g:g.poly([(13,0),(3,12),(10,12),(7,22),(19,8),(12,8),(16,0)])),
('FUNNY_BEACON',lambda g:smile(face(g))),('FLOCK',cam),
('BRIGHTNESS',lambda g:[g.c(10.5,10.5,5.4)]+[g.f(*q) for q in((10,0,2,3),(10,19,2,3),(0,10,3,2),(19,10,3,2),(3,3,2,2),(17,3,2,2),(3,17,2,2),(17,17,2,2))]),
('SETTINGS',gear),('ICENAV',lambda g:g.pl([(1,4),(7,2),(13,4),(19,2),(19,17),(13,19),(7,17),(1,19),(1,4)]).f(7,3,1,15).f(13,5,1,15).f(9,8,2,2).f(11,11,1,1).f(15,12,2,2)),
('NAV_COMPASS_ICON',lambda g:g.poly([(11,1),(19,20),(11,16),(3,20)]).poly([(11,8),(14,15),(11,13)],0)),
('SAT_INFO_ICON',on(sat,'i')),('ADD_WPT_ICON',on(flag,'plus')),
('SENSOR_RADAR_ICON',lambda g:g.c(2,19,18,2,-90,0).c(2,19,12.5,2,-90,0).c(2,19,7,2,-90,0).f(1,18,4,3).f(11,6,3,3)),
('PROFILE_ICON',lambda g:g.r(1,3,20,16).o(7,9,2.8).f(4,13,7,3).f(13,8,5,1).f(13,11,5,1).f(13,14,3,1).f(9,1,4,3)),
('PING_SCAN_ICON',lambda g:g.o(4,10.5,3.4).c(4,10.5,8,2,-50,50).c(4,10.5,12.4,2,-45,45).c(4,10.5,16.8,2,-40,40)),
('PORT_SCAN_ICON',lambda g:g.r(1,3,20,17).pl([(5,8),(5,14),(15,14),(15,8),(5,8)],2).e(9,7,4,2).f(9,5,4,2).f(8,14,1,3).f(10,14,1,3).f(12,14,1,3).e(7,10,8,4).f(8,12,1,2).f(10,12,1,2).f(12,12,1,2)),
]
for t in 'SSH TEL SMTP DNS HTTP HTTPS RDP FTP SMB MQTT'.split(): OLD.append((t,lambda g,t=t:server(g,t)))
OLD+=[('MYSQL',lambda g:server2(g,'MY','SQL')),('PGSQL',lambda g:server2(g,'PG','SQL')),('VNC',lambda g:server(g,'VNC')),('REDIS',lambda g:server(g,'REDIS')),
('MQTTS',lambda g:server2(g,'MQTT','TLS')),('ARP_SCAN_ICON',boxes),
('BEACON_LIST_ATTACK',lambda g:[g.f(1,y,2,2).f(5,y,6,2) for y in(3,8,13,18)]+[g.o(16.5,6,2.4).l(16,8,13,20,1).l(17,8,20,20,1).f(15,14,4,1).c(16.5,6,5,1.4,-40,40).c(16.5,6,5,1.4,140,220)]),
('BEACON_SPAM_ATTACK',lambda g:g.pl([(1,5),(6,5),(13,15),(17,15)]).pl([(1,15),(6,15),(13,5),(17,5)]).poly([(17,1),(22,6),(17,11)]).poly([(17,11),(22,16),(17,21)])),
('FUNNY_BEACON_ATTACK',on(tower,'smile')),('RICK_ROLL_BEACON',lambda g:g.o(4,15,3).o(11,13,3).f(5,3,2,12).f(12,1,2,12).f(5,2,9,3).c(12,10,8,1.6,-40,30).c(12,10,10,1.6,-40,30)),
('PROBE_FLOOD_ATTACK',lambda g:g.pl([(2,6),(4,2),(9,2),(11,5),(10,8),(7,10),(7,12)]).f(7,14,3,2).pl([(1,19),(4,17),(7,19),(10,17),(13,19),(16,17),(19,19)]).f(14,3,6,2).f(14,7,6,2).f(14,11,6,2)),
('DEAUTH_FLOOD_ATTACK',w('bolt'))]
assert len(OLD)==74,len(OLD)
for i,(n,fn) in enumerate(OLD): icon(n,fn,i)

# ---- new ones
NEW=dict(
BACK=lambda g:g.poly([(9,3),(1,11),(9,19)]).f(8,9,12,4),
NETWORK=tree, PROTECT=lambda g:shield(g).pl([(6,10),(9,13),(14,7)]), DETECT=lambda g:g.c(8.5,8.5,8).l(14,14,19,19,3).o(8.5,8.5,2.6).c(8.5,8.5,5,1.2,200,340),
FUN=lambda g:smile(face(g)).e(5,7,4,1).f(5,8,4,2).f(9,16,5,4), FIND=w('find'),
TRAFFIC=lambda g:g.poly([(6,1),(12,8),(8,8),(8,20),(4,20),(4,8),(0,8)]).poly([(14,2),(18,2),(18,14),(22,14),(16,21),(10,14),(14,14)]),
WIFIRADAR=radar, SENSING=lambda g:person(g,6.5).c(8,10,9,2,-45,45).c(8,10,13,2,-40,40).f(11,0,0,0),
CONNECT=lambda g:g.f(6,1,2,6).f(14,1,2,6).f(3,7,16,3).f(4,10,14,4).f(6,14,10,2).f(10,16,2,5),
TARGETS=lambda g:g.c(10.5,10.5,8.4).f(10,0,2,7).f(10,15,2,7).f(0,10,7,2).f(15,10,7,2).f(10,10,2,2),
SERVICES=lambda g:badge(g.r(1,1,20,8).r(1,8,20,8).f(4,4,2,2).f(4,11,2,2),'find'),
FILES=lambda g:g.pl([(1,17),(1,3),(8,3),(10,5),(19,5),(19,17),(1,17)]).f(2,8,18,2), SAFETY=lock,
ROUTER=router, APMAP=lambda g:g.o(10.5,4,3.4).o(4,17,3.4).o(17,17,3.4).l(9,6,4,15,1).l(12,6,17,15,1).f(5,17,12,1),
FOX=lambda g:g.poly([(1,1),(7,5),(15,5),(21,1),(20,12),(11,21),(2,12)]).e(5,10,3,2).e(14,10,3,2).e(10,17,2,2),
CAR=lambda g:g.poly([(5,4),(17,4),(20,11),(2,11)]).f(1,10,20,7).f(3,17,4,3).f(15,17,4,3).poly([(7,6),(15,6),(17,10),(5,10)],0).e(3,12,3,2).e(16,12,3,2),
CLOUDUP=lambda g:cloud(g).e(8,10,6,10).poly([(11,8),(16,14),(12,14),(12,21),(10,21),(10,14),(6,14)]),
SPECTRUM=bars, CHANNELS=lambda g:[g.f(1,y,2,3).f(5,y,k,3) for y,k in((1,9),(6,16),(11,6),(16,12))],
RATE=lambda g:g.r(8,5,13,12).pl([(9,6),(14,11),(19,6)],1).f(1,6,5,2).f(3,10,3,2).f(0,14,6,2),
PCAP=lambda g:badge(doc(g).f(7,9,8,1).f(7,12,4,1),'down'), KEY=key,
RUVIEW=lambda g:g.c(10.5,10.5,10.4,1.6).c(10.5,10.5,7.2,1.6).o(10.5,10.5,4),
BODY=lambda g:g.o(10.5,3.5,3.4).f(8,8,6,7).f(4,8,3,7).f(15,8,3,7).f(6,8,10,2).f(8,15,2,6).f(12,15,2,6),
LUNGS=lambda g:g.f(10,1,2,8).l(10,8,7,10).l(11,8,14,10).poly([(8,7),(8,20),(1,20),(1,13),(4,8)]).poly([(14,7),(14,20),(21,20),(21,13),(18,8)]).e(3,16,3,2).e(16,16,3,2),
WAVES=lambda g:[g.pl([(1,y+3),(4,y),(6,y),(9,y+4),(12,y+4),(15,y),(17,y),(20,y+3)]) for y in(1,8,14)],
HEAT=lambda g:[g.f(1+x*5,1+y*5,4,4) if (x+y)>=4 else g.r(1+x*5,1+y*5,4,4,1,0) if (x+y)>=2 else g.f(2+x*5,2+y*5,2,2) for x in range(4) for y in range(4)],
SUBCARR=lambda g:[g.f(1+i*4,20-h,2,h).f(0+i*4,20-h,4,2) for i,h in enumerate((6,12,18,14,8))]+[g.f(0,20,22,1)],
WIFISAVED=w('star'), STARTAP=lambda g:badge(tower(g,8),'ok'), HOSTINFO=lambda g:badge(tower(g,8),'i'), APINFO=on(lambda g:router(g,10),'i'),
MACTAG=lambda g:g.r(1,5,20,14).t(5,10,'MAC').f(9,3,4,3).e(10,4,2,1), WIFIOFF=lambda g:wifi(g).l(2,1,19,18,3,0).l(1,1,19,19),
SELAP=on(lambda g:router(g,9),'ok'), SELSTA=on(laptop,'ok'), SELPROBE=on(lambda g:g.pl([(3,6),(5,2),(10,2),(12,5),(11,8),(8,10),(8,12)]).f(8,15,2,2),'ok'),
ADDLIST=lambda g:badge(g.f(1,2,3,3).f(6,2,14,3).f(1,8,3,3).f(6,8,14,3).f(1,14,3,3).f(6,14,14,3),'plus'),
HTML=lambda g:doc(g).pl([(9,10),(6,12),(9,15)],1).pl([(13,10),(16,12),(13,15)],1), CLEARAP=on(lambda g:router(g,9),'x'), CLEARSTA=on(laptop,'x'),
CLEARLIST=lambda g:badge(g.f(1,2,3,3).f(6,2,14,3).f(1,8,3,3).f(6,8,14,3).f(1,14,3,3).f(6,14,14,3),'x'),
BLERADAR=lambda g:bts(g.c(10.5,10.5,10),7,4), BLESPEC=lambda g:bts(g,0,0).f(10,14,2,7).f(13,9,2,12).f(16,4,2,17).f(19,11,2,10),
GATT=lambda g:bts(g,0,1).f(8,7,4,1).f(11,3,1,15).f(12,3,2,1).f(12,10,2,1).f(12,17,2,1).r(14,1,7,5,1,0).r(14,8,7,5,1,0).r(14,15,7,5,1,0),
USB=lambda g:g.r(6,8,10,13).r(8,1,6,8).f(9,4,1,2).f(12,4,1,2).e(9,11,1,1).f(9,12,1,2).f(12,12,1,2).f(9,16,4,2),
BLEATTACK=b('bolt'), CHAMELEON=lambda g:g.poly([(2,17),(1,9),(4,3),(10,1),(16,6),(16,17)]).o(9,9,4.6,0).o(9,9,2.4).e(9,14,8,1).pl([(16,13),(19,13),(20,11),(18,10)],1).f(3,17,3,3).f(11,17,3,3),
MESH=lambda g:[g.o(x,y,2.6) for x,y in((10.5,2.5),(2.8,7.5),(18.2,7.5),(2.8,16),(18.2,16),(10.5,19))]+[g.pl([(10,2),(3,7),(3,16),(10,18),(18,16),(18,7),(10,2)],1).l(3,8,18,15,1).l(18,8,3,15,1)],
LAN=lambda g:badge(tree(g),'find'), EXPOSED=lambda g:g.r(3,10,16,11).c(15,7.5,5.6,2.2,180,360).f(10,7,2,4).f(10,13,2,5),
ROUTEROK=on(lambda g:router(g,9),'find'), WEBFIND=on(browser,'find'), API=lambda g:g.pl([(6,1),(4,2),(4,8),(1,10),(4,12),(4,18),(6,19)]).pl([(14,1),(16,2),(16,8),(19,10),(16,12),(16,18),(14,19)]).f(8,14,2,2).f(12,14,2,2),
HEADERS=lambda g:doc(g).f(7,8,8,1).f(7,10,8,1).poly([(7,12),(15,12),(15,15),(11,18),(7,15)]), CERT=lambda g:g.r(1,1,20,14).f(4,5,10,1).f(4,8,6,1).o(15,13,4.6).f(12,16,2,6).f(16,16,2,6).e(14,12,2,2),
CHECKUP=lambda g:g.c(10.5,10.5,10).c(10.5,10.5,10.4,1.4).pl([(5,11),(9,15),(16,6)],3), SHARK=fin, SHIELDBOLT=lambda g:shield(g).poly([(12,5),(7,11),(10,11),(9,16),(15,9),(11,9),(13,5)]), BELL=lambda g:g.o(10.5,9,6.6).f(4,9,14,7).f(2,16,18,2).f(9,18,4,3).f(10,0,2,3).c(10.5,9,10.4,1.4,190,225).c(10.5,9,10.4,1.4,315,350),
TWINS=lambda g:g.o(6,5,3.6).f(1,10,10,9).d(1,10,0).d(10,10,0).c(15.5,5,3.8,1.6).r(12,10,10,9,1.0 and 2), TWINFIND=lambda g:badge(TWN(g),'find'),
NEWDEV=on(laptop,'!'), AUDIT=lambda g:g.r(3,3,16,18).f(7,1,8,4).pl([(6,12),(9,15),(14,9)]), ARPGUARD=lambda g:shield(g).f(6,8,8,1).poly([(13,5),(16,8.5),(13,12)]).f(8,13,7,1).poly([(9,10),(6,13.5),(9,17)]),
MITM=lambda g:g.o(3,10.5,3).o(18.5,10.5,3).f(5,10,12,1).o(10.5,7,3).f(7,11,8,7).d(7,11,0).d(14,11,0), DHCP=on(lambda g:router(g,9),'horns'), BLENO=b('x'),
MULTI=lambda g:[g.r(1,1,14,10).e(4,4,18,18).r(4,5,14,10).e(7,8,15,14).r(7,9,14,12).f(10,13,8,1).f(10,16,8,1)],
SIREN=lambda g:g.o(10.5,11,5.8).f(5,11,12,6).f(3,17,16,3).f(10,1,2,3).l(3,4,5,6).l(17,4,15,6).f(0,10,3,2).f(19,10,3,2).e(8,11,2,4),
DRONE=lambda g:g.f(8,9,6,5).l(4,5,8,9).l(16,5,12,9).l(4,16,8,12).l(16,16,12,12).f(0,3,9,2).f(13,3,9,2).f(0,18,9,2).f(13,18,9,2).e(10,11,2,1),
HIDCAM=lambda g:g.c(10.5,18,17,2,235,305).c(10.5,3,17,2,55,125).o(10.5,10.5,4.4).e(10,9,2,2), LANCAM=lambda g:g.r(1,6,20,13).f(7,3,8,4).c(10.5,12.5,4.6,1.7).f(10,12,2,2).f(17,9,2,1),
TAGFIND=on(tag,'find'), TAGWATCH=on(tag,'clock'), STEPS=lambda g:g.o(6,5,3.4).f(3,5,6,5).f(4,12,4,3).o(15.5,10,3.4).f(13,10,6,5).f(14,17,4,3),
FINDMY=lambda g:g.o(10.5,10.5,2.6).c(10.5,10.5,6.4,1.7).c(10.5,10.5,10.4,1.7).e(0,10,5,2).e(17,10,5,2), GLASSES=lambda g:g.r(0,7,10,9).r(12,7,10,9).f(9,9,4,2).l(1,7,3,4,1).l(20,7,18,4,1),
HANDFIND=on(handheld,'find'), GPSDATA=globe, GPSRADAR=lambda g:g.c(10.5,10.5,10).f(10,1,1,20).f(1,10,20,1).c(10.5,10.5,5.6,1.2).f(14,4,3,3).f(5,13,3,3),
SPEED=lambda g:g.c(10.5,13,10.4,2.2,175,365).l(10,13,15,7).o(10.5,13.5,2.6).f(3,11,2,1).f(17,11,2,1).f(10,5,2,2).f(5,18,12,2), COMPASS=lambda g:g.c(10.5,10.5,10).poly([(15,5),(12,12),(6,16),(9,9)]).e(10,10,2,2),
CLOCK=lambda g:g.c(10.5,10.5,10).f(10,4,2,8).f(10,10,6,2), FLAG=flag, PINSTAR=lambda g:badge(pin(g),'star'), ROUTE=lambda g:g.o(4,17,3).o(17,4,3).f(7,17,3,2).f(12,17,3,2).f(15,13,2,3).f(12,10,3,2).f(7,10,3,2).f(5,6,2,3).f(8,4,2,2).f(12,4,2,2),
TERM=lambda g:g.r(0,2,22,18).pl([(4,6),(7,9),(4,12)]).f(10,13,7,2),
GAMEPAD=pad, WIFIFUN=w('smile'), BLEFUN=b('smile'), MEGA=lambda g:g.poly([(1,7),(6,7),(15,2),(15,18),(6,13),(1,13)]).f(4,13,4,7).c(13,10,6,2,-45,45).c(13,10,9,1.6,-35,35),
BLEROT=lambda g:bts(rot(g),7,4), SIGN=lambda g:g.r(1,2,20,12).f(5,5,12,2).f(5,9,8,2).f(10,14,2,7), LIGHTH=lambda g:g.poly([(8,8),(14,8),(16,20),(6,20)]).f(8,3,6,4).f(9,1,4,2).f(4,20,14,2).l(16,4,20,2,1).l(16,5,20,7,1).l(5,4,1,2,1).l(5,5,1,7,1).e(8,12,6,1).e(7,16,8,1),
BLEAIM=b('aim'), FINBEACON=lambda g:fin(g).c(13,5,7,1.5,-50,20).c(13,5,10,1.5,-50,20), FINFIND=on(fin,'find'), LAUGH=lambda g:g.c(10.5,10.5,10).pl([(4,8),(6,6),(8,8)],1).pl([(13,8),(15,6),(17,8)],1).poly([(5,12),(17,12),(14,17),(8,17)]),
WIFIROT=lambda g:wifi(rot(g),10.5,14.5,(6.6,3)), COUNT=lambda g:person(g,6.5).t(14,2,'1').t(14,9,'0').t(18,9,'1').e(12,9,2,2), DOOR=lambda g:g.r(4,1,14,20).f(1,20,20,1).f(13,11,2,2).f(7,4,8,1), MEME=lambda g:g.r(0,2,22,18).f(4,7,6,3).f(12,7,6,3).f(9,7,4,1).pl([(7,14),(9,15),(12,15),(14,13)],1),
WEBPEN=on(browser,'pen'), MONKEY=lambda g:g.o(10.5,10,7).o(3,10,3).o(18.5,10,3).f(6,12,10,7).e(7,8,3,3).e(12,8,3,3).e(8,14,6,1).d(6,18,0).d(15,18,0),
PHONE=lambda g:g.r(5,0,12,22).f(9,18,4,1).f(9,2,4,1).f(8,5,6,1).f(8,8,6,1).f(8,11,4,1), WEBCTL=lambda g:badge(browser(g),'').poly([(12,11),(20,16),(16,17),(14,21)]), WEBSTOP=on(browser,'x'),
REPORT=lambda g:doc(g).f(7,14,2,3).f(10,11,2,6).f(13,9,2,8), SDDEL=on(sd,'x'), PINPAD=lambda g:[g.f(3+x*6,1+y*5,4,3) for x in range(3) for y in range(4) if not(y==3 and x!=1)]+[g.f(3,16,4,3).f(15,16,4,3)],
HOURGL=lambda g:g.f(3,1,16,2).f(3,19,16,2).pl([(5,3),(5,6),(10,10),(5,15),(5,18)]).pl([(15,3),(15,6),(11,10),(15,15),(15,18)]).poly([(7,18),(15,18),(11,13)]).f(8,6,6,1).f(9,7,4,1),
FAMILY=lambda g:g.o(5,6,3).o(16.5,6,3).o(10.5,9.5,3).f(1,11,5,7).f(16,11,5,7).f(7,14,8,7), WALL=lambda g:g.r(0,2,22,18).o(6,7,2.6).poly([(2,18),(9,10),(13,14),(16,11),(20,16),(20,18)]),
SAVE=on(floppy,'down'), LOAD=on(floppy,'up'), FLOPPY=floppy, EVILDOOR=lambda g:g.r(4,4,14,17).f(3,0,2,5).f(17,0,2,5).f(8,9,2,2).f(12,9,2,2).f(8,14,6,1).f(1,20,20,1),
CLONE=lambda g:g.r(1,1,13,13).e(7,7,14,14).r(8,8,13,13).f(12,14,5,1).f(14,12,1,5), BOLTAIM=w('aim'), KARMA=lambda g:g.c(6,10.5,5.6,2.2).c(15.5,10.5,5.6,2.2), BADMSG=on(env,'x'), BADAIM=on(env,'aim'),
SLEEP=zz, SLEEPAIM=on(zz,'aim'), SAEFLOOD=lambda g:key(g,0,-4).pl([(1,18),(4,16),(7,18),(10,16),(13,18),(16,16),(19,18)]), CHSWITCH=lambda g:g.f(1,5,14,3).poly([(14,1),(21,6.5),(14,12)]).f(7,14,14,3).poly([(8,10),(1,15.5),(8,21)]).e(8,9,6,1),
MUTE=lambda g:spk(g).l(13,7,19,13).l(19,7,13,13), KEYBOLT=on(lambda g:key(g,0,-4),'bolt'), MASK=lambda g:g.poly([(1,5),(11,8),(21,5),(20,13),(15,17),(11,14),(7,17),(2,13)]).e(5,9,4,2).e(13,9,4,2), HARVEST=lambda g:badge(g.r(1,3,11,8).r(10,3,11,8).f(7,6,8,2),'down'),
APPLE=apple, JUICE=lambda g:g.poly([(4,6),(18,6),(16,21),(6,21)]).f(3,5,16,2).l(12,5,15,0).f(15,0,4,2).e(7,9,8,2), WINDOW=lambda g:g.f(1,2,9,8).f(12,1,9,9).f(1,12,9,8).f(12,12,9,9), PHONEWAVE=lambda g:g.r(1,1,11,20).f(5,17,3,1).c(10,10.5,6,2,-45,45).c(10,10.5,10.4,2,-40,40),
ROBOT=lambda g:g.r(3,7,16,12).f(7,11,2,3).f(13,11,2,3).f(8,16,6,1).f(10,3,2,4).o(10.5,2.5,2.2).f(0,11,2,4).f(20,11,2,4), HANDBOLT=on(handheld,'bolt'), BLEALL=lambda g:bts(g,7,4).c(10.5,10.5,10.4,2,-40,40).c(10.5,10.5,10.4,2,140,220), TAGMASK=on(tag,'copy'), TAGSOUND=on(tag,'waves'),
APPS=lambda g:g.r(1,6,20,16).e(1,6,1,1).e(20,6,1,1).f(6,2,2,4).f(14,2,2,4).f(7,1,8,2).f(10,9,2,6).f(7,13,8,1).f(8,14,6,1).f(9,15,4,1).f(10,16,2,1).f(5,18,12,2), MACGEN=on(lambda g:g.r(1,3,20,13).t(5,7,'MAC'),'dice'), MACCOPY=on(lambda g:g.r(1,3,20,13).t(5,7,'MAC'),'copy'), YES=lambda g:g.pl([(2,11),(7,16),(18,4)],3), NO=lambda g:g.l(3,3,16,16,3).l(16,3,3,16,3),
)
def TWN(g): return NEW['TWINS'](g)
for n,fn in NEW.items(): icon(n,fn)

NAMES={
'Back':'BACK','WiFi':'WIFI','Bluetooth':'BLUETOOTH','Network':'NETWORK','Protect':'PROTECT','Detectors':'DETECT','GPS':'GPS_MENU','Prank':'FUN','Fun':'FUN','Device':'DEVICE',
'Find Networks':'FIND','Traffic':'TRAFFIC','WiFi Radar':'WIFIRADAR','WiFi Sensing':'SENSING','Connect':'CONNECT','Targets':'TARGETS','Attacks':'ATTACKS',
'Scan AP':'ROUTER','Beacon Sniff':'BEACON_SNIFF','Probe Request Sniff':'PROBE_SNIFF','AP + Client Map':'APMAP','Fox Hunt':'FOX','Wardrive Log':'CAR','Upload Wardrive Logs':'CLOUDUP',
'WiFi Spectrum':'SPECTRUM','Wi-Fi Spectrum':'SPECTRUM','Channel Summary':'CHANNELS','Packet Rate':'RATE','Packet Monitor':'PACKET_MONITOR','PCAP Logger':'PCAP','SAE Commit':'KEY',
'RuView CSI':'RUVIEW','WiFi Body':'BODY','Breathing':'LUNGS','3D Waves':'WAVES','3D Heatmap':'HEAT','3D Subcarriers':'SUBCARR',
'Join WiFi':'JOIN_WIFI','Join Saved WiFi':'WIFISAVED','Start AP':'STARTAP','Host AP Info':'HOSTINFO','Set MACs':'MACTAG','Shutdown WiFi':'WIFIOFF',
'Select APs':'SELAP','View AP Info':'APINFO','Select Stations':'SELSTA','Select probe SSIDs':'SELPROBE','Add SSIDs':'ADDLIST','Generate SSIDs':'GENERATE','Select EP HTML File':'HTML','Clear APs':'CLEARAP','Clear Stations':'CLEARSTA','Clear SSIDs':'CLEARLIST',
'Bluetooth Sniffer':'BLUETOOTH_SNIFF','BLE Radar':'BLERADAR','BLE Spectrum':'BLESPEC','BLE GATT Explorer':'GATT','BadUSB Tools':'USB','Bluetooth Attacks':'BLEATTACK','Chameleon Ultra':'CHAMELEON','Zigbee/Thread Sniff':'MESH',
'LAN Discovery':'LAN','Ping Scan':'PING_SCAN_ICON','ARP Scan':'ARP_SCAN_ICON','Port Scan All':'PORT_SCAN_ICON','Service Scans':'SERVICES','Exposed Services':'EXPOSED','Router/UPnP Audit':'ROUTEROK','Web App Finder':'WEBFIND','API Exposure Scan':'API','Security Headers':'HEADERS','TLS Inspector':'CERT',
'HTTP Scan':'HTTP','HTTPS Scan':'HTTPS','SSH Scan':'SSH','Telnet Scan':'TEL','FTP Scan':'FTP','SMB Scan':'SMB','DNS Scan':'DNS','SMTP Scan':'SMTP','RDP Scan':'RDP','VNC Scan':'VNC','MQTT Scan':'MQTT','MQTT TLS Scan':'MQTTS','MySQL Scan':'MYSQL','Postgres Scan':'PGSQL','Redis Scan':'REDIS',
'Safety Check':'CHECKUP','SHARK GUARD (all-in-1)':'SHARK','Deauth Guard':'SHIELDBOLT','Deauth Alarm':'BELL','Evil Twin Watch':'TWINS','Evil Twin Scan':'TWINFIND','New Device Alert':'NEWDEV','WiFi Audit':'AUDIT','Handshake Watch':'EAPOL','ARP Guard':'ARPGUARD','DNS/MITM Check':'MITM','Rogue DHCP Check':'DHCP','BLE Spam Detect':'BLENO','Pineapple Watch':'PINESCAN_SNIFF','MultiSSID Watch':'MULTI','Pwnagotchi Watch':'PWNAGOTCHI','Detect Pwnagotchi':'PWNAGOTCHI',
'Police Detector':'SIREN','Drone RID Detector':'DRONE','Plate Cameras':'FLOCK','Flock Cameras':'FLOCK','Flock Sniff':'FLOCK','Hidden Cam Finder':'HIDCAM','LAN Camera Finder':'LANCAM','Card Skimmer':'CC_SKIMMERS','Tracker Detect':'TAGFIND','Tracker Watch':'TAGWATCH','WiFi Followers':'STEPS','Tracker Monitor':'STEPS','FindMy Sniff':'FINDMY','Tag Sniffer':'FINDMY','Meta Detect':'GLASSES','Smart Glasses':'GLASSES','Flipper Sniff':'HANDFIND','Gadget Finder':'HANDFIND',
'GPS Data':'GPSDATA','GPS Radar':'GPSRADAR','GPS Sky View':'GPSRADAR','Satellite Info':'STATUS_GPS','IceNav':'ICENAV','Speedometer':'SPEED','Compass':'COMPASS','GPS Clock':'CLOCK','Nav Compass':'NAV_COMPASS_ICON','Waypoint':'FLAG','Add WPT':'ADD_WPT_ICON','GPS POI':'PINSTAR','Mark POI':'PINSTAR','GPS Tracker':'ROUTE','Sensor Radar':'SENSOR_RADAR_ICON','NMEA Stream':'TERM',
'Apps':'APPS','Games':'GAMEPAD','WiFi Pranks':'WIFIFUN','Bluetooth Pranks':'BLEFUN','BLE Name Broadcast':'MEGA','BLE Name Rotator':'BLEROT','BLE Advertiser':'SIGN','BLE Beacon':'LIGHTH','BLE Hunt':'BLEAIM','Shark Hunt: Beacon':'FINBEACON','Shark Hunt: Seeker':'FINFIND',
'Funny Hotspot':'LAUGH','SSID Rotator':'WIFIROT','Guest Counter':'COUNT','Prank Portal':'DOOR','Meme Portal':'MEME','Custom Portal':'WEBPEN','Monkey WiFi':'MONKEY',
'Phone App':'PHONE','Web Control':'WEBCTL','Operator Profile':'PROFILE_ICON','Files':'FILES','Brightness':'BRIGHTNESS','Theme':'DRAW','Settings':'SETTINGS','Safety':'SAFETY','Stop Web Control':'WEBSTOP','Device Info':'DEVICE_INFO','Reboot':'REBOOT',
'Card Control':'SD_UPDATE','Save/Load Files':'FLOPPY','Session Report':'REPORT','Update Firmware':'UPDATE','Delete SD Files':'SDDEL','Delete Selected':'CLEAR_ICO','Attack PIN':'PINPAD','Attack Cap':'HOURGL','IQ Family Watch':'FAMILY','Idle Wallpaper':'WALL',
'Save SSIDs':'SAVE','Save APs':'SAVE','Save Airtags':'SAVE','Load SSIDs':'LOAD','Load APs':'LOAD','Load Airtags':'LOAD',
'Beacon Spam List':'BEACON_LIST_ATTACK','Beacon Spam Random':'BEACON_SPAM_ATTACK','Funny SSID Beacon':'FUNNY_BEACON_ATTACK','Rick Roll Beacon':'RICK_ROLL_BEACON','Probe Req Flood':'PROBE_FLOOD_ATTACK','Evil Portal':'EVILDOOR','Deauth Flood':'DEAUTH_FLOOD_ATTACK','AP Clone Spam':'CLONE','Deauth Targeted':'BOLTAIM','Karma':'KARMA','Bad Msg':'BADMSG','Bad Msg Targeted':'BADAIM','Assoc Sleep':'SLEEP','Assoc Sleep Targ':'SLEEPAIM','SAE Commit Flood':'SAEFLOOD','Channel Switch':'CHSWITCH','Quiet Time':'MUTE','Auth Rush':'KEYBOLT','Mimic Clone':'MASK','Handshake Harvest':'HARVEST',
'Sour Apple':'APPLE','Apple Juice':'JUICE','Swiftpair Spam':'WINDOW','Samsung BLE Spam':'PHONEWAVE','Google BLE Spam':'ROBOT','Flipper BLE Spam':'HANDBOLT','BLE Spam All':'BLEALL','Spoof Airtag':'TAGMASK','FindMy Sound':'TAGSOUND',
'Generate AP MAC':'MACGEN','Generate STA MAC':'MACGEN','Clone AP MAC':'MACCOPY','Clone STA MAC':'MACCOPY','Access Points':'ROUTER','User SSIDs':'BEACON_LIST','Rescan':'REBOOT','Yes':'YES','No':'NO','WiGLE':'CLOUDUP','WDGWars':'CLOUDUP','Both':'CLOUDUP','Upload All':'CLOUDUP','Delete Wardrive Logs':'CLEAR_ICO',
}
# ---- only in the phone app: its own rows and the tools of the other sharks
APP=dict(
REMOTECTL=lambda g:g.r(6,0,10,22).f(9,3,4,4).f(9,9,1,1).f(12,9,1,1).f(9,12,1,1).f(12,12,1,1).f(9,15,1,1).f(12,15,1,1).f(9,18,4,1), TV=lambda g:g.r(0,5,22,14).l(6,0,10,4,1).l(15,0,11,4,1).f(17,8,2,2).f(17,12,2,2).r(3,8,12,8,1),
QR=lambda g:g.r(1,1,8,8).r(13,1,8,8).r(1,13,8,8).f(4,4,2,2).f(16,4,2,2).f(4,16,2,2).f(11,2,1,5).f(11,11,3,3).f(16,11,5,2).f(13,16,3,2).f(18,15,3,3).f(11,19,3,2).f(17,20,3,1).f(2,11,6,1),
SNAKE=lambda g:g.pl([(18,3),(8,3),(8,9),(16,9),(16,16),(3,16)],3).f(1,3,3,3).e(4,17,1,1), MOUSE=lambda g:g.c(10.5,8,7.5,2,180,360).c(10.5,13,7.5,2,0,180).f(3,8,2,6).f(17,8,2,6).f(10,1,2,9).f(3,9,16,1),
SIGNAL=lambda g:g.pl([(0,11),(3,11),(5,3),(8,18),(11,5),(14,15),(16,9),(18,11),(20,11)]), CHIP=lambda g:[g.r(4,4,14,14).f(8,8,6,6)]+[g.f(x,0,2,3).f(x,19,2,3).f(0,x,3,2).f(19,x,3,2) for x in(6,10,14)],
NFC=lambda g:g.r(0,4,14,15).f(3,8,4,3).f(3,14,7,1).c(12,11.5,5.6,2,-45,45).c(12,11.5,9.4,2,-45,45), DOT=lambda g:g.c(10.5,10.5,10).o(10.5,10.5,5), DOC=lambda g:doc(g).f(7,9,8,1).f(7,12,8,1).f(7,15,5,1),
JAM=lambda g:g.c(10.5,10.5,10).l(4,4,16,16), HIDDEN=lambda g:NEW['HIDCAM'](g).l(2,2,18,18), SAVED=lambda g:g.poly([(4,1),(18,1),(18,21),(11,15),(4,21)]).poly([(7,4),(15,4),(15,15),(11,12),(7,15)],0), REACT=lambda g:NEW['CLOCK'](g).f(9,0,4,2),
SKULLCARD=on(card,'copy'), CARDFIND=on(card,'find'), HEX=lambda g:doc(g).t(7,8,'10').t(7,14,'01'), DECODE=on(lock,'find'), SDOK=on(sd,'ok'), IRREP=lambda g:badge(APP['REMOTECTL'](g),'waves'), SATOK=on(sat,'ok'),
)
APPNAMES={'app.sd':'STATUS_SD','app.bright':'BRIGHTNESS','app.device':'DEVICE','app.remote':'GAMEPAD','app.tool':'GENERAL_APPS','app.folder':'FILES','app.card':'NFC','app.wave':'SIGNAL','app.wifi':'WIFI','app.ble':'BLUETOOTH','app.lock':'SAFETY','app.sun':'REMOTECTL','app.chip':'CHIP','app.file':'DOC','app.script':'TERM','app.clock':'CLOCK','app.theme':'DRAW','app.defense':'PROTECT','app.gps':'GPS_MENU','app.prank':'FUN','app.home':'GENERAL_APPS','Shark Guard':'SHARK','app.alert':'BELL','app.check':'CHECKUP','app.attack':'SHIELDBOLT','app.fake':'TWINS','app.spam':'BLENO','app.tracker':'TAGFIND','app.camera':'HIDCAM','app.skimmer':'CC_SKIMMERS','app.network':'NEWDEV','app.privacy':'PROTECT','app.help':'PHONE','app.map':'PINSTAR',
'Sub-GHz':'SIGNAL','NFC':'NFC','125 kHz RFID':'CC_CARD','Infrared':'REMOTECTL','iButton':'DOT','GPIO':'CHIP','Bad USB':'USB','U2F':'SHIELDBOLT',
'Deauth Detector':'SHIELDBOLT','WiFi Scanner':'FIND','Hidden SSID Revealer':'HIDDEN','WPS Scanner':'KEY','ARP Scanner':'ARP_SCAN_ICON','Flock Hunter':'FLOCK','Find My Scanner':'FINDMY','Sniffer':'SNIFFERS','BLE Scanner':'BLUETOOTH_SNIFF','Skimmer Detect':'CC_SKIMMERS','Spectrum Scan':'SPECTRUM','ESB Sniffer':'PING_SCAN_ICON','MouseJack Scan':'MOUSE','Src Finder':'TARGETS','Jamming Detector':'JAM','Saved Profile':'SAVED','SDR Spectrum':'SIGNAL','Record':'DOT','Universal Controller':'REMOTECTL','TV Power':'TV','IR Repeater':'IRREP','Card Reader':'CARDFIND','Card Clone':'SKULLCARD','Dump':'HEX','Decode Access':'DECODE','Wardriver':'CAR','Satellite Scanner':'STATUS_GPS','GPS Guard':'SATOK','Coordinates':'GPS_MENU','Serial Monitor':'TERM','SD File Manager':'FILES','SD Test':'SDOK','Snake':'SNAKE','Reaction Test':'REACT','QR Code':'QR','Ch Analyzer':'CHANNELS','Flock':'FLOCK'}
APP['CC_CARD']=card
# the owner's social media, only in the phone app
APP['INSTAGRAM']=lambda g:g.r(1,1,20,20).e(1,1,2,1).e(1,2,1,1).e(19,1,2,1).e(20,2,1,1).e(1,20,2,1).e(1,19,1,1).e(19,20,2,1).e(20,19,1,1).f(3,3,1,1).f(18,3,1,1).f(3,18,1,1).f(18,18,1,1).c(10.5,10.5,5.2,2).f(15,5,2,2)
APP['YOUTUBE']=lambda g:g.f(1,4,20,14).f(0,6,22,10).e(1,4,1,1).e(20,4,1,1).e(1,17,1,1).e(20,17,1,1).a(8,7,'##....../####..../######../########/########/######../####..../##......',0)
APP['TIKTOK']=lambda g:g.f(10,1,3,17).a(13,1,'#....../##...../###..../.######/..#####/....###').c(7.6,15.4,5.2,2.6)
APP['GITHUB']=lambda g:g.o(10.5,10.5,10.6).a(4,4,'.#..........#./.###......###./.############./.############./##############/##############/##############/##############/.############./..##########../....######..../....######..../....######..../....######..../....######..../....######..../....######....',0).a(3,14,'##..../.##.../..##../...###',0)
APPNAMES.update({'app.apps':'APPS','app.instagram':'INSTAGRAM','app.youtube':'YOUTUBE','app.tiktok':'TIKTOK','app.github':'GITHUB'})
APPLESS=set('''Attacks|Prank|Flock Cameras|Flock Sniff|Police Detector|WiFi Pranks|Bluetooth Pranks|Funny Hotspot|SSID Rotator|Guest Counter|Prank Portal|Meme Portal|Custom Portal|Monkey WiFi|BLE Name Broadcast|BLE Name Rotator|BLE Advertiser|BLE Beacon|BLE Hunt|Flipper Sniff|FindMy Sniff|Meta Detect|Beacon Spam List|Beacon Spam Random|Funny SSID Beacon|Rick Roll Beacon|Probe Req Flood|Evil Portal|Deauth Flood|AP Clone Spam|Deauth Targeted|Karma|Bad Msg|Bad Msg Targeted|Assoc Sleep|Assoc Sleep Targ|SAE Commit Flood|Channel Switch|Quiet Time|Auth Rush|Mimic Clone|Handshake Harvest|Sour Apple|Apple Juice|Swiftpair Spam|Samsung BLE Spam|Google BLE Spam|Flipper BLE Spam|BLE Spam All|Spoof Airtag|FindMy Sound|Generate AP MAC|Generate STA MAC|Clone AP MAC|Clone STA MAC|BadUSB Tools|Bluetooth Attacks|Set MACs|Targets'''.split('|'))
def write_app(path):
    import json
    art={n:g for _,n,g in ICONS}
    for n,fn in APP.items(): g=G(); fn(g); art[n]=g
    both={k:v for k,v in NAMES.items() if k not in APPLESS}; both.update({k:v for k,v in APPNAMES.items() if k!='app.prank'})
    json.dump({k:[''.join('#' if (x,y) in art[v].p else '.' for x in range(N)) for y in range(N)] for k,v in both.items()},open(path,'w'),indent=0,sort_keys=True)
    return len(both)
def bits(g):                                            # XBM as before: a drawn dot is 0
    out=[]
    for y in range(N):
        v=[1]*24
        for x in range(N): v[x]=0 if (x,y) in g.p else 1
        v[22]=v[23]=0
        out+=[sum(v[k*8+i]<<i for i in range(8)) for k in range(3)]
    return out
def write(root):
    o=['#pragma once','','// Written by tools/icons/draw.py, do not edit. %d icons, 22x22, XBM bytes, a drawn dot is 0.'%len(ICONS),
       'PROGMEM static const unsigned char menu_icons[][66] = {']
    for i,n,g in sorted(ICONS,key=lambda a:a[0]): o.append('  { // %d %s\n    %s },'%(i,n,','.join('0x%02X'%b for b in bits(g))))
    o+=['};','']; open(root+'/m5shark/SharkIcons.h','w').write('\n'.join(o))
    o=['#pragma once','','// Written by tools/icons/draw.py, do not edit. The icon of every tile, by its name (sorted).','#include <stdint.h>','#include <string.h>','',
       'struct SharkIconName { const char* name; uint8_t icon; };','static const SharkIconName SHARK_ICON_NAMES[] = {']
    o+=['  {"%s", %d},'%(k,ID[NAMES[k]]) for k in sorted(NAMES,key=lambda s:s.encode())]
    o+=['};','static const uint16_t SHARK_ICON_NAME_COUNT = sizeof(SHARK_ICON_NAMES) / sizeof(SHARK_ICON_NAMES[0]);','static const uint8_t SHARK_ICON_COUNT = %d;'%len(ICONS),'',
        '// -1 when no icon has this name. A space at the end does not count.','inline int sharkIconFor(const char* name) {','  size_t n = strlen(name);','  while (n && name[n - 1] == \' \') n--;','  int lo = 0, hi = SHARK_ICON_NAME_COUNT - 1;','  while (lo <= hi) {','    const int mid = (lo + hi) / 2;','    int c = strncmp(name, SHARK_ICON_NAMES[mid].name, n);','    if (!c && SHARK_ICON_NAMES[mid].name[n]) c = -1;','    if (!c) return SHARK_ICON_NAMES[mid].icon;','    if (c < 0) hi = mid - 1; else lo = mid + 1;','  }','  return -1;','}','']
    open(root+'/m5shark/SharkIconNames.h','w').write('\n'.join(o))
if __name__=='__main__':
    if len(sys.argv)>1: print(write_app(sys.argv[1]),'app icons')
    write(os.path.join(os.path.dirname(os.path.abspath(__file__)),'../..')); print(len(ICONS),'icons,',len(NAMES),'names')
