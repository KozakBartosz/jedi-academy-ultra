"""Makes zZz_ultra_textures.pk3: HD textures where the PBR pack has none.

textures.py <HD pack: a .pk3, or a .zip with a pk3 inside>

Pack: The Jedi Academy Texture Overhaul 0.3,
https://www.moddb.com/mods/the-jedi-academy-texture-overhaul
Textures with PBR and textures from other mods stay untouched. Needs Pillow and numpy.
"""
import collections,glob,io,os,re,shutil,sys,tempfile,zipfile
import numpy as np
from PIL import Image
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../.."))
GAME_DIR=os.environ.get("GAME_DIR",os.path.expanduser("~/Library/Application Support/JAEnhanced-Rend2"))
EXT=(".jpg",".png",".tga")                              # the order in which the engine looks for them
MAPS=("_n","_nh","_rmo","_orm","_specgloss")            # PBR materials
# the author turned these into something else (granite instead of rock, grass instead of mud), they do not fit the rest of the level
SKIP=set("""textures/yavin/temple_stonea textures/yavin/mudside_b textures/yavin/treebarkstump
textures/yavin/temple_vines2 textures/yavin/rock3 textures/yavin/darkrock textures/yavin/fungal
textures/yavin/temple_basicwall4 textures/yavin/temple_basicwall5 textures/yavin/temple_interiorsmall2
textures/yavin/templewall_1 textures/yavin/tileblock textures/imp_mine/lava2
textures/desert/sandfloor2old_tread2""".split())

def split(name):
    base,ext=os.path.splitext(name.lower())
    return base,ext if ext in EXT else ""

if len(sys.argv)!=2: sys.exit(__doc__)
owners=collections.defaultdict(dict)                    # name without extension -> {extension: (pk3, name)}
for d in ("base","jaenhanced"):                         # later files win, like in the engine
    for path in sorted(glob.glob(f"{GAME_DIR}/{d}/*.pk3"),key=str.lower):
        if os.path.basename(path).startswith(("zZz_ultra_textures.","zzz_outcast")): continue
        z=zipfile.ZipFile(path)
        for n in z.namelist():
            base,ext=split(n)
            if ext: owners[base][ext]=(z,n)
def source(o): return os.path.basename(o[0].filename)
def load(o): return Image.open(io.BytesIO(o[0].read(o[1])))
def save(im,ext):
    b=io.BytesIO()
    if ext==".jpg": im.convert("RGB").save(b,"JPEG",quality=95,subsampling=0)
    else: im.save(b,"PNG" if ext==".png" else "TGA")
    return b.getvalue()

def clean_matte(new,old):
    """The white background of cut-out textures leaves bright outlines, so the hidden pixels get the color of the original."""
    new,old=new.convert("RGBA"),old.convert("RGBA").resize(new.size,Image.LANCZOS)
    a,b=np.array(new),np.asarray(old)
    hidden=a[...,3]<64
    a[...,:3][hidden]=b[...,:3][hidden]
    return Image.fromarray(a)

os.makedirs(ROOT+"/build/ultra",exist_ok=True)
target=ROOT+"/build/ultra/zZz_ultra_textures.pk3"
count=collections.Counter()
with tempfile.TemporaryDirectory() as tmp:
    pack=zipfile.ZipFile(sys.argv[1])
    inner=[n for n in pack.namelist() if n.lower().endswith(".pk3")]
    if inner:
        with pack.open(inner[0]) as src,open(tmp+"/hd.pk3","wb") as dst: shutil.copyfileobj(src,dst)
        pack=zipfile.ZipFile(tmp+"/hd.pk3")
    # the images are compressed already, so do not compress them again
    with zipfile.ZipFile(target+".new","w",zipfile.ZIP_STORED) as out:
        done=set()
        for name in pack.namelist():
            base,ext=split(name)
            if not ext or base in done or base not in owners: continue
            old=owners[base]
            if base in SKIP: count["skipped, different look"]+=1; continue
            if any("pbr" in source(o) for o in old.values()) or any(base+m in owners for m in MAPS): count["has PBR"]+=1; continue
            if any(not source(o).startswith("assets") for o in old.values()): count["from another mod"]+=1; continue
            raw=pack.read(name); new=Image.open(io.BytesIO(raw))
            first=load(next(old[e] for e in EXT if e in old))
            if new.width*new.height<=first.width*first.height: count["not bigger"]+=1; continue
            cut=first.mode=="RGBA" and first.getchannel("A").getextrema()[0]<255
            if cut and new.mode!="RGBA": count["no transparency"]+=1; continue
            if cut: new=clean_matte(new,first)
            for e in old:                               # the same extension, otherwise the engine picks the old file
                out.writestr(base+e,raw if e==ext and not cut else save(new,e))
            done.add(base); count["added"]+=1
        # .png in the PBR pack but .jpg in the game: the engine looks for .jpg first and missed the new texture
        for base,old in owners.items():
            if base.endswith(MAPS) or set(old)&{".jpg",".png"}!={".jpg",".png"}: continue
            if "pbr" in source(old[".png"]) and "pbr" not in source(old[".jpg"]):
                out.writestr(base+".jpg",save(load(old[".png"]),".jpg"))
                count["uncovered PBR"]+=1; print("PBR:",base)
os.replace(target+".new",target)
print(dict(count)); print(target,os.path.getsize(target)//2**20,"MB")
