"""Makes zZz_ultra_pbr.pk3: normal and material maps (_n, _rmo) for textures without PBR.

pbr.py -> build/ultra/zZz_ultra_pbr.pk3   (run textures.py first)

The maps are computed locally by the PBRify models (CC0, https://github.com/Kim2091/PBRify_Remix),
downloaded once into build/models. Needs: pip install torch torchvision spandrel packaging pillow numpy
Skips everything that glows, is transparent or gets no light.
_rmo: R roughness, G metal (always 0, the models do not compute it), B ambient occlusion.
"""
import glob,io,os,re,struct,urllib.request,zipfile
import numpy as np
import torch,spandrel
from PIL import Image,ImageFilter
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../.."))
GAME_DIR=os.environ.get("GAME_DIR",os.path.expanduser("~/Library/Application Support/JAEnhanced-Rend2"))
EXT=(".jpg",".png",".tga")
MAPS=("_n","_nh","_rmo","_orm","_specgloss")
MODELS={"n":"1x-PBRify_NormalV3","r":"1x-PBRify_RoughnessV2","h":"1x-PBRify_Height"}
URL="https://github.com/Kim2091/PBRify_Remix/raw/refs/heads/main/Models/%s.pth"
UNLIT=re.compile(r"glow|_spec|light|lava|water|sky|star|fire|flame|glass|screen|monitor|decal|sign|tree|leaf|grass|vine|bush|fern|gradient|env_|neon|traff?ic|onoffg$|^jetside_frame|^energything|^crane_pipe$")
OTHER=("gfx/","textures/skies","textures/mp/","textures/system","models/players","models/weapons")
ROUGH=re.compile(r"rock|sand|stone|stucco|dirt|mud|terrain|ground|snow|ice|bark|wood|brick|concrete|cave|clif|canvas|cloth|carpet")
SOFT=re.compile(r"switch|fusebox|console|control|_con\d|deathcon")      # buttons and consoles: weaker relief
MAX=1024                                                # bigger maps add nothing visible and take up memory

# --- game files, in the order the engine loads them ---
index={}
hd=zipfile.ZipFile(ROOT+"/build/ultra/zZz_ultra_textures.pk3")
for d in ("base","jaenhanced"):
    for path in sorted(glob.glob(f"{GAME_DIR}/{d}/*.pk3"),key=str.lower):
        if os.path.basename(path).startswith(("zZz_ultra_pbr.","zZz_ultra_textures.","zzz_outcast")): continue
        z=zipfile.ZipFile(path)
        for n in z.namelist(): index[n.lower()]=(z,n)
for n in hd.namelist(): index[n.lower()]=(hd,n)
def read(n): z,real=index[n]; return z.read(real)
def base(n): return n[:-4] if n[-4:] in EXT else n
def find(b): return next((b+e for e in EXT if b+e in index),None)
def origin(n): return os.path.basename(index[n][0].filename)

# --- shaders: which images are plain, lit color ---
lit,other,shaders=set(),set(),{}
def read_shaders():
    for name in [n for n in index if re.fullmatch(r"shaders/[^/]+\.shader",n)]:
        mtr=name[:-7]+".mtr"
        text=read(mtr if mtr in index else name).decode("latin1")
        text=re.sub(r"//[^\n]*","",re.sub(r"/\*.*?\*/","",text,flags=re.S)).lower()
        for title,body in re.findall(r"([^\s{}]+)\s*\{((?:[^{}]*\{[^{}]*\})*[^{}]*)\}",text):
            shaders[title]=[base(m) for m in re.findall(r"\b(?:clamp)?map\s+([^\s$*]\S*)",body)]
            lightmap="$lightmap" in body
            for stage in re.findall(r"\{([^{}]*)\}",body):
                m=re.search(r"\b(?:clamp)?map\s+([^\s$*]\S*)",stage)
                if not m: continue
                blend=re.search(r"blendfunc\s+(\S+)[ \t]*(\S*)",stage)
                blend=blend and " ".join(blend.groups()).strip()
                plain=blend in (None,"gl_one gl_zero") or lightmap and blend in ("gl_dst_color gl_zero","gl_zero gl_src_color","filter")
                light=lightmap or re.search(r"rgbgen\s+(exactvertex|vertex|lightingdiffuse)",stage)
                good=plain and light and not re.search(r"\b(glow|tcgen|alphafunc)\b",stage)
                (lit if good else other).add(base(m.group(1)))

def used_by(maps):
    used=set()
    for m in maps:
        d=read(m); at,size=struct.unpack_from("<ii",d,16)
        for i in range(at,at+size,72):
            s=d[i:i+64].split(b"\0")[0].decode("latin1").lower()
            used.update(shaders.get(s,[base(s)]))
    return used

