"""Work on normal maps, used by weapons.py."""
import numpy as np

def blur(x,k):
    """mean of a square with the side 2k+1, wraps around, so the texture still tiles"""
    for axis in (0,1):
        c=np.cumsum(np.concatenate([x.take(range(-k-1,0),axis),x,x.take(range(k),axis)],axis,dtype=np.float64),axis)
        n=x.shape[axis]; x=(c.take(range(2*k+1,2*k+1+n),axis)-c.take(range(n),axis))/(2*k+1)
    return x
def polished(n):
    """The normal map without the grain: enamel and sheet metal looked like hammered brass. The edges of the panels get stronger."""
    xy=(n[...,:2]*2-1)/np.maximum(n[...,2:]*2-1,.2); slope=(xy**2).sum(2); slope=blur(slope,max(1,n.shape[0]//500))
    xy=xy*(1.35*slope/(slope+.012))[...,None]
    out=np.dstack([xy,np.ones(xy.shape[:2])]); out/=np.linalg.norm(out,axis=2,keepdims=True); return (out*.5+.5).astype(np.float32)
