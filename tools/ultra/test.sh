#!/bin/zsh
# test.sh <script.cfg> <map or save> [more game options]
# Runs the version from build/ on a separate profile (build/test), so the real saves and settings stay untouched.
# Screenshots go to build/test/home/jaenhanced/screenshots. The script has to end with "quit".
set -e
. ${0:A:h}/lib.sh
# WAIT=1: wait until nobody is playing or testing
if [ -n "$WAIT" ]; then n=0; while [ $n -lt 8 ]; do if game_running; then n=0; else n=$((n+1)); fi; sleep 0.$((RANDOM%5+3)); done; fi
game_running && { echo "The game is already running, close it first."; exit 1 }
# PROFILE=name: a separate folder in build/, EXTRA_PAKS=folder: pk3 packs added only for the test, LIMIT=seconds
T=$R/build/${PROFILE:-test}; H=$T/home; mkdir -p $H/base $H/jaenhanced/saves $H/jaenhanced/screenshots; find $H/jaenhanced/screenshots -name "shot*.jpg" -delete
for p in "$GAME_DIR"/base/*.pk3; do ln -sf "$p" $H/base/; done
if [ -n "$EXTRA_PAKS" ]; then for p in "$EXTRA_PAKS"/*.pk3; do ln -sf "${p:A}" $H/base/; done; fi
for p in "$GAME_DIR"/jaenhanced/*.pk3; do ln -sf "$p" $H/jaenhanced/; done
for p in $R/build/ultra/zZz_ultra_*.pk3(N); do ln -sf "$p" $H/jaenhanced/; done
cp "$GAME_DIR/jaenhanced/jaenhanced_sp.cfg" $H/jaenhanced/
cp $R/tools/ultra/tests/*.cfg $H/jaenhanced/
rm -rf "$T/Ultra.app"; cp -Rc "$APP" "$T/Ultra.app"
# a different name and identifier, so macOS does not mistake the test copy for the real game
install_into "$T/Ultra.app" "Ultra TEST" local.jaenhanced.ultra.test
cmd=devmap
# a save from the real game, or a test one from build/test/home/jaenhanced/saves
if [ -f "$GAME_DIR/jaenhanced/saves/$2.sav" ]; then cp "$GAME_DIR/jaenhanced/saves/$2.sav" $H/jaenhanced/saves/; fi
if [ -f "$H/jaenhanced/saves/$2.sav" ]; then cmd=load; fi
c=${1:t:r}; m=$2; shift 2
# without the skill tree, because the scripts use Force powers and moves that a new player does not have. skill_tree.cfg turns it on
"$T/Ultra.app/Contents/MacOS/ja_enhanced.arm64" +set fs_homepath $H +set fs_basepath $H +set g_skillTree 0 "$@" +$cmd $m +exec $c.cfg </dev/null >$T/log.txt 2>&1 &
g=$!; for i in {1..${LIMIT:-150}}; do kill -0 $g 2>/dev/null || break; sleep 1; done
$LSREGISTER -u "$T/Ultra.app" >/dev/null 2>&1 || true
kill $g 2>/dev/null && { echo "Did not finish in ${LIMIT:-150} s"; exit 1 }
/bin/ls $H/jaenhanced/screenshots; echo "log: $T/log.txt"
