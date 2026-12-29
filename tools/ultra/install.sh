#!/bin/zsh
# Wgrywa wersje z build/ do /Applications i robi kopie poprzedniej w build/backups.
set -e
. ${0:A:h}/lib.sh
game_running && { echo "Gra dziala, najpierw ja zamknij."; exit 1 }
[ -d "$APP" ] || { echo "Brak $APP. Skrypt tylko aktualizuje istniejaca aplikacje."; exit 1 }
K=$R/build/backups/$(date +%Y-%m-%d_%H%M%S); mkdir -p $K
cp -Rc "$APP" $K/
for p in menu water sparks maps textures pbr ground; do
  f=zZz_ultra_$p.pk3
  if [ -f $R/build/ultra/$f ]; then
    [ -f "$GAME_DIR/jaenhanced/$f" ] && cp -c "$GAME_DIR/jaenhanced/$f" $K/
    cp -c $R/build/ultra/$f "$GAME_DIR/jaenhanced/$f"
  fi
done
install_into "$APP"
echo "Zainstalowane. Poprzednia wersja: $K"
