from adj import *
from wr import load
from PIL import Image,ImageDraw
def blkimg(r,k,tl,p=0):
    ch,pal,ctrl,at=load(r); im=Image.new('RGB',(32,32)); px=im.load(); t=tl(k)
    col=[tuple(pal[(0 if c==0 else p*4+c)*3:(0 if c==0 else p*4+c)*3+3]) for c in range(4)]
    for i in range(16):
        for y in range(8):
            lo=ch[0x1000+t[i]*16+y];hi=ch[0x1008+t[i]*16+y]
            for x in range(8): px[i%4*8+x,i//4*8+y]=col[(lo>>(7-x)&1)|((hi>>(7-x)&1)<<1)]
    return im
if __name__=='__main__':
    S=Image.new('RGB',(16*70,4*330),'#557'); d=ImageDraw.Draw(S); Y=0
    for r,n in((0x04,0x18),(0x10,0x40),(0x21,0x18),(0x3E,0x30)):
        w,h,c,m,tl=meta(r); used=sorted({v for q in live if meta(q)[2]==c for row in meta(q)[3] for v in row})
        d.text((2,Y),'%02X  bottom row: %s'%(r,' '.join('%02X'%v for v in m[7])),fill='yellow'); Y+=12
        for i,k in enumerate(used):
            S.paste(blkimg(r,k,tl,1 if r in(0x21,0x3e) else 0).resize((64,64)),(i%16*70,Y+10)); d.text((i%16*70,Y),'%02X'%k,fill='white')
            if i%16==15 and i!=len(used)-1: Y+=78
        Y+=80
    S.crop((0,0,1120,min(Y,1320))).save('out/blk.png')
