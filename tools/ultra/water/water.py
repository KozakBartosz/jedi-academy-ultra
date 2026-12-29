"""Makes zZz_ultra_water.pk3: water without the blue, from the textures in the game folder. Needs ffmpeg.

water.py -> build/ultra/zZz_ultra_water.pk3
"""
import glob,os,subprocess,tempfile,zipfile
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../.."))
GAME_DIR=os.environ.get("GAME_DIR",os.path.expanduser("~/Library/Application Support/JAEnhanced-Rend2"))
# texture, dark and light color, brightness range of the original
TEXTURES=[
    ("textures/common/water3.jpg",(14,32,30),(100,132,124),(120,235)),
    ("textures/h_evil/wfn2.png",(10,26,24),(200,212,206),(0,255)),
    ("textures/h_evil/wf3.png",(40,52,48),(214,222,216),(0,255))]
index={n.lower():(z,n) for z in map(zipfile.ZipFile,sorted(glob.glob(GAME_DIR+"/base/*.pk3"))) for n in z.namelist()}

def ffmpeg(src,vf,dst):
    subprocess.run(["ffmpeg","-v","error","-y","-i",src,"-vf",vf,"-q:v","2","-frames:v","1",dst],check=True)

os.makedirs(ROOT+"/build/ultra",exist_ok=True)
target=ROOT+"/build/ultra/zZz_ultra_water.pk3"
with tempfile.TemporaryDirectory() as tmp, zipfile.ZipFile(target,"w",zipfile.ZIP_DEFLATED) as out:
    for name,low,high,(first,last) in TEXTURES:
        z,real=index[name]; ext=name[-4:]; src=tmp+"/src"+ext; dst=tmp+"/dst"+ext
        with open(src,"wb") as f: f.write(z.read(real))
        color="geq=r='%s':g='%s':b='%s'"%tuple(
            "%d+(%d)*clip((0.3*r(X,Y)+0.59*g(X,Y)+0.11*b(X,Y)-%d)/%d,0,1)"%(l,h-l,first,last-first) for l,h in zip(low,high))
        if ext==".png": color+=":a='alpha(X,Y)'"
        ffmpeg(src,"format=%s,%s"%("rgba" if ext==".png" else "rgb24",color),dst)
        if "water3" in name:
            # blurred to remove streaks, on a 3x3 grid so it still tiles
            soft=tmp+"/soft.jpg"
            ffmpeg(dst,"format=rgb24,split=3[a][b][c];[a][b][c]hstack=3,split=3[d][e][f];[d][e][f]vstack=3,gblur=sigma=14:steps=3,crop=512:512",soft)
            dst=soft
        out.write(dst,real)
print(target)
