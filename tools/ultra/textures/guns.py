"""Model work for weapons.py: view models for pistols that only have a model for the ground, a picture for the DC-15S, icons."""
import struct,time
import numpy as np
from PIL import Image,ImageFilter
import pbr
from upscale import playing

def surfaces(d):
    """(offset, frames, vertices, triangles, place of the triangles, of the texture coordinates, of the points) of each surface of an .md3"""
    at,=struct.unpack_from("<i",d,100)
    for _ in range(struct.unpack_from("<i",d,84)[0]):
        _,f,_,v,t,tri,_,st,xyz,end=struct.unpack_from("<10i",d,at+68)
        yield at,f,v,t,at+tri,at+st,at+xyz
        at+=end
def picture(d,at):
    """the name of the picture of the surface at `at`, without the ending"""
    first=at+struct.unpack_from("<i",d,at+92)[0]; name=d[first:first+64].split(b"\0")[0].decode("latin1").lower()
    return name[:-4] if name[-4:] in (".jpg",".tga",".png") else name
def shape(d):
    """points, texture coordinates and triangles of every surface, first frame"""
    return [(np.frombuffer(d,"<i2",v*4,xyz).reshape(-1,4)[:,:3]/64,np.frombuffer(d,"<f4",v*2,st).reshape(-1,2),
             np.frombuffer(d,"<i4",t*3,tri).reshape(-1,3)) for _,_,v,t,tri,st,xyz in surfaces(d)]
def tags(d):
    n,=struct.unpack_from("<i",d,80); at,=struct.unpack_from("<i",d,96)
    return {d[at+112*i:at+112*i+64].split(b"\0")[0].decode():(at+112*i+64,np.array(struct.unpack_from("<12f",d,at+112*i+64))) for i in range(n)}

def without(d,surface):
    """the model without one of its surfaces"""
    first,=struct.unpack_from("<i",d,100); end,=struct.unpack_from("<i",d,104); keep=[]
    for at,*_ in surfaces(d):
        if d[at+4:at+68].split(b"\0")[0].decode("latin1")!=surface: keep.append(d[at:at+struct.unpack_from("<i",d,at+104)[0]])
    left=b"".join(keep); out=bytearray(d[:first]+left+d[end:])
    struct.pack_into("<i",out,84,len(keep)); struct.pack_into("<i",out,104,first+len(left))
    return bytes(out)

def held(d,hand,axes,muzzle,size):
    """Turns a model from the ground so that it lies in the hand of `hand` (its _hand.md3), first frame.
    axes: where the x, y and z of the model point in the view (x forward, y left, z up); muzzle: where the tip of the barrel goes."""
    tag=tags(hand)["tag_weapon"][1]; turn=np.array(axes,float); out=bytearray(d)
    into=np.array(tag[3:]).reshape(3,3); flash=tags(d)["tag_flash"]
    start=np.array(muzzle)-flash[1][:3]@turn*size
    place=lambda p: ((start+p@turn*size)-tag[:3])@into.T
    low,high=[],[]
    for at,f,v,_,_,_,xyz in surfaces(d):
        a=np.frombuffer(d,"<i2",v*f*4,xyz).reshape(-1,4); p=place(a[:,:3]/64); low.append(p.min(0)); high.append(p.max(0))
        n=a[:,3].astype(int)&65535; lat,lng=(n>>8)*2*np.pi/255,(n&255)*2*np.pi/255             # a normal is two angles, a byte each
        w=np.dstack([np.cos(lat)*np.sin(lng),np.sin(lat)*np.sin(lng),np.cos(lng)])[0]@turn@into.T
        code=lambda x: np.round(x%(2*np.pi)*255/(2*np.pi)).astype(int)&255
        n=code(np.arctan2(w[:,1],w[:,0]))<<8|code(np.arccos(w[:,2].clip(-1,1)))
        out[xyz:xyz+a.nbytes]=np.column_stack([np.round(p*64),n.astype("<u2").view("<i2")]).astype("<i2").tobytes()
    low,high=np.min(low,0),np.max(high,0); at,=struct.unpack_from("<i",d,92)
    for i in range(struct.unpack_from("<i",d,76)[0]): struct.pack_into("<10f",out,at+56*i,*low,*high,0,0,0,np.linalg.norm(np.maximum(-low,high)))
    struct.pack_into("<12f",out,flash[0],*place(flash[1][:3]),*into.T.reshape(-1))      # the shot leaves straight ahead
    return bytes(out)

