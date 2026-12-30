import world
from world import *
def W2(a): return b2[a-0x8000]
def parse(r):
    p=b2[0x193b+r]|b2[0x197a+r]<<8; y=0
    g=lambda i:W2(p+i)
    y=5+6 # 40,41,46,ef,c4 then 37-3c
    n=g(y); y+=1
    if n: bank=g(y); y+=1+n   # chr loads
    y+=0
    pal=[g(y+i) for i in range(13)]; y+=13
    c=g(y); y+=1
    L=[[g(y+5*i+j) for j in range(5)] for i in range(c)]; y+=5*c
    n2=g(y); ptr=g(y+1)|g(y+2)<<8; y+=3
    ents=[[W2(ptr+5*i+j) for j in range(5)] for i in range(n2)] if n2 and ptr>=0x8000 else []
    cam=[g(y+i) for i in range(8)]
    return L,ents,cam
if __name__=='__main__':
    for r in range(0x3f):
        L,e,cam=parse(r); print('%02X %dx%d'%((r,)+hdr(r)),'L:',' '.join(bytes(x).hex() for x in L),'| ents %d'%len(e),'| start x %d y %d cam %d,%d'%(cam[4]*256+cam[5],cam[6]*256+cam[7],cam[0]*256+cam[1],cam[2]*256+cam[3]))
