import os
import sys
from PIL import Image, ImageDraw, ImageFont
f=ImageFont.truetype(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','assets','fonts','Inter-Bold.otf'),13)
def lab(i,box,Z,name):
    im=Image.open(f'cal/p{i}_rect.png').resize((320*Z,240*Z),Image.LANCZOS)
    x0,y0,x1,y1=box; c=im.crop((x0*Z,y0*Z,x1*Z,y1*Z))
    out=Image.new('RGB',(c.width+34,c.height+20),'white'); out.paste(c,(34,20)); d=ImageDraw.Draw(out)
    for x in range(x0,x1):
        X=34+(x-x0)*Z; d.line([X,12 if x%5 else 6,X,20],fill='red' if x%10==0 else 'black')
        if x%10==0: d.text((X-7,-2),str(x),fill='red',font=f)
    for y in range(y0,y1):
        Y=20+(y-y0)*Z; d.line([26 if y%5 else 20,Y,34,Y],fill='red' if y%10==0 else 'black')
        if y%10==0: d.text((0,Y-7),str(y),fill='red',font=f)
    out.save(name)
if __name__=='__main__':
    i=int(sys.argv[1]); b=tuple(map(int,sys.argv[2:6])); lab(i,b,int(sys.argv[6]),sys.argv[7])
