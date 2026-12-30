"""Makes zZz_ultra_weapons.pk3: the weapon models of the original game with sharper textures and PBR maps.

weapons.py -> build/ultra/zZz_ultra_weapons.pk3   (run textures.py first)

The Ultimate Weapons mod replaces seven weapons with its own, much darker models. This pack loads after it and brings the
original ones back, in the hands, on the ground and on the enemies. Effects and sounds of the mod stay.
- The pictures are enlarged by an AI model (4x-PBRify_UpscalerV4, CC0).
- The originals have a picture of the shine for most weapons, drawn by hand. It becomes the roughness and the metal.
- The old shaders add that shine as a second layer, and the engine skips the PBR lighting for such shaders.
  The ones here have only the picture itself and the parts that glow.
- The extra weapons (g_extraWeapons) get the same treatment. The Imperial pistol and the DH-17 only have a model for the
  ground, so guns.py turns it into the hand. The pictures of the DC-15S were never in JAEnhanced, guns.py paints new ones.
- The pistol of Kyle, the pistol of Academy and the E-11 are replaced by detailed models from the internet (NEW below), read by
  gltf.py. They stay out of the repo: put them in build/guns_net/<name>, without them the original guns are used.
    bryar  "Bryar Pistol from the Jedi Knight series" by Al (lightningocelot), CC BY-NC-SA
    dl44   "Han Solo's DL-44 Heavy Blaster" by Quinn Kuslich, CC BY
    e11    "Star Wars Blaster E-11" by ToLoss Graphiste (lossgraph), CC BY-SA
- The icons of the mod show its own models, so the original ones come back too.
Lightsabers stay as they are. The enlarged pictures are kept in build/weapons_hd. The result holds game files, do not share it.
"""
import glob,io,os,re,struct,zipfile
import numpy as np
from PIL import Image
import gltf,guns,looks,pbr
from pbr import EXT,GAME_DIR,ROOT,base
from upscale import enlarge
CACHE=ROOT+"/build/weapons_hd"
OUTCAST=ROOT+"/build/ultra_outcast/zzz_outcast.pk3"     # the mod also hides the Imperial pistol of Outcast
OURS=lambda n: "/weapons2/" in n and "saber" not in n and "scepter" not in n and "sith_sword" not in n     # the scepter has handmade maps
ROUGH,SHINE,METAL=.58,.36,.3                            # roughness without shine, how much the shine takes away, metal where it is full

BRIGHT=.36                                              # darker guns are brightened towards this

def files(paths):
    out={}
    for path in paths:
        z=zipfile.ZipFile(path)
        for n in z.namelist():
            if not n.endswith("/"): out[n.lower()]=(z,n)
    return out
original=files(sorted(glob.glob(GAME_DIR+"/base/assets[0-3].pk3")))
MODS=[GAME_DIR+"/jaenhanced/zZz_aUltimateWeapons.pk3",GAME_DIR+"/jaenhanced/zZz_ja_enhanced.pk3",OUTCAST]
EXTRA=("dh-17","sad_e5","clone_repeater","cloneblst","imp_pistol")                      # folders of the weapons that Academy does not have
extra={n:f for n,f in files(p for p in MODS if os.path.exists(p)).items() if n.startswith("models/weapons2/") and n.split("/")[2] in EXTRA}
if not os.path.exists(OUTCAST): extra={n:f for n,f in extra.items() if "/imp_pistol/" not in n}     # the one of the mod is a DH-17
original.update(extra)
def read(n): z,real=original[n]; return z.read(real)
def picture(b):
    n=next((b+e for e in EXT if b+e in original),None)
    return n and Image.open(io.BytesIO(read(n)))

def pictures_of(n):
    """the names of the surfaces of a model"""
    d=read(n)
    if n.endswith(".glm"): return {m.decode().lower() for m in re.findall(rb"models/[\w/\-]+",d)}
    out=set(); count,=struct.unpack_from("<i",d,84); at,=struct.unpack_from("<i",d,100)
    for _ in range(count):
        k,=struct.unpack_from("<i",d,at+76); first,=struct.unpack_from("<i",d,at+92)
        out|={base(d[at+first+68*i:at+first+68*i+64].split(b"\0")[0].decode("latin1").lower()) for i in range(k)}
        at+=struct.unpack_from("<i",d,at+104)[0]
    return out
