#!/usr/bin/env python3
"""Turns the two drawn pose sheets (4 x 3 moods) into the shark pet: 12 moods, 4 frames, 4 themes, 64x64, 2 bits a pixel.
usage: make.py [--preview out.png]    writes ../../m5shark/SharkProfileSprites.h (needs ffmpeg)"""
import os,re,subprocess,sys,random
H=os.path.dirname(os.path.abspath(__file__)); OUT=H+'/../../m5shark/SharkProfileSprites.h'
MOODS='IDLE SWIM CURIOUS HAPPY SLEEP SCAN ALERT HUNGRY SAD GRUMPY AFFECTION LEVEL_UP'.split()
W,HT=1536,1024; CW,ROWS=W//4,(0,326,658,HT)
def load(p):
  r=subprocess.run(['ffmpeg','-v','error','-i',p,'-vf',f'scale={W}:{HT}:flags=neighbor,format=rgb24','-f','rawvideo','-'],capture_output=True,check=True).stdout
  return [[r[(y*W+x)*3+1]>110 for x in range(W)] for y in range(HT)]
def boxes(s,i):
  X,Y=i%4*CW,ROWS[i//4]; pts=[(x,y) for y in range(ROWS[i//4+1]-Y) for x in range(CW) if s[Y+y][X+x]]
  xs=[p[0] for p in pts]; ys=[p[1] for p in pts]; return X+min(xs),Y+min(ys),X+max(xs)+1,Y+max(ys)+1
def shrink(s,box,scale,ox,oy):
  """One pixel out of each area. Dark lines inside the body are thin, so they win a little."""
  o=[[0]*64 for _ in range(64)]
  for y in range(64):
    for x in range(64):
      x0,y0=box[0]+(x-ox)*scale,box[1]+(y-oy)*scale; n=c=0
      for k in range(8):
        for l in range(8):
          a,b=int(x0+(l+.5)*scale/8),int(y0+(k+.5)*scale/8); n+=1
          if 0<=a<W and 0<=b<HT and box[0]<=a<box[2] and box[1]<=b<box[3]: c+=s[b][a]
      o[y][x]=2 if c/n>.5 else 0
  return o
def moods():
  A,B=load(H+'/poses-1.png'),load(H+'/poses-2.png'); r=[]
  for i in range(12):
    a,b=boxes(A,i),boxes(B,i); u=(min(a[0],b[0]),min(a[1],b[1]),max(a[2],b[2]),max(a[3],b[3]))      # both poses keep their place
    sc=max((u[2]-u[0])/62,(u[3]-u[1])/61); ox=(64-(u[2]-u[0])/sc)/2; oy=63-(u[3]-u[1])/sc
    p,q=(shrink(s,u,sc,ox,oy) for s in(A,B)); up=lambda g:g[1:]+[[0]*64]
    r.append([p,up(p),q,up(q)] if MOODS[i] in('SWIM','HAPPY','LEVEL_UP','AFFECTION') else [p,p,q,q])
  return r
def theme(g,t,m,f):
  """Every theme has its own air around the same shark, in the soft colour."""
  if not t: return g
  g=[r[:] for r in g]; near=lambda x,y:any(g[b][a]==2 for b in range(max(0,y-2),min(64,y+3)) for a in range(max(0,x-2),min(64,x+3)))
  lit=lambda c:2 in c
  inside=lambda x,y:lit(g[y][:x]) and lit(g[y][x+1:]) and any(g[b][x]==2 for b in range(y)) and any(g[b][x]==2 for b in range(y+1,64))   # the belly stays clean
  free=[[not near(x,y) and not inside(x,y) for x in range(64)] for y in range(64)]
  def dot(x,y):
    if 0<=x<64 and 0<=y<64 and free[y][x]: g[y][x]=1
  if t==1:                                                                     # code rain
    R=random.Random(7)
    for c in range(1,64,6):
      a,n=R.randrange(64),R.randrange(12,30)
      for k in range(0,n,5):
        y=(a+k+f*5)%68; z=R.randrange(8)
        for b in range(3):
          for d in range(3):
            if (z*37+b*5+d*11)%3 or b==1: dot(c+d,y+b)
  elif t==2:                                                                   # broken signal
    o=[r[:] for r in g]
    if f in(1,3):
      for y0,n,s in(((14,4,3),(40,3,-3)) if f==1 else ((26,3,-3),(50,4,2))):
        for y in range(y0,y0+n): g[y]=[o[y][x-s] if 0<=x-s<64 else 0 for x in range(64)]
    for y in range((f*2)%8,64,8):
      for x in range(0,64): 
        if x%16<9: dot(x,y)
  else:                                                                        # a web in the corner
    import math
    for a in range(18,90,18):
      for k in range(0,300): dot(int(k*.3*math.cos(math.radians(a))),int(k*.3*math.sin(math.radians(a))))
    for r in range(9,64,9):
      for j in range(5):
        a,b=math.radians(j*18),math.radians(j*18+18)
        for k in range(60):
          t2=k/60; q=r-1.6*math.sin(math.pi*t2)
          dot(int(q*((1-t2)*math.cos(a)+t2*math.cos(b))),int(q*((1-t2)*math.sin(a)+t2*math.sin(b))))
  return g
def pack(g):
  v=[c for r in g for c in r]; return bytes(v[i]<<6|v[i+1]<<4|v[i+2]<<2|v[i+3] for i in range(0,4096,4))
M=moods(); art={(t,m,f):theme(M[m][f],t,m,f) for t in range(4) for m in range(12) for f in range(4)}
if '--preview' in sys.argv:
  rows=[(0,0),(0,2),(1,0),(2,1),(3,0)]; b=bytearray()
  for t,f in rows:
    for y in range(64):
      for m in range(12):
        for x in range(64): b+=bytes([(0,0,0),(0,95,25),(0,255,66)][art[t,m,f][y][x]])
  subprocess.run(['ffmpeg','-v','error','-y','-f','rawvideo','-pix_fmt','rgb24','-s',f'768x{64*len(rows)}','-i','-','-vf','scale=iw*2.5:-1:flags=neighbor',sys.argv[sys.argv.index('--preview')+1]],input=bytes(b),check=True); sys.exit()
src=open(OUT).read(); n=0
for (t,m,f),g in art.items():
  name='SHARK_'+('','MATRIX_','CYBER2077_','SPIDER_')[t]+f'PET_{MOODS[m]}_FRAME_{f}'; d=pack(g)
  body='\n'.join('  '+' '.join(f'0x{c:02X},' for c in d[i:i+16]) for i in range(0,1024,16))
  src,k=re.subn(r'(uint8_t '+name+r'\[1024\][^{]*\{).*?(\};)',lambda z:z[1]+'\n'+body+'\n'+z[2],src,count=1,flags=re.S); assert k==1,name; n+=1
open(OUT,'w').write(src.replace('// Generated from normal, Spider, Matrix and Cyber 2077 shark PFP sheets.','// Pet frames are made by tools/pet/make.py from its two pose sheets.')); print(n,'frames')
