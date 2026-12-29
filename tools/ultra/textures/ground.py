"""Robi zZz_ultra_ground.pk3: parallax na ziemi z liscmi (yavin1, yavin1b, yavin2).

ground.py [preview.png] -> build/ultra/zZz_ultra_ground.pk3

W paczce PBR ground_nh.tga ma wysokosc w innej skali niz kolor, a yavin.mtr kaze uzyc plaskiego ground_n.
Tu wysokosc jest policzona z ground_n (pasuje do koloru), a shadery znowu biora ground_nh.
"""
import io,os,sys,zipfile
import numpy as np
from PIL import Image
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../.."))
GAME_DIR=os.environ.get("GAME_DIR",os.path.expanduser("~/Library/Application Support/JAEnhanced-Rend2"))
LOW,HIGH=1.0,99.0                                       # skrajne procenty wysokosci, reszta przycieta
FLOOR=90                                                # najglebsze miejsce, 255 = powierzchnia
DEPTH="0.013"                                           # czesc kafla (257 jednostek), silnik domyslnie bierze 0.05
GROUND="""    {
        map textures/yavin/ground
        normalHeightMap textures/yavin/ground_nh
        parallaxDepth %s
        rmoMap textures/yavin/ground_rmo
        rgbGen %%s
    }
"""%DEPTH
LIGHTMAP="""    {
        map $lightmap
        blendFunc GL_DST_COLOR GL_ZERO
        rgbGen identity
    }
"""
def grass(image,size,blend):
    return """    {
        %s
        surfaceSprites vertical %s
        ssFademax 1500
        ssFadescale 1
        ssVariance 1 2
        ssWind 0.5
        alphaFunc GE192
%s        depthWrite
        rgbGen vertex
    }
"""%(image,size,blend)
BLEND="        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA\n"
TALL="gfx/sprites/y_grass_tall","24 24 42 500"
# to samo co w yavin.mtr, tylko z wysokoscia
SHADERS="".join("textures/yavin/%s\n{\n\tq3map_material\tShortGrass\n%s%s}\n"%x for x in (
    ("ground_Phong_vertex","",GROUND%"vertex"),
    ("ground_grasssprite_Phong_vertex","\tcull\ttwosided\n",GROUND%"vertex"+grass("clampmap "+TALL[0],TALL[1],"")),
    ("ground_Phong","",GROUND%"identity"+LIGHTMAP),
    ("ground_grasssprite_Phong","\tcull\ttwosided\n",GROUND%"identity"+LIGHTMAP+grass("map "+TALL[0],TALL[1],BLEND)),
    ("ground","\tcull\ttwosided\n",GROUND%"identity"+LIGHTMAP),
    ("ground_grasssprite","\tcull\ttwosided\n",GROUND%"identity"+LIGHTMAP+grass("map gfx/sprites/grass2","32 24 42 500",BLEND)),
))
def height(n):
    """Wysokosc z mapy normalnych: calka przez FFT, dalej laczy sie na brzegach."""
    v=np.asarray(n,float)/127.5-1; z=np.maximum(v[...,2],.2); h,w=z.shape
    fx=2*np.pi*np.fft.fftfreq(w)[None]; fy=2*np.pi*np.fft.fftfreq(h)[:,None]; k=fx*fx+fy*fy; k[0,0]=1
    f=(np.fft.fft2(-v[...,0]/z)*-1j*fx+np.fft.fft2(-v[...,1]/z)*-1j*fy)/k
    wave=np.sqrt(k)*w/(2*np.pi)
    f*=1-np.exp(-(wave/6)**2); f[0,0]=0                 # bez wielkich fal, ktorych normalne nie znaja dokladnie
    a=np.fft.ifft2(f).real; lo,hi=np.percentile(a,[LOW,HIGH])
    return np.clip((a-lo)/(hi-lo),0,1)*(255-FLOOR)+FLOOR

z=zipfile.ZipFile(GAME_DIR+"/base/assets8_pbr2.pk3")
normal=Image.open(io.BytesIO(z.read("textures/yavin/ground_n.png"))).convert("RGB")
alpha=Image.fromarray(height(normal).astype("uint8"))
normal.putalpha(alpha)
b=io.BytesIO(); normal.save(b,"TGA")
target=ROOT+"/build/ultra/zZz_ultra_ground.pk3"; os.makedirs(os.path.dirname(target),exist_ok=True)
with zipfile.ZipFile(target+".new","w",zipfile.ZIP_DEFLATED) as out:
    out.writestr("textures/yavin/ground_nh.tga",b.getvalue()); out.writestr("shaders/ultra_ground.shader",SHADERS)
os.replace(target+".new",target); print(target,os.path.getsize(target)//2**20,"MB")
if len(sys.argv)>1:
    c=Image.open(io.BytesIO(z.read("textures/yavin/ground.jpg"))).convert("RGB"); im=Image.new("RGB",(2048,1024))
    im.paste(c.crop((0,0,1024,1024)),(0,0)); im.paste(alpha.crop((0,0,1024,1024)).convert("RGB"),(1024,0)); im.save(sys.argv[1])
