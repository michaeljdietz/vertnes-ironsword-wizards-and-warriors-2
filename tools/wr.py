import world,sys,os
from PIL import Image,ImageDraw
def load(r):
    d=open('gfx/%02X.bin'%r,'rb').read(); return d[:8192],d[8192:8192+96],d[8288],d[8290:]
def draw(r):
    chr_,pal,ctrl,at=load(r); base=0x1000 if ctrl&0x10 else 0; g=world.room(r); H=len(g);W=len(g[0]); im=Image.new('RGB',(W*8,H*8)); px=im.load()
    p=1 if r in(0x21,0x3e) else 0
    col=[tuple(pal[(0 if c==0 else p*4+c)*3:(0 if c==0 else p*4+c)*3+3]) for c in range(4)]
    for ty in range(H):
        for tx in range(W):
            t=g[ty][tx]
            for y in range(8):
                lo=chr_[base+t*16+y];hi=chr_[base+t*16+y+8]
                for x in range(8): px[tx*8+x,ty*8+y]=col[(lo>>(7-x)&1)|((hi>>(7-x)&1)<<1)]
    return im
if __name__=='__main__':
    one=[0x04,0x07,0x09,0x0B,0x0D,0x0E,0x10,0x16,0x19,0x1A,0x1B,0x21,0x23,0x24,0x27,0x2B,0x2C,0x30,0x31,0x32,0x36,0x38,0x3D,0x3E]
    s=Image.new('RGB',(8*200,3*216),'#555'); d=ImageDraw.Draw(s)
    for i,r in enumerate(one):
        im=draw(r); im=im.crop((0,0,256,256)); q=ImageDraw.Draw(im); q.line((0,64,6,64),fill='red'); q.line((0,240,6,240),fill='red'); q.line((0,248,6,248),fill='yellow')
        x,y=i%8*200,i//8*216; s.paste(im.resize((192,192)),(x,y+14)); d.text((x,y),'%02X %dx%d'%((r,)+world.hdr(r)),fill='white')
    s.save('out/one.png')
