"""Makes zzz_outcast_hd.pk3: sharper textures and PBR maps for the Jedi Outcast maps, in the style of the Academy ones.

outcast.py [map names for a quick trial] -> build/ultra_outcast/zzz_outcast_hd.pk3   (run textures.py, pbr.py and outcast/build_pack.py first)

- An Outcast texture with the same pattern as an Academy one gets the handmade materials of the PBR pack,
  also when the color is different. The color stays the one from Outcast.
- The rest is enlarged by an AI model (4x-PBRify_UpscalerV4, CC0) and gets maps from pbr.py.
Textures that already look good in Academy stay untouched.
The enlarged pictures are kept in build/outcast_hd, so a stopped run continues where it ended.
The first run takes a few hours, --minutes=60 does a part of the enlarging and stops. It waits while a game is running. The result holds game files, do not share it.
"""
import collections,glob,io,os,re,subprocess,sys,time,warnings,zipfile
import numpy as np
from PIL import Image,ImageFilter
import pbr
from pbr import EXT,MAPS,ROOT,base,find,index,origin,read
warnings.filterwarnings("ignore")
UPSCALER="https://github.com/Kim2091/Kim2091-Models/releases/download/4x-PBRify_UpscalerV4/4x-PBRify_UpscalerV4.safetensors"
PACK=ROOT+"/build/ultra_outcast/zzz_outcast.pk3"
CACHE=ROOT+"/build/outcast_hd"
MAPS_ONLY=[a for a in sys.argv[1:] if not a.startswith("-")]    # map names: a quick trial with only their textures, saved in CACHE
SIZE=1024                                               # most of the PBR pack has this size
DETAIL=.75                                              # how much of the fine detail of the original goes back into a redrawn picture
METAL,ROUGHEST=.35,255                                  # less_metal: how much of the metal stays, and which roughness does not change
SAME=.9                                                 # how alike two pictures must be to share a material

outcast=zipfile.ZipFile(PACK)
for n in outcast.namelist(): index.setdefault(n.lower(),(outcast,n))
ours=zipfile.ZipFile(ROOT+"/build/ultra/zZz_ultra_pbr.pk3")
done_by_us={n.lower() for n in ours.namelist()}
pbr.read_shaders()

def picture(b): return Image.open(io.BytesIO(read(find(b))))
def cut(im): return im.mode in ("RGBA","LA","PA") and im.convert("RGBA").getchannel("A").getextrema()[0]<250

# --- the same picture under another name, or in another color ---
def look(im):
    """shape, fine shape, contrast, proportions: without the color"""
    g=np.asarray(im.convert("L").resize((64,64),Image.BOX),np.float32); g=g-g.mean()
    fine=g-np.asarray(Image.fromarray(g).resize((8,8),Image.BOX).resize((64,64),Image.BICUBIC))
    return [(a/(np.linalg.norm(a)+1e-6)).ravel() for a in (g,fine)]+[g.std(),im.width/im.height]
def with_materials():
    """Academy textures with handmade maps, by the look of the 2003 original, which the pack often redrew"""
    originals={}
    for path in sorted(glob.glob(pbr.GAME_DIR+"/base/assets[0-3].pk3")):
        z=zipfile.ZipFile(path)
        for n in z.namelist():
            if n.lower().startswith("textures/") and n[-4:].lower() in EXT: originals[base(n.lower())]=(z,n)
    originals={b:v for b,v in sorted(originals.items()) if any("pbr" in origin(find(b+m)) for m in MAPS if find(b+m))}
    looks=[look(Image.open(io.BytesIO(z.read(n)))) for z,n in originals.values()]
    return originals,list(originals),*(np.array([l[k] for l in looks]) for k in (0,1,3))
def twin(im,known):
    shape,fine,contrast,sides=look(im)
    if contrast<1.5: return None                        # a plain surface looks like every other plain surface
    _,names,shapes,fines,all_sides=known
    s=np.minimum(shapes@shape,fines@fine); s[np.abs(all_sides-sides)>.01]=0; i=s.argmax()
    return names[i] if s[i]>SAME else None
