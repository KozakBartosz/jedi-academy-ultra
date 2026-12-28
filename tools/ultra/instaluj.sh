#!/bin/zsh
# Wgrywa wersje z build/ do /Applications i robi kopie poprzedniej w build/kopie.
set -e
. ${0:A:h}/lib.sh
gra_dziala && { echo "Gra dziala, najpierw ja zamknij."; exit 1 }
[ -d "$APP" ] || { echo "Brak $APP. Skrypt tylko aktualizuje istniejaca aplikacje."; exit 1 }
K=$R/build/kopie/$(date +%Y-%m-%d_%H%M%S); mkdir -p $K
cp -Rc "$APP" $K/
for p in menu water sparks maps textures pbr ground; do
  f=zZz_ultra_$p.pk3
  if [ -f $R/build/ultra/$f ]; then
    [ -f "$GRA/jaenhanced/$f" ] && cp -c "$GRA/jaenhanced/$f" $K/
    cp -c $R/build/ultra/$f "$GRA/jaenhanced/$f"
  fi
done
wgraj "$APP"
echo "Zainstalowane. Poprzednia wersja: $K"
