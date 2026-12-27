# wspolne dla instaluj.sh i testuj.sh
R=${0:A:h:h:h}
APP="/Applications/Jedi Academy Ultra.app"
GRA=${GRA:-$HOME/Library/Application Support/JAEnhanced-Rend2}
gra_dziala() { pgrep -f '[M]acOS/ja_enhanced' >/dev/null }
wgraj() { # wgraj <app>: pliki z build/ do aplikacji i nowy podpis
  local m="$1/Contents/MacOS" p
  for p in ja_enhanced.arm64.app/Contents/MacOS/ja_enhanced.arm64:ja_enhanced.arm64 \
           code/game/jaenhancedgamearm64.dylib:jaenhanced/jaenhancedgamearm64.dylib \
           code/rd-rend2/rdcustomsp-rend2_arm64.dylib:rdcustomsp-rend2_arm64.dylib \
           code/rd-vanilla/rdcustomsp-vanilla_arm64.dylib:rdcustomsp-vanilla_arm64.dylib \
           launcher:launcher; do
    cp "$R/build/${p%%:*}" "$m/${p##*:}.new"
    [ ${p##*:} = ja_enhanced.arm64 ] && { otool -l "$m/${p##*:}.new" | grep -q '@executable_path/../Frameworks' || install_name_tool -add_rpath @executable_path/../Frameworks "$m/${p##*:}.new" 2>/dev/null }
    codesign --force -s - "$m/${p##*:}.new" 2>/dev/null
    mv -f "$m/${p##*:}.new" "$m/${p##*:}"
  done
  codesign --force -s - "$1" 2>/dev/null
  codesign -v --deep "$1"
}
