"""Makes ultra.icns: the JAEnhanced icon in the sea colours of the Ultra menus. Needs macOS (sips, iconutil), numpy and pillow."""
import os,subprocess,tempfile
import numpy as np
from PIL import Image
HERE=os.path.dirname(os.path.abspath(__file__)); ROOT=os.path.abspath(HERE+"/../../..")
# brightness of the original -> new colour, from the dark sea to the light blue of the menu frames
RAMP=[(0,(0,5,8)),(.18,(2,24,30)),(.4,(8,68,80)),(.62,(24,128,145)),(.82,(84,200,214)),(1,(196,250,255))]
with tempfile.TemporaryDirectory() as t:
    subprocess.run(["sips","-s","format","png",ROOT+"/code/macosx/JKEnhanced.icns","--out",t+"/in.png"],check=True,stdout=subprocess.DEVNULL)
    a=np.asarray(Image.open(t+"/in.png").convert("RGBA"),float)/255
    v=a[...,:3]@[.3,.59,.11]; v=np.clip((v-.06)/.8,0,1)**1.25   # more contrast, otherwise it looks washed out next to other icons
    c=np.stack([np.interp(v,[k for k,_ in RAMP],[x[i] for _,x in RAMP]) for i in range(3)],-1)
    icon=Image.fromarray(np.dstack([c,a[...,3]*255]).round().astype(np.uint8))
    d=t+"/ultra.iconset"; os.mkdir(d)
    for s in (16,32,128,256,512):
        for k in (1,2): icon.resize((s*k,s*k),Image.LANCZOS).save(f"{d}/icon_{s}x{s}{'@2x' if k==2 else ''}.png")
    subprocess.run(["iconutil","-c","icns",d,"-o",HERE+"/ultra.icns"],check=True)
print(HERE+"/ultra.icns")
