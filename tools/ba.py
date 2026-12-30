from PIL import Image,ImageDraw,ImageFont
f=ImageFont.load_default(20); R=['03','14','20','0B','3E','33']
s=Image.new('RGB',(6*268+90,2*352+34),'#222'); d=ImageDraw.Draw(s)
for i,r in enumerate(R):
    d.text((90+i*268,6),'room '+r,fill='white',font=f)
    for j,p in enumerate(('v14','v2')): s.paste(Image.open(f'out/{p}_{r}.ppm'),(90+i*268,32+j*352))
d.text((8,180),'v1.4',fill='white',font=f); d.text((8,532),'v2.0',fill='white',font=f)
s.save('out/before-after.png')
