#!/bin/zsh
# test.sh <skrypt.cfg> <mapa albo save> [dodatkowe opcje gry]
# Uruchamia wersje z build/ na osobnym profilu (build/test), zapisy i ustawienia gry zostaja nietkniete.
# Zrzuty laduja w build/test/home/jaenhanced/screenshots. Skrypt musi konczyc sie "quit".
set -e
. ${0:A:h}/lib.sh
# WAIT=1: poczekaj, az nikt nie bedzie gral ani testowal
if [ -n "$WAIT" ]; then n=0; while [ $n -lt 8 ]; do if game_running; then n=0; else n=$((n+1)); fi; sleep 0.$((RANDOM%5+3)); done; fi
game_running && { echo "Gra juz dziala, najpierw ja zamknij."; exit 1 }
# PROFILE=nazwa: osobny katalog w build/, EXTRA_PAKS=katalog: paczki pk3 dolozone tylko do testu, LIMIT=sekundy
T=$R/build/${PROFILE:-test}; H=$T/home; mkdir -p $H/base $H/jaenhanced/saves $H/jaenhanced/screenshots; find $H/jaenhanced/screenshots -name "shot*.jpg" -delete
for p in "$GAME_DIR"/base/*.pk3; do ln -sf "$p" $H/base/; done
if [ -n "$EXTRA_PAKS" ]; then for p in "$EXTRA_PAKS"/*.pk3; do ln -sf "${p:A}" $H/base/; done; fi
for p in "$GAME_DIR"/jaenhanced/*.pk3; do ln -sf "$p" $H/jaenhanced/; done
for p in $R/build/ultra/zZz_ultra_*.pk3(N); do ln -sf "$p" $H/jaenhanced/; done
cp "$GAME_DIR/jaenhanced/jaenhanced_sp.cfg" $H/jaenhanced/
cp $R/tools/ultra/tests/*.cfg $H/jaenhanced/
rm -rf "$T/Ultra.app"; cp -Rc "$APP" "$T/Ultra.app"
# inna nazwa i identyfikator, zeby macOS nie pomylil kopii testowej z prawdziwa gra
for k v in CFBundleIdentifier local.jaenhanced.ultra.test CFBundleName "Ultra TEST" CFBundleDisplayName "Ultra TEST"; do plutil -replace $k -string "$v" "$T/Ultra.app/Contents/Info.plist"; done
install_into "$T/Ultra.app"
cmd=devmap
# zapis z gry albo wlasny testowy z build/test/home/jaenhanced/saves
if [ -f "$GAME_DIR/jaenhanced/saves/$2.sav" ]; then cp "$GAME_DIR/jaenhanced/saves/$2.sav" $H/jaenhanced/saves/; fi
if [ -f "$H/jaenhanced/saves/$2.sav" ]; then cmd=load; fi
c=${1:t:r}; m=$2; shift 2
"$T/Ultra.app/Contents/MacOS/ja_enhanced.arm64" +set fs_homepath $H +set fs_basepath $H "$@" +$cmd $m +exec $c.cfg </dev/null >$T/log.txt 2>&1 &
g=$!; for i in {1..${LIMIT:-150}}; do kill -0 $g 2>/dev/null || break; sleep 1; done
kill $g 2>/dev/null && { echo "Nie skonczyl w ${LIMIT:-150} s"; exit 1 }
/bin/ls $H/jaenhanced/screenshots; echo "log: $T/log.txt"