def scripts():
    """{name: [stages], its shine picture} from the original shader files; items.shader has the detpack lamps that blink"""
    out={}
    for f in sorted(n for n in original if re.fullmatch(r"shaders/[^/]+\.shader",n)):
        text=re.sub(r"//[^\n]*","",re.sub(r"/\*.*?\*/","",read(f).decode("latin1"),flags=re.S))
        for name,body in re.findall(r"([^\s{}]+)\s*\{((?:[^{}]*\{[^{}]*\})*[^{}]*)\}",text):
            if not OURS(name.lower()) or name.lower() in out: continue
            stages=re.findall(r"\{[^{}]*\}",body); shine=next((s for s in stages if "lightingspecular" in s.lower()),None)
            out[name.lower()]=re.sub(r"\s*\{[^{}]*\}","",body).strip(),[s for s in stages if s is not shine],shine and base(re.search(r"map\s+(\S+)",shine)[1].lower())
    return out

def stage(b): return "{\n\t\tmap "+b+"\n\t\trgbGen lightingDiffuse\n\t}"
W="models/weapons2/"
EXTRA_SCRIPTS={W+"sad_e5/e5":("cull disable",[stage(W+"sad_e5/e5_base")],W+"sad_e5/e5_spec"),
    **{W+"clone_repeater/"+k:("q3map_nolightmap",[stage(W+"clone_repeater/"+k)],W+"clone_repeater/"+k+"_spec") for k in ("case","barrel","shaft")}}
Z_UP,Y_UP=((1,0,0),(0,1,0),(0,0,1)),((1,0,0),(0,0,1),(0,-1,0))                          # which way up a model lies in its file
HELD={"imp_pistol/pistol":(Z_UP,(20.5,-4,-5),.48),"dh-17/dh-17":(Y_UP,(21,-4,-5),1.2)}     # where the tip of the barrel goes, size
CARBINE=W+"cloneblst/blaster.md3"
CARBINE_PICTURES={W+"blaster_r/cloneblaster_w":(62,64,70),W+"blaster_r/cloneblaster2_w":(44,45,49),W+"blaster_r/cloneblaster3_w":(92,94,100)}

# Newer models from the internet: each in build/guns_net/<name>, a glTF file as Sketchfab gives it.
# A folder that is not there leaves the original gun. Fields: folder, the gun it replaces, _w.glm of it, parts to leave out,
# where x, y and z of the file point (x forward, y left, z up), tip of the barrel and grip in the file,
# size in the hand, tip of the barrel in the view, size on the ground and with the enemies, how much brighter
NET=ROOT+"/build/guns_net/"
NEW=(("bryar",W+"briar_pistol/briar_pistol",("blasterbolt",),((0,1,0),(0,0,1),(1,0,0)),(0,.0407,.258),(0,-.01,-.19),30,(21.5,-3.9,-5),38,1),
     ("dl44",W+"blaster_pistol/blaster_pistol",(),((0,-1,0),(0,0,1),(-1,0,0)),(-.009,.0245,-.0998),(-.009,-.026,.0725),66,(21,-4,-4.4),78,1),
     ("e11",W+"blaster_r/blaster",(),((-1,0,0),(0,0,1),(0,1,0)),(-2.13,.216,0),(.78,-.39,0),4.6,(24.6,-4.3,-5.4),4.6,1.3))
AWAY=((0,-1,0),(1,0,0),(0,0,1))                         # the same directions on the ground
WORLD_X=.5                                              # the grip is a little to the left of the hand there

def sharper(b,im):
    path=f"{CACHE}/{b}.png"
    if not os.path.exists(path):
        os.makedirs(os.path.dirname(path),exist_ok=True); enlarge(im).save(path+".new","PNG"); os.replace(path+".new",path)
    big=Image.open(path); k=(2048 if max(im.size)>=1024 else 1024)/max(big.size)       # the big ones are for the view from the eyes
    return big.resize((round(big.width*k),round(big.height*k)),Image.LANCZOS) if k<1 else big
