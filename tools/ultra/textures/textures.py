"""Robi zZz_ultra_textures.pk3: tekstury HD tam, gdzie paczka PBR nic nie ma.

textures.py <paczka HD: .pk3 albo .zip z pk3 w srodku>

Paczka: The Jedi Academy Texture Overhaul 0.3,
https://www.moddb.com/mods/the-jedi-academy-texture-overhaul
Tekstury z PBR i z innych modow zostaja nietkniete. Wymaga Pillow i numpy.
"""
import collections,glob,io,os,re,shutil,sys,tempfile,zipfile
import numpy as np
from PIL import Image
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../.."))
GAME_DIR=os.environ.get("GAME_DIR",os.path.expanduser("~/Library/Application Support/JAEnhanced-Rend2"))
EXT=(".jpg",".png",".tga")                              # kolejnosc szukania w silniku
MAPS=("_n","_nh","_rmo","_orm","_specgloss")            # materialy PBR
# autor zrobil z nich cos innego (granit zamiast skaly, trawa zamiast blota), nie pasuja do reszty poziomu
SKIP=set("""textures/yavin/temple_stonea textures/yavin/mudside_b textures/yavin/treebarkstump
textures/yavin/temple_vines2 textures/yavin/rock3 textures/yavin/darkrock textures/yavin/fungal
textures/yavin/temple_basicwall4 textures/yavin/temple_basicwall5 textures/yavin/temple_interiorsmall2
textures/yavin/templewall_1 textures/yavin/tileblock textures/imp_mine/lava2
textures/desert/sandfloor2old_tread2""".split())

def split(name):
    base,ext=os.path.splitext(name.lower())
    return base,ext if ext in EXT else ""

if len(sys.argv)!=2: sys.exit(__doc__)
owners=collections.defaultdict(dict)                    # nazwa bez rozszerzenia -> {rozszerzenie: (pk3, nazwa)}
for d in ("base","jaenhanced"):                         # pozniejsze pliki wygrywaja, jak w silniku
    for path in sorted(glob.glob(f"{GAME_DIR}/{d}/*.pk3"),key=str.lower):
        if os.path.basename(path)=="zZz_ultra_textures.pk3": continue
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
    """Biale tlo wycietych tekstur robi jasne obwodki, wiec bierze pod nim kolor oryginalu."""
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
    # obrazy sa juz skompresowane, wiec bez drugiej kompresji
    with zipfile.ZipFile(target+".new","w",zipfile.ZIP_STORED) as out:
        done=set()
        for name in pack.namelist():
            base,ext=split(name)
            if not ext or base in done or base not in owners: continue
            old=owners[base]
            if base in SKIP: count["pominiete, inny wyglad"]+=1; continue
            if any("pbr" in source(o) for o in old.values()) or any(base+m in owners for m in MAPS): count["ma PBR"]+=1; continue
            if any(not source(o).startswith("assets") for o in old.values()): count["z innego moda"]+=1; continue
            raw=pack.read(name); new=Image.open(io.BytesIO(raw))
            first=load(next(old[e] for e in EXT if e in old))
            if new.width*new.height<=first.width*first.height: count["nie wieksze"]+=1; continue
            cut=first.mode=="RGBA" and first.getchannel("A").getextrema()[0]<255
            if cut and new.mode!="RGBA": count["bez przezroczystosci"]+=1; continue
            if cut: new=clean_matte(new,first)
            for e in old:                               # to samo rozszerzenie, inaczej silnik wezmie stary plik
                out.writestr(base+e,raw if e==ext and not cut else save(new,e))
            done.add(base); count["wgrane"]+=1
        # w PBR .png, a w grze .jpg: silnik szuka najpierw .jpg i omijal nowa teksture
        for base,old in owners.items():
            if base.endswith(MAPS) or set(old)&{".jpg",".png"}!={".jpg",".png"}: continue
            if "pbr" in source(old[".png"]) and "pbr" not in source(old[".jpg"]):
                out.writestr(base+".jpg",save(load(old[".png"]),".jpg"))
                count["odsloniete PBR"]+=1; print("PBR:",base)
os.replace(target+".new",target)
print(dict(count)); print(target,os.path.getsize(target)//2**20,"MB")
