import world,collections
from world import *
def meta(r):
    t=0x88AF+6*r; w,h=hdr(r); a,b,c=W(t),W(t+2),W(t+4)
    m=[[R(W(b+2*R(a+(y>>3)*w+(x>>3)))+(y&7)*8+(x&7)) for x in range(w*8)] for y in range(h*8)]
    tl=lambda k:tuple(R(W(c+2*k)+i) for i in range(16))
    return w,h,c,m,tl
live=[int(f,16) for f in '00 02 03 04 07 09 0A 0B 0D 0E 0F 10 11 12 13 14 16 17 18 19 1A 1B 1C 1D 1E 1F 20 21 22 23 24 26 27 28 2A 2B 2C 2D 2E 2F 30 31 32 34 35 36 37 38 39 3A 3B 3C 3D 3E'.split()]
A=collections.defaultdict(lambda:collections.defaultdict(collections.Counter))
tiles={}
for r in live:
    w,h,c,m,tl=meta(r)
    for y in range(h*8-1):
        for x in range(w*8): A[c][m[y][x]][m[y+1][x]]+=1
one=[r for r in live if hdr(r)[1]==1]
if __name__=='__main__':
    for r in one:
        w,h,c,m,tl=meta(r); bot=m[7]; solid=collections.Counter(v for row in m for v in row).most_common(4)
        miss=[]
        res=[]
        for v in bot:
            q=A[c][v].most_common(2); res.append((v,q))
        s=dict(res); print('%02X set %04X pages %d uniq bottom %s'%(r,c,w,{('%02X'%k):[('%02X'%a,n) for a,n in q] for k,q in s.items()}))
    byset=collections.defaultdict(list)
    for r in live: byset[meta(r)[2]].append('%02X'%r)
    print({('%04X'%k):v for k,v in byset.items()})