def carbine():
    """[(name, picture, shine)], kept because the shadows take a few minutes"""
    paths=[f"{CACHE}/{b}{end}.png" for b in CARBINE_PICTURES for end in ("","_spec")]
    if not all(map(os.path.exists,paths)):
        made=[im for pair in guns.painted(read(CARBINE),CARBINE_PICTURES.values()) for im in pair]; os.makedirs(os.path.dirname(paths[0]),exist_ok=True)
        for p,im in zip(paths,made): im.save(p)
    ims=[Image.open(p) for p in paths]; return list(zip(CARBINE_PICTURES,ims[::2],ims[1::2]))
def brighter(im):
    """Some guns are almost black, in 2003 the added shine made up for that. The black space between the parts does not count."""
    a=np.asarray(im.convert("RGB"),np.float32)/255; l=a.max(2); part=l[l>.04]
    gain=np.clip((BRIGHT/np.median(part))**.7,1,1.9) if part.size else 1
    return Image.fromarray(((1-(1-a)**gain).clip(0,1)*255+.5).astype("uint8"))     # light places do not burn out
def maps(b,new,shine):
    n,m=pbr.make(b,new); r=m[...,0]; n=looks.polished(n)
    if shine is None: rough=ROUGH-.08+(r-r.mean())*.5; metal=np.full_like(r,METAL*.4)
    else:
        s=np.asarray(shine.convert("L").resize((r.shape[1],r.shape[0]),Image.BICUBIC),np.float32)/255
        s=np.clip(s/max(np.percentile(s,97),.12),0,1); rough=ROUGH-SHINE*s+(r-r.mean())*.35; metal=METAL*s
    return n,np.dstack([np.clip(rough,.16,.95),metal,m[...,2]])

