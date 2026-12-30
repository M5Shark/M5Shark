# makes ../img/icons.png: every menu icon of the device without the theme's dotted shadow. One row for each page of the menu, one column for each tile;
# the left half is green, the right half black (for a chosen tile). Reads ../img/screens.png (all pages of the menu in one picture) and data.json; needs only ffmpeg.
import json, os, subprocess
B=os.path.dirname(os.path.abspath(__file__))+'/'; d=json.load(open(B+'data.json')); W,H=2160,2240
raw=subprocess.run(['ffmpeg','-v','error','-i',B+'../img/screens.png','-f','rawvideo','-pix_fmt','rgb24','-'],capture_output=True,check=True).stdout; assert len(raw)==W*H*3
N=22; rows=max((m['p']+(len(m['t'])-1)//8*2)//2 for m in d['menus'].values())+1; w=N*16; out=bytearray(w*rows*N*4)
for m in d['menus'].values():
    for i,t in enumerate(m['t']):
        page=m['p']+i//8*2; k=i%8; ox=page%d['w']*240+4+118*(k%2)+6; oy=page//d['w']*320+40+56*(k>>1)+14
        on={(x,y) for y in range(N) for x in range(N) if raw[((oy+y)*W+ox+x)*3+1]>=150}
        near=lambda x,y:sum((x+a,y+b) in on for a in(-1,0,1) for b in(-1,0,1) if a or b)
        on={p for p in on if near(*p)}                                       # no single dots
        for x,y in on:
            for half,c in((0,(0,255,0,255)),(8,(0,0,0,255))): o=((page//2*N+y)*w+(half+k)*N+x)*4; out[o:o+4]=bytes(c)
subprocess.run(['ffmpeg','-v','error','-y','-f','rawvideo','-pix_fmt','rgba','-s',f'{w}x{rows*N}','-i','-','-compression_level','100','-pred','mixed',B+'../img/icons.png'],input=bytes(out),check=True); print(w,rows*N,rows,'rows')
