import sys
from PIL import Image
import os; rom=open(os.environ['IRONSWORD_ROM'],'rb').read()[16:]; b5=rom[5*32768:6*32768]; b2=rom[2*32768:3*32768]
R=lambda a:b5[a-0x8000]; W=lambda a:R(a)|R(a+1)<<8
def hdr(r): p=b2[0x193b+r]|b2[0x197a+r]<<8; return b2[p-0x8000]+1,b2[p-0x8000+1]+1
def room(r):
    t=0x88AF+6*r; w,h=hdr(r); a,b,c=W(t),W(t+2),W(t+4)
    out=[]
    for ty in range(h*32):
        row=[]
        for tx in range(w*32):
            pg=R(a+(ty>>5)*w+(tx>>5)); m=R(W(b+2*pg)+((ty>>2)&7)*8+((tx>>2)&7)); row.append(R(W(c+2*m)+(ty&3)*4+(tx&3)))
        out.append(row)
    return out
if __name__=='__main__':
    import collections
    for r in range(0x3f):
        try: g=room(r)
        except Exception as e: print('%02X'%r,'ERR',e); continue
        w,h=hdr(r); print('%02X %dx%d'%(r,w,h),end='; ')