if __name__=="__main__":
    target=ROOT+"/build/ultra/zZz_ultra_weapons.pk3"; known={**scripts(),**EXTRA_SCRIPTS}; text=[]
    models=[n for n in sorted(original) if OURS(n) and n.endswith((".md3",".glm"))]
    names=sorted({b for n in models for b in pictures_of(n) if OURS(b)}|set(known))
    with zipfile.ZipFile(target+".new","w",zipfile.ZIP_STORED) as out:
        done=set(); skins={}
        def add(b,new,shine):
            text.append(b+"\n{\n\tq3map_nolightmap\n\t"+stage(b)+"\n}"); n,rmo=maps(b,new,shine)
            for end,im in ("",new),("_n",Image.open(io.BytesIO(pbr.save(n)))),("_rmo",Image.open(io.BytesIO(pbr.save(rmo)))):
                data=io.BytesIO(); im.save(data,"JPEG",quality=95,subsampling=0); out.writestr(b+end+".jpg",data.getvalue())
        for b in names:
            head,stages,shine=known.get(b,("q3map_nolightmap",["{\n\t\tmap "+b+"\n\t\trgbGen lightingDiffuse\n\t}"],None))
            if b not in known and picture(b) is None: continue             # a name inside a .glm that is not a picture
            text.append(b+"\n{\n\t"+head+"".join("\n\t"+s for s in stages)+"\n}")
            lit=[base(re.search(r"map\s+(\S+)",s)[1].lower()) for s in stages if "lightingdiffuse" in s.lower()]
            for p in lit:
                im=picture(p)
                if im is None or p in done or not OURS(p): continue
                done.add(p); new=im if min(im.size)<32 else sharper(p,im); print(p,im.size,new.size,shine,flush=True)
                new=brighter(new) if new is not im else im; skins[p]=new
                n,rmo=maps(p,new.convert("RGB"),shine and picture(shine)) if new is not im else (None,None)
                alpha=im.mode in ("RGBA","LA","P") and im.convert("RGBA").getchannel("A"); see_through=alpha and alpha.getextrema()[0]<250
                if see_through: new=new.convert("RGBA"); new.putalpha(alpha.resize(new.size,Image.BICUBIC))
                data=io.BytesIO(); new.save(data,"PNG") if see_through else new.convert("RGB").save(data,"JPEG",quality=95,subsampling=0)
                out.writestr(p+(".png" if see_through else ".jpg"),data.getvalue())
                if n is not None: out.writestr(p+"_n.jpg",pbr.save(n)); out.writestr(p+"_rmo.jpg",pbr.save(rmo))
            for s in stages:                            # what glows or moves comes from the original as well
                p=re.search(r"map\s+(\S+)",s); p=p and base(p[1].lower())
                if p and p not in done and OURS(p):
                    n=next((p+e for e in EXT if p+e in original),None); done.add(p)
                    if n: out.writestr(n,read(n))
        hand=read(W+"blaster_pistol/blaster_pistol_hand.md3")
        for n,(axes,muzzle,size) in HELD.items():
            if W+n+".md3" not in original: continue
            d=read(W+n+".md3"); out.writestr(W+n+"_held.md3",guns.held(d,hand,axes,muzzle,size),zipfile.ZIP_DEFLATED)
            out.writestr(W+n+"_held_hand.md3",hand,zipfile.ZIP_DEFLATED)
            names=[guns.picture(d,at) for at,*_ in guns.surfaces(d)]; some=next(skins[b] for b in names if b in skins)
            im=guns.icon(guns.shape(d),[skins.get(b,some) for b in names],axes)
            for end,fade in ("",1),("_na",.45):
                data=io.BytesIO(); Image.fromarray((np.asarray(im)*np.array([fade,fade,fade,1])).astype("uint8")).save(data,"PNG")
                out.writestr("gfx/hud/w_icon_"+n.split("/")[0]+end+".png",data.getvalue())
        if CARBINE in original:
            for b,new,shine in carbine(): add(b,new,shine)
            add(W+"blaster_r/world",Image.new("RGB",(64,64),(58,60,66)),None)                    # the one on the ground
        fresh={}
        for name,gun,leave,axes,muzzle,grip,size,tip,ground,light in NEW:
            if not os.path.exists(NET+name+"/scene.gltf"): print(name,"is not in",NET); continue
            parts,looks_of=gltf.load(NET+name); parts=[p for p in parts if p.skin not in leave]; axes=np.array(axes,float); there=axes@np.array(AWAY,float)
            shader=lambda skin: os.path.dirname(gun)+"/net_"+re.sub(r"\W","_",skin.lower())
            fresh[gun+".md3"]=gltf.md3(gltf.turned(parts,axes,size,np.array(muzzle)@axes*size-tip),np.array(tip,float),shader,guns.tags(read(gun+"_hand.md3"))["tag_weapon"][1])
            start=np.array(grip)@there*ground-(WORLD_X,0,0)
            fresh[gun+"_w.glm"]=gltf.glm(gltf.turned(parts,there,ground,start),read(gun+"_w.glm"),shader,np.array(muzzle)@there*ground-start)
            seen={}
            for skin in sorted({p.skin for p in parts}):
                b=shader(skin); colour,n,rmo=gltf.pictures(looks_of[skin]); colour=colour.point(lambda v: round(255*(1-(1-v/255)**light))); seen[skin]=colour
                text.append(b+"\n{\n\tq3map_nolightmap\n\t"+stage(b)+"\n}")
                for end,im in ("",colour),("_n",n),("_rmo",rmo):
                    data=io.BytesIO(); im.save(data,"JPEG",quality=93,subsampling=0); out.writestr(b+end+".jpg",data.getvalue())
            im=guns.icon([(p.p,p.uv,p.t) for p in parts],[seen[p.skin] for p in parts],axes); real="w_icon_"+dict(bryar="briar",dl44="blaster_pistol",e11="blaster")[name]
            for end,fade in ("",1),("_na",.45):
                data=io.BytesIO(); Image.fromarray((np.asarray(im)*np.array([fade,fade,fade,1])).astype("uint8")).save(data,"PNG"); fresh["gfx/hud/"+real+end+".png"]=data.getvalue()
            print(name,sum(len(p.t) for p in parts),"triangles",flush=True)
        for n in models:
            bare=n.startswith(W+"cloneblst/") and n.endswith(".md3")       # its white hand has no picture
            if n not in fresh: out.writestr(n,guns.without(read(n),"w_hand") if bare else read(n),zipfile.ZIP_DEFLATED)
        for n,d in fresh.items(): out.writestr(n,d,zipfile.ZIP_DEFLATED)
        for n in original:
            if base(n) in map(base,fresh): continue
            if n.startswith("gfx/hud/w_icon_") and "saber" not in n: out.writestr(n,read(n),zipfile.ZIP_DEFLATED)
        out.writestr("shaders/ultra_weapons.shader","\n\n".join(text)+"\n")
    os.replace(target+".new",target); print(len(models),"models,",len(done),"pictures",target,os.path.getsize(target)>>20,"MB")
