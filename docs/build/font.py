# makes shark.woff: the device's small letters (glcdfont.c of TFT_eSPI, BSD licence) as a web font. usage: PYTHONPATH=<folder with fontTools> python3 font.py glcdfont.c
import re, sys, os
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
B=os.path.dirname(os.path.abspath(__file__))+'/'
src=open(sys.argv[1]).read(); src=src[src.index('font[]'):]; src=src[src.index('{')+1:src.index('}')]; src=re.sub(r'//.*|/\*.*?\*/','',src)
D=[int(x,0) for x in re.findall(r'0x[0-9a-fA-F]+|\b\d+\b',src)]; P=100
def glyph(cols):
    pen=TTGlyphPen(None); seen=set()
    on=lambda x,y:0<=x<len(cols) and 0<=y<8 and cols[x]>>y&1
    for y in range(8):
        x=0
        while x<len(cols):
            if not on(x,y): x+=1; continue
            e=x
            while on(e,y): e+=1
            t,b=(7-y)*P,(6-y)*P; pen.moveTo((x*P,b)); pen.lineTo((x*P,t)); pen.lineTo((e*P,t)); pen.lineTo((e*P,b)); pen.closePath(); x=e
    return pen.glyph()
names=['.notdef']; G={'.notdef':glyph([127,65,65,127])}; M={'.notdef':(500,0)}; C={}
for c in range(32,127):
    cols=D[c*5:c*5+5]
    while cols and not cols[-1]: cols.pop()
    while cols and not cols[0]: cols.pop(0)
    n=f'c{c}'; names.append(n); G[n]=glyph(cols); M[n]=((len(cols)+1)*P if cols else 4*P,0); C[c]=n
for a,b in {0x2019:39,0x2018:39,0x2011:45,0x2013:45,0xA0:32}.items(): C[a]=f'c{b}'
f=FontBuilder(800,isTTF=True); f.setupGlyphOrder(names); f.setupCharacterMap(C); f.setupGlyf(G); f.setupHorizontalMetrics(M); f.setupHorizontalHeader(ascent=700,descent=-100)
f.setupNameTable({'familyName':'Shark','styleName':'Regular'}); f.setupOS2(sTypoAscender=700,sTypoDescender=-100,sTypoLineGap=0,usWinAscent=700,usWinDescent=100,sxHeight=500,sCapHeight=700,fsSelection=192,version=4); f.setupPost()
f.font.flavor='woff'; f.save(B+'shark.woff'); print(os.path.getsize(B+'shark.woff'),'bytes',len(names),'letters')
