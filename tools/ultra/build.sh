#!/bin/zsh
# Builds the engine, the game and both renderers into build/. Needs: brew install cmake ninja
set -e
export PATH=/opt/homebrew/bin:$PATH
R=${0:A:h:h:h}
if [ ! -f $R/build/build.ninja ]; then
  off=(); for o in MPCGame MPDed MPEngine MPGame MPRdVanilla MPRend2 MPUI JK2SPEngine JK2SPGame JK2SPRdVanilla JK2SPRdRend2 PortableVersion; do off+=(-DBuild$o=OFF); done
  on=(); for o in SPEngine SPGame SPRdVanilla SPRend2 OpenALSupport EalMan; do on+=(-DBuild$o=ON); done
  cmake -S $R -B $R/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 $on $off
fi
ninja -C $R/build
clang -O2 -fobjc-arc -arch arm64 -mmacosx-version-min=11.0 -framework AppKit $R/tools/ultra/launcher/launch.m -o $R/build/launcher