def wanted(used,packs=("assets","zZz_ultra_textures"),smallest=64,unused_alpha=False):
    """unused_alpha: accept transparency that no shader looks at"""
    for b in sorted(used):
        n=find(b)
        if not n or any(find(b+m) for m in MAPS) or not origin(n).startswith(packs) or "pbr" in origin(n): continue
        if b.startswith(OTHER) or UNLIT.search(b.split("/")[-1]): continue
        if b not in lit and (b in shaders or b in other): continue
        im=Image.open(io.BytesIO(read(n)))
        if min(im.size)<smallest: continue
        if im.mode=="RGBA" and im.getchannel("A").getextrema()[0]<250 and not (unused_alpha and b in lit and b not in other): continue
        yield b,im.convert("RGB")

# --- models ---
device="mps" if torch.backends.mps.is_available() else "cuda" if torch.cuda.is_available() else "cpu"
os.makedirs(ROOT+"/build/models",exist_ok=True)
nets={}
def net(k,url=None):
    if k not in nets:
        url=url or URL%MODELS[k]; path=f"{ROOT}/build/models/{os.path.basename(url)}"
        if not os.path.exists(path): urllib.request.urlretrieve(url,path+".new"); os.replace(path+".new",path)
        nets[k]=spandrel.ModelLoader().load_from_file(path).to(device).eval()
    return nets[k]
def run(k,im,tile=512,pad=32):
    a=np.asarray(im,np.float32)/255; h,w=a.shape[:2]
    p=np.pad(a,((pad,pad),(pad,pad),(0,0)),"wrap"); out=np.zeros_like(a)     # wrap: the texture still tiles
    for y in range(0,h,tile):
        for x in range(0,w,tile):
            hh,ww=min(tile,h-y),min(tile,w-x); t=p[y:y+hh+2*pad,x:x+ww+2*pad]
            with torch.no_grad(): r=net(k)(torch.from_numpy(t.transpose(2,0,1)[None].copy()).to(device)).clamp(0,1)
            out[y:y+hh,x:x+ww]=r[0].cpu().numpy().transpose(1,2,0)[pad:pad+hh,pad:pad+ww]
    return out
def resize(a,size): return np.asarray(Image.fromarray(a.astype(np.float32)).resize(size,Image.BICUBIC))
def scaled(im,f): return im.resize((max(32,im.width//f),max(32,im.height//f)),Image.BOX)
def save(a):
    b=io.BytesIO(); Image.fromarray((np.clip(a,0,1)*255+.5).astype("uint8")).save(b,"JPEG",quality=94,subsampling=0); return b.getvalue()

def make(b,im):
    k=max(im.size)/MAX
    if k>1: im=im.resize((round(im.width/k),round(im.height/k)),Image.LANCZOS)
    # fine grain + big shapes; the weights were tuned on the handmade maps of the PBR pack
    xy=np.zeros((im.height,im.width,2),np.float32)
    for f,weight in ((1,.6),(2,.6),(4,.25)):
        if min(im.size)//f<32: continue
        n=run("n",im if f==1 else scaled(im,f))
        for c in (0,1): xy[...,c]+=weight*(resize(n[...,c]*2-1,im.size)-(n[...,c]*2-1).mean())
    if SOFT.search(b.split("/")[-1]): xy*=.6
    z=np.ones(xy.shape[:2],np.float32); normal=np.dstack([xy,z]); normal/=np.linalg.norm(normal,axis=2,keepdims=True)
    small=scaled(im,2 if min(im.size)>=256 else 1).filter(ImageFilter.GaussianBlur(1.2))     # no JPEG blocks
    r,h=run("r",small)[...,0],run("h",small)[...,0]
    r=np.clip((.86 if ROUGH.search(b) else .6)+(r-r.mean())*.7,.25,1)
    ao=np.clip(1+(h-np.percentile(h,60))*1.2,.45,1)
    return normal*.5+.5,np.dstack([r,np.zeros_like(r),ao])

if __name__=="__main__":
    target=ROOT+"/build/ultra/zZz_ultra_pbr.pk3"; read_shaders()
    used={base(n.lower()) for n in hd.namelist()}|used_by([n for n in index if re.fullmatch(r"maps/[^/]+\.bsp",n)])
    todo=list(wanted(used)); print(len(todo),"textures",flush=True)
    with zipfile.ZipFile(target+".new","w",zipfile.ZIP_STORED) as out:
        for i,(b,im) in enumerate(todo):
            n,m=make(b,im); out.writestr(b+"_n.jpg",save(n)); out.writestr(b+"_rmo.jpg",save(m))
            if i%50==0: print(i,b,flush=True)
    os.replace(target+".new",target); print(target,os.path.getsize(target)//2**20,"MB")
