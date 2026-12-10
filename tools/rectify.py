import sys, numpy as np
from PIL import Image
def corners(im):
    a=np.asarray(im).astype(int); r,g,b=a[...,0],a[...,1],a[...,2]
    m=(r>140)&(g>140)&(b<110)&(abs(r-g)<70)
    from scipy import ndimage
    lab,n=ndimage.label(ndimage.binary_dilation(m,iterations=3))
    sizes=ndimage.sum(m,lab,range(1,n+1))
    keep=np.isin(lab,[k+1 for k,v in enumerate(sizes) if v>=1500])
    ys,xs=np.nonzero(keep&m)
    s=xs+ys; d=xs-ys
    tl=(xs[s.argmin()],ys[s.argmin()]); br=(xs[s.argmax()],ys[s.argmax()])
    tr=(xs[d.argmax()],ys[d.argmax()]); bl=(xs[d.argmin()],ys[d.argmin()])
    return tl,tr,br,bl
def coeffs(src,dst):
    A=[];B=[]
    for (x,y),(u,v) in zip(dst,src):
        A.append([x,y,1,0,0,0,-u*x,-u*y]); B.append(u)
        A.append([0,0,0,x,y,1,-v*x,-v*y]); B.append(v)
    return np.linalg.solve(np.array(A,float),np.array(B,float))
S=4
MANUAL={'cal/p1.jpg':[(524,404),(1759,417),(1764,1305),(491,1295)],'cal/p2.jpg':[(539,370),(1589,367),(1596,1121),(526,1124)]}
for f in sys.argv[1:]:
    im=Image.open(f).convert('RGB')
    c=MANUAL.get(f) or corners(im); print(f,c)
    # yellow outline pixel centres = screen px 0 and 319/239
    dst=[(0.5*S,0.5*S),(319.5*S,0.5*S),(319.5*S,239.5*S),(0.5*S,239.5*S)]
    k=coeffs(c,dst)
    out=im.transform((320*S,240*S),Image.PERSPECTIVE,k,Image.BICUBIC)
    out.save(f.replace('.jpg','_rect.png'))
