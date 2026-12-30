"""Enlarges a picture four times with an AI model. Used by outcast.py and weapons.py."""
import subprocess,time
import numpy as np
from PIL import Image
import pbr
UPSCALER="https://github.com/Kim2091/Kim2091-Models/releases/download/4x-PBRify_UpscalerV4/4x-PBRify_UpscalerV4.safetensors"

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
