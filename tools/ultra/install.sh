#!/bin/zsh
# Installs the version from build/ into /Applications and keeps a copy of the previous one in build/backups.
set -e
. ${0:A:h}/lib.sh
game_running && { echo "The game is running, close it first."; exit 1 }
[ -d "$APP" ] || { echo "$APP not found. This script only updates an existing app."; exit 1 }
K=$R/build/backups/$(date +%Y-%m-%d_%H%M%S); mkdir -p $K
cp -Rc "$APP" $K/
for p in menu water sparks effects maps textures pbr ground weapons; do
  f=zZz_ultra_$p.pk3
  if [ -f $R/build/ultra/$f ]; then
    [ -f "$GAME_DIR/jaenhanced/$f" ] && cp -c "$GAME_DIR/jaenhanced/$f" $K/
    cp -c $R/build/ultra/$f "$GAME_DIR/jaenhanced/$f"
  fi
done
# the Outcast campaign, big and always possible to build again, so without a copy of the previous one
for f in $R/build/ultra_outcast/zzz_outcast*.pk3(N); do cp -c $f "$GAME_DIR/base/"; done
install_into "$APP"
hide_copies
touch "$APP"; $LSREGISTER -f "$APP"  # shows a new name and icon right away
echo "Installed. Previous version: $K"