def painted(d,colours,size=512):
    """Pictures for a model whose own ones are lost: one plain colour a surface, darker in the corners, worn on the edges.
    Returns [(picture, shine)]."""
    torch=pbr.torch; parts=shape(d); device=pbr.device
    tri=torch.tensor(np.concatenate([p[t] for p,_,t in parts]),dtype=torch.float32,device=device); a,b,c=tri.unbind(1); ab,ac=b-a,c-a
    sides={}; corner=lambda p: tuple(np.round(p*32).astype(int))               # the edges where the surface turns sharply
    for p,_,t in parts:
        for x in t:
            n=np.cross(p[x[1]]-p[x[0]],p[x[2]]-p[x[0]]); n=n/(np.linalg.norm(n)+1e-9)
            for i in range(3): sides.setdefault(frozenset((corner(p[x[i-1]]),corner(p[x[i-2]]))),[]).append(n)
    sharp={k for k,n in sides.items() if min(a@b for a in n for b in n)<.8}
    rng=np.random.default_rng(5); rays=rng.normal(size=(32,3)); rays/=np.linalg.norm(rays,axis=1)[:,None]; out=[]
    for (p,uv,t),colour in zip(parts,colours):
        place=np.zeros((size,size,3),np.float32); normal=np.zeros_like(place); edge=np.ones((size,size),np.float32); used=np.zeros((size,size),bool)
        for x in t:
            q=uv[x]; q=(q-np.floor(q.min(0)+1e-4))*size; u0,v0=np.floor(q.min(0)).astype(int)-2; u1,v1=np.ceil(q.max(0)).astype(int)+3
            m=np.array([q[1]-q[0],q[2]-q[0]]).T; n=np.cross(p[x[1]]-p[x[0]],p[x[2]]-p[x[0]]); area=np.linalg.norm(n)
            if abs(np.linalg.det(m))<1e-6 or area<1e-6: continue
            uu,vv=np.meshgrid(np.arange(u0,u1),np.arange(v0,v1)); w=np.linalg.solve(m,np.array([uu.ravel()+.5-q[0,0],vv.ravel()+.5-q[0,1]]))
            k=np.vstack([1-w.sum(0),w]); far=np.array([abs(np.linalg.det(m))/(np.linalg.norm(q[i-1]-q[i-2])+1e-6) for i in range(3)])[:,None]*k   # pixels from each edge
            ok=far.min(0)>-2                                                   # two pixels over the edge, against seams
            near=np.min([f if frozenset((corner(p[x[i-1]]),corner(p[x[i-2]]))) in sharp else np.full_like(f,99) for i,f in enumerate(far)],0)
            y,z=vv.ravel()[ok]%size,uu.ravel()[ok]%size; place[y,z]=(k[:,ok].clip(0,1).T@p[x]); normal[y,z]=-n/area
            edge[y,z]=np.clip(near[ok]/4,0,1); used[y,z]=True
        P=torch.tensor(place[used],device=device); N=torch.tensor(normal[used],device=device); free=torch.zeros(len(P),device=device)
        for r in torch.tensor(rays,dtype=torch.float32,device=device):
            side=(N@r).sign(); way=side[:,None]*r; hit=[]                      # the half of the ball above the surface
            for s in range(0,len(P),8000):
                while playing(): time.sleep(5)          # the game needs the graphics card more
                o,g=P[s:s+8000]+N[s:s+8000]*.03,way[s:s+8000]; h=torch.linalg.cross(g[:,None],ac[None]); det=(ab[None]*h).sum(2)
                f=1/torch.where(det.abs()<1e-7,torch.full_like(det,1e-7),det); e=o[:,None]-a[None]; u=f*(e*h).sum(2); q=torch.linalg.cross(e,ab[None].expand_as(e))
                v=f*(g[:,None]*q).sum(2); far=f*(ac[None]*q).sum(2)
                hit.append(((u>=0)&(v>=0)&(u+v<=1)&(far>.01)&(far<2.5)&(det.abs()>1e-7)).any(1).cpu())
            free+=(~torch.cat(hit)).float().to(device)
        light=np.ones((size,size),np.float32); light[used]=(free/len(rays)).cpu().numpy()
        light=np.asarray(Image.fromarray((light*255).astype("uint8")).filter(ImageFilter.GaussianBlur(2)),np.float32)/255
        grain=np.asarray(Image.fromarray(rng.integers(0,255,(size,size)).astype("uint8")).filter(ImageFilter.GaussianBlur(1)),np.float32)
        patch=np.asarray(Image.fromarray(rng.integers(0,255,(size//32,size//32)).astype("uint8")).resize((size,size),Image.BICUBIC),np.float32)/255
        grain=(grain-grain.mean())/(grain.std()*3); wear=(1-edge)*(.25+.75*patch)*used
        value=(.4+.6*light)*(1+.05*grain+.1*(patch-.5))+wear*.9
        out.append((Image.fromarray((np.array(colour)[None,None]*value[...,None]).clip(0,255).astype("uint8")),
                    Image.fromarray(((.4+.2*patch+.5*wear+.06*grain)*light*255).clip(0,255).astype("uint8"))))
    return out

def icon(parts,pictures,axes,size=256):
    """A side view with the yellow glow of the other icons. parts: as from shape(), pictures: one a part, axes as in held()."""
    parts=[(p@np.array(axes,float),uv,t,np.asarray(im.convert("RGB"),np.float32)) for (p,uv,t),im in zip(parts,pictures)]
    c,s=np.cos(.5),np.sin(.5); flat=[(np.column_stack([p[:,0]*c-p[:,2]*s,-(p[:,0]*s+p[:,2]*c),p[:,1]]),uv,t,im) for p,uv,t,im in parts]
    n=size*2; every=np.concatenate([p for p,*_ in flat]); low,high=every.min(0),every.max(0); k=n*.78/(high-low)[:2].max()
    out=np.zeros((n,n,3),np.float32); deep=np.full((n,n),-1e9)
    for p,uv,t,im in flat:
        q=(p[:,:2]-(low+high)[:2]/2)*k+n/2
        for x in t:
            m=np.array([q[x[1]]-q[x[0]],q[x[2]]-q[x[0]]]).T
            if abs(np.linalg.det(m))<1e-6: continue
            u0,v0=np.floor(q[x].min(0)).astype(int); u1,v1=np.ceil(q[x].max(0)).astype(int)+1; uu,vv=np.meshgrid(np.arange(u0,u1),np.arange(v0,v1))
            w=np.linalg.solve(m,np.array([uu.ravel()+.5-q[x[0],0],vv.ravel()+.5-q[x[0],1]])); w=np.vstack([1-w.sum(0),w]); z=w.T@p[x][:,2]
            y,u=vv.ravel(),uu.ravel(); ok=(w.min(0)>=-.01)&(z>deep[y.clip(0,n-1),u.clip(0,n-1)]); y,u=y[ok],u[ok]
            c=w[:,ok].T@uv[x]%1; f=np.cross(p[x[1]]-p[x[0]],p[x[2]]-p[x[0]]); lit=.75+.5*abs(f[1])/(np.linalg.norm(f)+1e-6)
            out[y,u]=im[(c[:,1]*im.shape[0]).astype(int)%im.shape[0],(c[:,0]*im.shape[1]).astype(int)%im.shape[1]]*lit; deep[y,u]=z[ok]
    body=Image.fromarray(((deep>-1e9)*255).astype("uint8")); glow=np.asarray(body.filter(ImageFilter.GaussianBlur(n/36)),np.float32)
    mask=np.asarray(body,np.float32)[...,None]/255; alpha=np.maximum(np.minimum(glow*1.6,255),mask[...,0]*255)
    rgb=out.clip(0,255)*mask+np.array([255,190,20])*(1-mask)
    return Image.fromarray(np.dstack([rgb,alpha]).astype("uint8")).resize((size,size),Image.LANCZOS)
