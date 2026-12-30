"""Reads a .gltf model from the internet and writes it as an .md3 for the hand and a .glm for the ground and the enemies."""
import json,os,struct
import numpy as np
from PIL import Image
MOST=900                                                # the engine takes less than 1000 points and 2000 triangles a surface

class Part:
    """points, normals, texture coordinates, triangles, name of the material"""
    def __init__(s,p,n,uv,t,skin): s.p,s.n,s.uv,s.t,s.skin=p,n,uv,t,skin

def load(folder):
    """-> parts in the space of the file (y up), {material: (colour, normals, roughness and metal)} as pictures or numbers"""
    g=json.load(open(folder+"/scene.gltf")); data=[open(os.path.join(folder,os.path.basename(b["uri"])),"rb").read() for b in g["buffers"]]
    def read(i):
        a=g["accessors"][i]; v=g["bufferViews"][a["bufferView"]]; k={"SCALAR":1,"VEC2":2,"VEC3":3,"VEC4":4}[a["type"]]
        t={5121:"u1",5123:"<u2",5125:"<u4",5126:"<f4"}[a["componentType"]]; size=np.dtype(t).itemsize*k; at=v.get("byteOffset",0)+a.get("byteOffset",0)
        raw=np.lib.stride_tricks.as_strided(np.frombuffer(data[v["buffer"]],"u1",offset=at),(a["count"],size),(v.get("byteStride",size),1))
        return np.ascontiguousarray(raw).view(t).reshape(-1,k)
    def matrix(n):
        if "matrix" in n: return np.array(n["matrix"],float).reshape(4,4)               # rows are the axes, points are multiplied from the left
        x,y,z,w=n.get("rotation",(0,0,0,1)); m=np.eye(4)
        m[:3,:3]=np.array([[1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w)],[2*(x*y-z*w),1-2*(x*x+z*z),2*(y*z+x*w)],[2*(x*z+y*w),2*(y*z-x*w),1-2*(x*x+y*y)]])*np.array(n.get("scale",(1,1,1)))[:,None]
        m[3,:3]=n.get("translation",(0,0,0)); return m
    parts=[]
    def walk(i,above):
        n=g["nodes"][i]; m=matrix(n)@above
        for q in g["meshes"][n["mesh"]]["primitives"] if "mesh" in n else ():
            a=q["attributes"]; p=read(a["POSITION"]).astype(float); normal=read(a["NORMAL"]).astype(float)@np.linalg.inv(m[:3,:3]).T
            t=read(q["indices"]).reshape(-1,3).astype(int)
            if np.linalg.det(m[:3,:3])<0: t=t[:,::-1]
            parts.append(Part(p@m[:3,:3]+m[3,:3],normal/np.maximum(np.linalg.norm(normal,axis=1),1e-9)[:,None],read(a["TEXCOORD_0"]).astype(float),t,g["materials"][q["material"]]["name"]))
        for c in n.get("children",()): walk(c,m)
    for i in g["scenes"][g.get("scene",0)]["nodes"]: walk(i,np.eye(4))
    def picture(t): return t and Image.open(os.path.join(folder,"textures",os.path.basename(g["images"][g["textures"][t["index"]]["source"]]["uri"])))
    skins={}
    for m in g["materials"]:
        b=m.get("pbrMetallicRoughness",{}); skins[m["name"]]=dict(colour=picture(b.get("baseColorTexture")),tint=b.get("baseColorFactor",(1,1,1,1)),
            normal=picture(m.get("normalTexture")),rough=picture(b.get("metallicRoughnessTexture")),roughness=b.get("roughnessFactor",1),metal=b.get("metallicFactor",1),
            shade="occlusionTexture" in m,glow=picture(m.get("emissiveTexture")))
    return parts,skins

def turned(parts,axes,size,origin):
    """axes: where x, y and z of the file point (x forward, y left, z up); then larger by size and moved so that origin is at zero"""
    m=np.array(axes,float); return [Part(p.p@m*size-origin,p.n@m,p.uv,p.t,p.skin) for p in parts]

def pieces(parts):
    """cut into surfaces that the engine takes, neighbours stay together"""
    out=[]
    for q in parts:
        todo=q.t[np.lexsort(np.round(q.p[q.t].mean(1),1).T[::-1])]
        while len(todo):
            seen=set(); n=0
            for x in todo:
                seen|=set(x)
                if len(seen)>MOST or n>=2*MOST: break
                n+=1
            use,t=np.unique(todo[:n],return_inverse=True); out.append(Part(q.p[use],q.n[use],q.uv[use],t.reshape(-1,3),q.skin)); todo=todo[n:]
    return out

