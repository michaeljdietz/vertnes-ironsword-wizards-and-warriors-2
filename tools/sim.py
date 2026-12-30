from py65.devices.mpu6502 import MPU
import collections
import sys; b8=open(sys.argv[1],'rb').read()[16+8*32768:16+9*32768]  # bank 8 of a ROM made with transformer 1.x
class Mem:
    def __init__(s,sy,room):
        s.r=bytearray(2048); s.r[0]=0; s.r[2]=0; s.r[3]=sy; s.r[0x42]=room
        s.r[0x452]=0x66; s.r[0x453]=0xBA; s.r[0x700]=175
        s.ci=bytearray(1024)
        for r in range(30):
            for c in range(32): s.ci[r*32+c]=r+1
        s.t=0;s.a=0;s.buf=0;s.band=0;s.x=0;s.y=0;s.fy=[0,0];s.m=[[0]*16 for _ in range(2)];s.reads=0
    def __getitem__(s,a):
        if a<0x2000: return s.r[a&2047]
        if a==0x2002: s.t=0; return 0x80
        if a==0x2007:
            v=s.buf; s.buf=s.ci[s.a&0x3ff]; s.a+=1; s.reads+=1; return v
        if a>=0x8000: return b8[a-0x8000]
        return 0
    def __setitem__(s,a,v):
        if a<0x2000: s.r[a&2047]=v
        elif a==0x2006:
            if s.t==0: s.hi=v
            else: s.a=(s.hi<<8)|v
            s.t^=1
        elif a==0x4110: s.band=v
        elif a==0x4111: s.x=v
        elif a==0x4112: s.y=v
        elif a==0x4113:
            if s.x==5: s.m[s.band][s.y]=v
            s.x+=1
        elif a==0x4116: s.fy[s.band]=v
        elif a==0x4117: s.m[0]=[0]*16
def run(sy,room=0x11):
    m=Mem(sy,room); c=MPU(memory=m,pc=0x8000); n=0
    while c.pc!=0x447 and n<200000: c.step(); n+=1
    assert c.pc==0x447
    def lines(b,h):
        o=[]
        for dy in range(h):
            q=dy+m.fy[b]; t=m.m[b][q>>3]; o.append(None if t==0 else (t-1)*8+(q&7))
        return o
    return lines(0,60),[(sy+i)%240 for i in range(176)],lines(1,44)
if __name__=='__main__':
    d=collections.Counter(); 
    for sy in range(1,240):
        t,p,b=run(sy)
        idx={v:i for i,v in enumerate(t)}
        dup=[(i,idx[v]) for i,v in enumerate(b) if v in idx]
        cont=((t[-1]+1)%240==p[0], (p[-1]+1)%240==b[0], all((t[i]+1)%240==t[i+1] for i in range(59)), all((b[i]+1)%240==b[i+1] for i in range(43)))
        intop=len(set(t)&set(p)); 
        d[(len(dup),dup[0],dup[-1],intop,len(set(b)&set(p)),cont)]+=1
    print("scrolled: (dup lines, first(bottom,top), last, top∩play, bot∩play, continuity[topjoin,botjoin,top,bot]) -> count of sy")
    for k,v in d.items(): print(k,v)
    t,p,b=run(0)
    print('sy=0 top source tile rows',sorted(collections.Counter(v//8 for v in t).items()))
    print('sy=0 bottom source tile rows',sorted(collections.Counter(v//8 for v in b).items()))
