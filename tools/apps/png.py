"""The simulator's pictures as PNG, without any extra library."""
import struct,zlib
def ppm(path):
    d=open(path,'rb').read(); h,_,rest=d.partition(b' 255\n'); w,hh=map(int,h.split()[1:3]); return w,hh,rest
def png(path,w,h,rgb,scale=1):
    pal={}; idx=bytearray()
    for i in range(0,len(rgb),3): idx.append(pal.setdefault(rgb[i:i+3],len(pal)))
    assert len(pal)<=16
    rows=bytearray()
    for y in range(h):
        r=[v for v in idx[y*w:y*w+w] for _ in range(scale)]; r+=[0]*(len(r)%2)
        line=b'\0'+bytes(r[i]<<4|r[i+1] for i in range(0,len(r),2)); rows+=line*scale
    def c(t,d): return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
    open(path,'wb').write(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',w*scale,h*scale,4,3,0,0,0))+c(b'PLTE',b''.join(pal))+c(b'IDAT',zlib.compress(bytes(rows),9))+c(b'IEND',b''))
def sheet(paths,out,cols=7,gap=6):
    im=[ppm(p) for p in paths]; w,h=im[0][:2]; rows=-(-len(im)//cols); W,H=cols*(w+gap)+gap,rows*(h+gap)+gap
    b=bytearray(b'\x28\x28\x28'*(W*H))
    for k,(_,_,d) in enumerate(im):
        x,y=gap+k%cols*(w+gap),gap+k//cols*(h+gap)
        for j in range(h): o=((y+j)*W+x)*3; b[o:o+w*3]=d[j*w*3:(j+1)*w*3]
    png(out,W,H,bytes(b))
if __name__=='__main__':
    import sys; sheet(sys.argv[2:],sys.argv[1])
