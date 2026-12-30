import sys,glob
from PIL import Image,ImageDraw
pre,out=sys.argv[1:3]; sel=sys.argv[3].split(',') if len(sys.argv)>3 else None; n=int(sys.argv[4]) if len(sys.argv)>4 else 8
fs=sorted(glob.glob(pre+'_*.ppm')); fs=[f for f in fs if not sel or f[-6:-4] in sel]
sc=float(sys.argv[5]) if len(sys.argv)>5 else .7
W,H=int(256*sc),int(344*sc); r=(len(fs)+n-1)//n
s=Image.new('RGB',(n*(W+4),r*(H+14)),'#444'); d=ImageDraw.Draw(s)
for i,f in enumerate(fs):
    x,y=i%n*(W+4),i//n*(H+14); s.paste(Image.open(f).resize((W,H)),(x,y+12)); d.text((x+2,y),f[-6:-4],fill='white')
s.save(out)
