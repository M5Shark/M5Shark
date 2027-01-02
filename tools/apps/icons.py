"""The apps' own icons, 22x22, drawn with the shapes of tools/icons/draw.py."""
import math,os,re
src=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'../icons/draw.py')).read()
ns={}; exec(src[src.index('import math'):src.index('def wifi(')],ns); G=ns['G']
def ring(g):
    for i in range(12):
        a=math.radians(i*30); g.d(round(10.5+9.6*math.cos(a)),round(10.5+9.6*math.sin(a))).d(round(10.5+8.6*math.cos(a)),round(10.5+8.6*math.sin(a)))
    return g
ICONS={
'reef-run':lambda g:g.poly([(2,9),(9,6),(12,1),(14,1),(15,6),(20,9),(18,12),(13,13),(9,16),(9,13),(4,11),(1,15),(0,15),(1,10),(0,5),(1,5)]).e(16,8,1,1).f(2,19,4,3).f(3,17,1,2).f(12,18,3,4).f(13,16,1,2).f(18,19,3,3),
'tower':lambda g:g.f(5,1,14,3).f(2,6,16,4).e(5,7,2,2).e(9,7,2,2).e(13,7,2,2).f(3,11,16,4).e(6,12,2,2).e(10,12,2,2).e(14,12,2,2).f(2,16,17,4).e(5,17,2,2).e(9,17,2,2).e(13,17,2,2).f(0,21,22,1),
'bricks':lambda g:g.f(0,1,6,3).f(7,1,7,3).f(15,1,7,3).f(0,5,9,3).f(10,5,5,3).f(16,5,6,3).f(0,9,6,3).f(7,9,4,3).o(14.5,13.5,2).f(5,19,11,3),
'merge':lambda g:g.r(0,0,9,9).f(3,3,3,3).r(0,13,9,9).f(3,16,3,3).l(4,10,4,11,1).f(8,10,3,2).f(12,4,10,14).f(11,5,11,12).e(15,8,3,2).e(18,9,1,2).e(16,11,2,1).e(15,12,1,1).e(15,13,4,1),
'mines':lambda g:g.o(10.5,11.5,6.6).f(10,1,2,20).f(1,11,20,2).l(4,5,17,18,1).l(17,5,4,18,1).e(7,8,3,3),
'focus':lambda g:g.c(10.5,12,9.4,2).f(9,0,4,2).f(10,2,2,2).f(10,6,2,7).f(10,11,6,2).l(18,2,20,4,2),
'passwords':lambda g:g.r(0,5,22,12).l(3,8,7,12,1).l(7,8,3,12,1).f(5,8,1,5).f(3,10,5,1).l(9,8,13,12,1).l(13,8,9,12,1).f(11,8,1,5).f(9,10,5,1).f(16,12,3,2),
'best-spot':lambda g:g.c(10.5,8,7.6,2).o(10.5,8,2.2).poly([(5,12),(16,12),(10.5,21)]).e(8,8,1,1).f(2,20,6,2).f(14,20,6,2),
'trip':lambda g:g.o(4,17,3.4).o(4,17,1.2,0).pl([(7,17),(14,17),(16,15),(16,13),(14,11),(8,11),(6,9),(6,7),(8,5),(13,5)],1).poly([(14,0),(21,3),(14,7)]).f(13,0,2,11),
'dice':lambda g:g.r(1,1,20,20).f(5,5,3,3).f(14,5,3,3).f(5,14,3,3).f(14,14,3,3).f(9,9,4,4),
'life':lambda g:g.f(8,1,5,5).f(14,7,5,5).f(2,13,5,5).f(8,13,5,5).f(14,13,5,5),
'mirror':lambda g:[g.l(10.5+3*math.cos(a),10.5+3*math.sin(a),10.5+9*math.cos(a+.35),10.5+9*math.sin(a+.35),1).l(10.5+9*math.cos(a+.35),10.5+9*math.sin(a+.35),10.5+6*math.cos(a-.2),10.5+6*math.sin(a-.2),1).l(10.5+3*math.cos(a),10.5+3*math.sin(a),10.5+6*math.cos(a-.2),10.5+6*math.sin(a-.2),1) for a in [math.radians(i*60) for i in range(6)]] and g,
'shark-studio':lambda g:g.f(0,0,16,6).f(0,6,2,16).f(4,8,18,6).f(4,16,12,6).e(3,2,7,2).e(7,10,6,2).e(16,10,3,2).e(7,18,4,2),
# SharkDeck
'something_new':lambda g:g.f(1,18,20,2).f(2,14,2,3).f(5,12,2,5).f(8,15,2,2).f(18,14,2,3).f(12,3,4,14).f(17,2,2,2).f(9,2,2,2).f(17,7,3,2).f(8,7,3,2),
'rush_hour':lambda g:g.o(6.5,6.5,6.4).o(6.5,6.5,4.4,0).f(6,3,2,4).f(6,6,4,2).f(1,18,3,3).f(5,16,3,5).f(9,14,3,7).f(13,9,3,12).f(17,4,3,17),
'zigbee_channel':lambda g:g.f(1,2,3,12).f(6,5,3,9).f(11,11,3,3).f(16,3,3,11).f(0,16,20,2).f(11,19,3,1).f(10,20,5,1).f(9,21,7,1),
'bluetooth_lanes':lambda g:g.r(0,1,6,20).r(8,1,6,20).r(16,1,6,20).f(2,12,2,7).f(10,5,2,14).f(18,15,2,4),
}
def rows(g): return [sum(1<<(23-x) for x in range(22) if (x,y) in g.p) for y in range(22)]
def hexed(name): g=G(); ICONS[name](g); return ''.join('%06x'%r for r in rows(g))
if __name__=='__main__':
    for n in ICONS:
        g=G(); ICONS[n](g); print(n); print('\n'.join(''.join('#' if (x,y) in g.p else '.' for x in range(22)) for y in range(22)))