def recolored(im,t,known):
    """the redrawn Academy picture in the colors of the Outcast one, or None when they differ in more than the color"""
    if re.match(r"assets[0-3]\.pk3",origin(find(t))): return None
    z,n=known[0][t]; new=picture(t).convert("RGB")
    small=lambda i,k: np.asarray(i.convert("RGB").resize((k,k),Image.BOX),np.float32)+4
    old=Image.open(io.BytesIO(z.read(n)))
    change=small(new,64)-small(old,64); change=np.abs(change-change.mean((0,1))).max(2)
    if (change>70).mean()>.01: return None              # the pack painted something new, like a lit screen
    if np.abs(small(im,1)-small(old,1)).max()<8 and np.abs(small(im,64)-small(old,64)).mean()<6: return new
    ratio=(small(im,16)/small(old,16)).clip(.2,5)
    ratio=np.dstack([np.asarray(Image.fromarray(np.pad(ratio[...,c],1,"wrap")).resize((new.width*18//16,new.height*18//16),Image.BICUBIC)) for c in range(3)])
    y,x=(ratio.shape[0]-new.height)//2,(ratio.shape[1]-new.width)//2
    out=Image.fromarray((np.asarray(new,np.float32)*ratio[y:y+new.height,x:x+new.width]).clip(0,255).astype("uint8"))
    return out if np.abs(small(im,64)-small(out,64)).mean()<9 else None

# --- enlarging ---
def playing(): return subprocess.run(["pgrep","-x","ja_enhanced.arm64"],capture_output=True).returncode==0
def enlarge(im,tile=256,pad=16):
    a=np.asarray(im.convert("RGB"),np.float32)/255; h,w=a.shape[:2]
    p=np.pad(a,((pad,pad),(pad,pad),(0,0)),"wrap"); out=np.zeros((h*4,w*4,3),np.float32)
    for y in range(0,h,tile):
        for x in range(0,w,tile):
            while playing(): time.sleep(5)              # the game needs the graphics card more
            hh,ww=min(tile,h-y),min(tile,w-x); t=p[y:y+hh+2*pad,x:x+ww+2*pad]
            if np.ptp(t)<.02: r=np.broadcast_to(t.mean((0,1)),(t.shape[0]*4,t.shape[1]*4,3))
            else:
                with pbr.torch.no_grad():
                    r=pbr.net("up",UPSCALER)(pbr.torch.from_numpy(t.transpose(2,0,1)[None].copy()).to(pbr.device)).clamp(0,1)
                r=r[0].cpu().numpy().transpose(1,2,0)
            out[y*4:(y+hh)*4,x*4:(x+ww)*4]=r[pad*4:(pad+hh)*4,pad*4:(pad+ww)*4]
    return Image.fromarray((out*255+.5).astype("uint8"))
def sharper(b,im):
    path=f"{CACHE}/{b}.jpg"
    if not os.path.exists(path):
        os.makedirs(os.path.dirname(path),exist_ok=True)
        enlarge(im).save(path+".new","JPEG",quality=96,subsampling=0); os.replace(path+".new",path)
    big=Image.open(path); k=SIZE/max(big.size)
    if k<1: big=big.resize((max(1,round(big.width*k)),max(1,round(big.height*k))),Image.LANCZOS)
    if cut(im):
        big=big.convert("RGBA"); big.putalpha(im.convert("RGBA").getchannel("A").resize(big.size,Image.BICUBIC))
    return big
def with_detail(new,im,b):
    """The pack keeps scratches and dirt in the maps, so its colors look blurred in dark rooms. This brings the fine detail back."""
    big=im if max(im.size)>=SIZE else sharper(b,im)
    big=big.convert("RGB").resize(new.size,Image.LANCZOS); blur=lambda i: np.asarray(i.filter(ImageFilter.GaussianBlur(max(new.size)/170)),np.float32)
    a=np.asarray(new,np.float32); fine=np.asarray(big,np.float32)-blur(big); own=a-blur(new)
    if own.std()>.8*fine.std(): return new
    return Image.fromarray((a-own*DETAIL+fine*DETAIL).clip(0,255).astype("uint8"))
def less_metal(data,ext):
    """The lights of Outcast were set for matt walls: pure polished metal turned black there, or white under a lamp."""
    a=np.asarray(Image.open(io.BytesIO(data)).convert("RGB"),np.float32).copy()
    if a[...,1].mean()<=5: return data                  # no metal in it
    a[...,0]=ROUGHEST-(ROUGHEST-a[...,0])*.62; a[...,1]*=METAL
    return encoded(Image.fromarray(a.clip(0,255).astype("uint8")),ext)
def encoded(im,ext):
    """in the format of the original: the engine tries the extension from the shader first"""
    b=io.BytesIO()
    if ext==".jpg": im.convert("RGB").save(b,"JPEG",quality=95,subsampling=0)
    elif ext==".png": im.save(b,"PNG")
    else: im.save(b,"TGA",compression="tga_rle")
    return b.getvalue()

UNLIT="dirt1_sprite","dirtgrasscorner_sprite","dirtgrassedge_sprite","grasspatchy_sm_sprite","grasspatchy_sprite"
def lit_ground():
    """Outcast draws this ground on Yavin without any light, so it glowed pink. The engine prefers shaders from files named ultra_*."""
    text=read(find_shader("yavin")).decode("latin1"); out=[]
    for name in UNLIT:
        m=re.search(r"(?m)^textures/yavin/"+name+r"\s*\{(?:[^{}]*\{[^{}]*\})*[^{}]*\}",text)
        out.append(re.sub(r"(\{[^{}]*\{[^{}]*?)(\s*\})",r"\1\n        rgbGen vertex\2",m.group(0),count=1))
    return "\n".join(out)+"\n"
def find_shader(name): return next(n for n in (f"shaders/{name}.mtr",f"shaders/{name}.shader") if n in index)

if __name__=="__main__":
    maps=[n for n in outcast.namelist() if re.fullmatch(r"maps/[^/]+\.bsp",n) and (not MAPS_ONLY or n[5:-4] in MAPS_ONLY)]
    on_maps={b for b in pbr.used_by(maps) if find(b)}
    # pictures on the maps, and models that only Outcast has
    models=set() if MAPS_ONLY else {base(n.lower()) for n in outcast.namelist() if n.lower().startswith("models/") and n[-4:].lower() in EXT}
    todo=[]
    for b in sorted(on_maps|models):
        n=find(b)
        if not b.startswith(("textures/","models/")) or b.startswith("textures/skies") or b.endswith(MAPS): continue
        if any(find(b+m) for m in MAPS) or b+"_n.jpg" in done_by_us or not origin(n).startswith(("assets","zzz_outcast")) or "pbr" in origin(n): continue
        todo.append(b)
    lit={b for b,_ in pbr.wanted(on_maps&set(todo),("assets","zzz_outcast"),16,True)}
    known=with_materials(); target=(CACHE if MAPS_ONLY else os.path.dirname(PACK))+"/zzz_outcast_hd.pk3"; os.makedirs(CACHE,exist_ok=True); count=collections.Counter()
    print(len(todo),"textures,",len(lit),"need maps,",len(known[1]),"Academy materials",flush=True)
    if "--list" in sys.argv:
        for b in todo:
            im=picture(b); t=twin(im,known) if b in lit else None
            print(b,im.size,find(b)[-4:],"maps" if b in lit else "-",t,t and ("redrawn" if recolored(im,t,known) else "own color"))
        sys.exit()
    limit=[int(a.split("=")[1])*60 for a in sys.argv if a.startswith("--minutes=")]
    if limit:                                           # only enlarge, for a limited time
        start=time.time(); left=[b for b in todo if not os.path.exists(f"{CACHE}/{b}.jpg")]
        left=[b for b in left if min(picture(b).size)>=16 and max(picture(b).size)<SIZE]
        for i,b in enumerate(left):
            if time.time()-start>limit[0]: print("time is up,",len(left)-i,"left"); break
            if i%50==0: print(len(left)-i,"left",time.strftime("%H:%M"),flush=True)
            sharper(b,picture(b))
        else: print("all enlarged, run again without --minutes to make the pack")
        sys.exit()
    with zipfile.ZipFile(target+".new","w",zipfile.ZIP_STORED) as out:
        out.writestr("shaders/ultra_outcast.shader",lit_ground())
        for i,b in enumerate(todo):
            if i%25==0: print(i,b,time.strftime("%H:%M"),flush=True)
            im=picture(b); ext=find(b)[-4:]; t=twin(im,known) if b in lit else None
            new=recolored(im,t,known) if t else None; redrawn=new is not None
            if redrawn: new=with_detail(new,im,b)
            else: new=im if min(im.size)<16 or max(im.size)>=SIZE else sharper(b,im)
            if new is not im: out.writestr(b+ext,encoded(new,ext)); count["redrawn" if redrawn else "enlarged"]+=1
            if t:
                for n in filter(None,(find(t+m) for m in MAPS)): out.writestr(b+n[len(t):],less_metal(read(n),n[-4:]) if "_rmo." in n else read(n))
                count["handmade maps"]+=1
            elif b in lit:
                n,m=pbr.make(b,new.convert("RGB")); out.writestr(b+"_n.jpg",pbr.save(n)); out.writestr(b+"_rmo.jpg",pbr.save(m)); count["maps"]+=1
    os.replace(target+".new",target); print(dict(count),target,os.path.getsize(target)>>20,"MB")
