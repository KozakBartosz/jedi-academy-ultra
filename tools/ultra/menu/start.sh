#!/bin/zsh
# start.sh: makes start.jpg, the first frame of the main menu camera. It is shown until the map is loaded.
# Its sides have to be powers of two, otherwise the original renderer quits the game.
# Run it after every change to flight.txt.
set -e
D=${0:A:h}; R=$D/../../..
python3 $D/gen.py empty
WAIT=1 PROFILE=menu LIMIT=170 $R/tools/ultra/test.sh menu_start.cfg none +set r_fullscreen 0 +set r_mode -1 +set r_customwidth 1920 +set r_customheight 1080 +set com_maxfps 60 +set s_volume 0 +set s_musicvolume 0
python3 - $R $D <<P
import sys,glob
from PIL import Image
f=max(glob.glob(sys.argv[1]+"/build/menu/home/jaenhanced/screenshots/shot_start*"))
im=Image.open(f).convert("RGB"); print(im.size); im.resize((2048,1024),Image.LANCZOS).save(sys.argv[2]+"/start.jpg",quality=88)
P
python3 $D/gen.py
