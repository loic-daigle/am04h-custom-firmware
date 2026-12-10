import numpy as np
from PIL import Image
from scipy.signal import find_peaks
def fit(i):
    a=np.asarray(Image.open(f'cal/p{i}_rect.png').convert('L')).astype(float)
    out={}
    for name,p in (('x',np.median(a,axis=0)),('y',np.median(a,axis=1))):
        pk,_=find_peaks(p,distance=30,prominence=8)
        pos=pk/4.0; sol=np.array([1.0,0.0])
        for it in range(5):
            k=np.round(((pos-sol[1])/sol[0]-0.5)/10)
            A=np.vstack([k*10+0.5,np.ones_like(k)]).T
            err=pos-A@sol; keep=abs(err)<(2 if it else 4)
            sol=np.linalg.lstsq(A[keep],pos[keep],rcond=None)[0]
        err=pos-A@sol
        out[name]=sol; print(f'p{i} {name}: vis={sol[0]:.4f}*t+{sol[1]:.2f} inliers {keep.sum()}/{len(pos)} rms {np.sqrt((err[keep]**2).mean()):.2f}')
    return out
def true(i,F,vx,vy):
    return ((vx-F['x'][1])/F['x'][0], (vy-F['y'][1])/F['y'][0])
if __name__=='__main__':
    for i in range(3): fit(i)