def name(s): return s.encode().ljust(64,b"\0")
def md3(parts,flash,shader,tag):
    """flash: the tip of the barrel. shader: function, material -> name in the game. tag: tag_weapon of the hand, place and axes"""
    into=np.array(tag[3:]).reshape(3,3); parts=pieces([Part((p.p-tag[:3])@into.T,p.n@into.T,p.uv,p.t,p.skin) for p in parts]); flash=(flash-tag[:3])@into.T; every=np.concatenate([p.p for p in parts]); low,high=every.min(0),every.max(0); assert np.abs(every).max()<500 and len(parts)<=32,len(parts)
    body=b""
    for i,q in enumerate(parts):
        v,t=len(q.p),len(q.t); code=lambda x: np.round(x%(2*np.pi)*255/(2*np.pi)).astype(int)&255
        n=code(np.arctan2(q.n[:,1],q.n[:,0]))<<8|code(np.arccos(q.n[:,2].clip(-1,1)))
        a=108+68; b=a+12*t; c=b+8*v; d=c+8*v
        body+=b"IDP3"+name(f"part{i}")+struct.pack("<10i",0,1,1,v,t,a,108,b,c,d)+name(shader(q.skin))+struct.pack("<i",0)+q.t[:,::-1].astype("<i4").tobytes()
        body+=q.uv.astype("<f4").tobytes()+np.column_stack([np.round(q.p*64),n.astype("<u2").view("<i2")]).astype("<i2").tobytes()
    frame=struct.pack("<10f",*low,*high,0,0,0,np.linalg.norm(np.maximum(-low,high)))+b"frame".ljust(16,b"\0")
    end=name("tag_flash")+struct.pack("<12f",*flash,*into.T.reshape(-1)); at=108+len(frame)+len(end)
    return b"IDP3"+struct.pack("<i",15)+name("gun")+struct.pack("<9i",0,1,1,len(parts),0,108,108+len(frame),at,at+len(body))+frame+end+body

def glm(parts,old,shader,flash):
    """Takes the tags of the old .glm (where the hand holds it), only the tip of the barrel moves. One bone, one level of detail."""
    head=struct.unpack_from("<7i",old,136); count,lod=head[4],head[3]; tags=[]
    for i in range(count):
        o,=struct.unpack_from("<i",old,164+4*i); n=old[164+o:164+o+64].split(b"\0")[0].decode()
        if n[0]!="*": continue
        q=lod+4+struct.unpack_from("<i",old,lod+4+4*i)[0]; v,ov=struct.unpack_from("<2i",old,q+12)
        p=np.array([struct.unpack_from("<3f",old,q+ov+32*k+12) for k in range(v)])
        if n=="*flash": p=p+flash-p[2]
        tags.append((n,Part(p,np.tile([0.,0,1],(3,1)),np.zeros((3,2)),np.array([[0,1,2]]),None)))
    every=[(f"part{i}",q) for i,q in enumerate(pieces(parts))]+tags; n=len(every)
    tree=b""; at=[]
    for i,(s,q) in enumerate(every):
        at.append(4*n+len(tree)); below=range(1,n) if i==0 else ()
        tree+=name(s)+struct.pack("<I",s[0]=="*")+name("[NoMaterial]" if q.skin is None else shader(q.skin))+struct.pack("<3i",0,-1 if i==0 else 0,len(below))+struct.pack(f"<{len(below)}i",*below)
    tree=struct.pack(f"<{n}i",*at)+tree; start=164+len(tree); body=b""; at=[]
    for i,(s,q) in enumerate(every):
        v,t=len(q.p),len(q.t); at.append(4*n+len(body)); here=start+4+4*n+len(body)
        w=np.zeros(v,np.dtype([("n","<f4",3),("p","<f4",3),("w","<u4"),("b","u1",4)])); w["n"],w["p"],w["w"]=q.n,q.p,old_weight; w["b"][:,0]=255
        a=40; b=a+12*t; c=b+40*v
        body+=struct.pack("<10i",0,i,-here,v,b,t,a,1,c,c+4)+(q.t[:,::-1] if s[0]!="*" else q.t).astype("<i4").tobytes()+w.tobytes()+q.uv.astype("<f4").tobytes()+struct.pack("<i",0)
    body=struct.pack("<i",4+4*n+len(body))+struct.pack(f"<{n}i",*at)+body
    return old[:136]+struct.pack("<7i",head[0],head[1],1,start,n,164+4*n,start+len(body))+tree+body
old_weight=0x300000                                     # one bone with the whole weight, as in the old files

def pictures(skin,size=2048,metal=.35):
    """metal: less than in the file, because bare metal is black in the many places where the game has nothing to reflect.
    (colour, normals, roughness/metal/shade) the way the engine wants them. A file without a picture gives plain colours."""
    def fit(im,mode="RGB"): return im.convert(mode).resize((size,size),Image.LANCZOS) if max(im.size)>size else im.convert(mode)
    colour=fit(skin["colour"]) if skin["colour"] else Image.new("RGB",(64,64),tuple(round(255*c**(1/2.2)) for c in skin["tint"][:3]))
    normal=fit(skin["normal"]) if skin["normal"] else Image.new("RGB",(64,64),(128,128,255))
    r,g,b=normal.split(); normal=Image.merge("RGB",(r,g.point(lambda v: 255-v),b))        # green points up in glTF, down in the engine
    if skin["rough"] is None: return colour,normal,Image.new("RGB",(64,64),(round(255*skin["roughness"]),round(255*skin["metal"]*metal),255))
    o,r,m=fit(skin["rough"]).split(); times=lambda im,k: im.point(lambda v: round(v*k))
    return colour,normal,Image.merge("RGB",(times(r,skin["roughness"]),times(m,skin["metal"]*metal),o if skin["shade"] else Image.new("L",o.size,255)))
