# shared by install.sh, test.sh and comparison/compare.py
R=${0:A:h:h:h}
APP="/Applications/Jedi Academy Ultra.app"
GAME_DIR=${GAME_DIR:-$HOME/Library/Application Support/JAEnhanced-Rend2}
game_running() { pgrep -x ja_enhanced.arm64 >/dev/null }
install_into() { # install_into <app>: copies the files from build/ into the app and signs it again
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
