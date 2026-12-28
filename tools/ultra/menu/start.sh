#!/bin/zsh
# start.sh: robi start.jpg, pierwsza klatke kamery z ekranu glownego. Widac ja, dopoki mapa sie nie wczyta.
# Boki musza byc potega dwojki, inaczej oryginalny renderer wylacza gre.
# Uruchomic po kazdej zmianie flight.txt.
set -e
D=${0:A:h}; R=$D/../../..
python3 $D/gen.py puste
CZEKAJ=1 PROFIL=menu LIMIT=170 $R/tools/ultra/testuj.sh menu_start.cfg brak +set r_fullscreen 0 +set r_mode -1 +set r_customwidth 1920 +set r_customheight 1080 +set com_maxfps 60 +set s_volume 0 +set s_musicvolume 0
python3 - $R $D <<P
import sys,glob
from PIL import Image
f=max(glob.glob(sys.argv[1]+"/build/menu/dom/jaenhanced/screenshots/shot_start*"))
im=Image.open(f).convert("RGB"); print(im.size); im.resize((2048,1024),Image.LANCZOS).save(sys.argv[2]+"/start.jpg",quality=88)
P
python3 $D/gen.py
