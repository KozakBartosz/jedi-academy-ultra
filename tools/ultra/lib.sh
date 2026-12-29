# shared by install.sh, test.sh and comparison/compare.py
R=${0:A:h:h:h}
APP="/Applications/Jedi Academy Ultra.app"
GAME_DIR=${GAME_DIR:-$HOME/Library/Application Support/JAEnhanced-Rend2}
game_running() { pgrep -x ja_enhanced.arm64 >/dev/null }
LSREGISTER=/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister
name_app() { # name_app <app> <name> <identifier>: the name, icon and version that Finder, Dock and Raycast show
  local c="$1/Contents" v=$(git -C $R log -1 --date=format:%Y.%-m.%-d --format=%cd) k val
  # the localized names win over Info.plist, so they are replaced too
  rm -rf "$c"/Resources/*.lproj "$c"/Resources/*.icns; mkdir -p "$c/Resources/en.lproj"
  cp $R/tools/ultra/icon/ultra.icns "$c/Resources/"
  printf 'CFBundleDisplayName = "%s";\nCFBundleName = "%s";\n' "$2" "$2" > "$c/Resources/en.lproj/InfoPlist.strings"
  for k val in CFBundleDisplayName "$2" CFBundleName "$2" CFBundleIdentifier "$3" CFBundleIconFile ultra.icns CFBundleDevelopmentRegion en \
             CFBundleShortVersionString "$v" CFBundleVersion "$v" LSApplicationCategoryType public.app-category.action-games; do
    plutil -replace $k -string "$val" "$c/Info.plist"
  done
  for k in CFBundleGetInfoString CFBundleLongVersionString CSResourcesFileMapped LSRequiresCarbon NSHumanReadableCopyright; do plutil -remove $k "$c/Info.plist" >/dev/null 2>&1 || true; done
}
hide_copies() { # apps in build/ are only test copies and backups, without this Raycast and Spotlight list them next to the real game
  local a; touch $R/build/.metadata_never_index
  # the list comes from the system, because it also remembers copies that were deleted long ago
  $LSREGISTER -dump | sed -nE 's/^path: +(.*\.app) \(0x[0-9a-f]+\)$/\1/p' | while IFS= read -r a; do
    if [[ $a == $R/build/* ]]; then $LSREGISTER -u "$a" >/dev/null 2>&1 || true; fi
  done
}
install_into() { # install_into <app> [name] [identifier]: copies the files from build/ into the app, names it and signs it again
  local m="$1/Contents/MacOS" p
  name_app "$1" "${2:-Jedi Academy Ultra}" "${3:-local.jaenhanced.ultra}"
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
