from PIL import Image,ImageDraw,ImageFont
import glob
f=ImageFont.load_default(15); R=sorted(x[-6:-4] for x in glob.glob('out/top_*.ppm'))
for part in (0,1):
    r=R[part*12:part*12+12]; s=Image.new('RGB',(6*200+6,4*(268+20)),'#222'); d=ImageDraw.Draw(s)
    for i,n in enumerate(r):
        for b,p in enumerate(('top','bot')):
            x=4+i%6*200; y=(i//6*2+b)*288
            d.text((x,y+1),'room %s %s'%(n,'top' if b==0 else 'bottom'),fill='white',font=f)
            try: s.paste(Image.open(f'out/{p}_{n}.ppm').resize((196,263)),(x,y+20))
            except Exception: d.text((x+20,y+120),'(not reached)',fill='gray',font=f)
    s.save('out/tops-and-bottoms-%d.png'%(part+1))
