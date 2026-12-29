# Jedi Academy Ultra

A modern-looking version with faster fights of the *Star Wars Jedi Knight: Jedi Academy* (2003) single player campaign, built for Apple Silicon Macs.

It is a fork of [Jedi Academy: Enhanced](https://github.com/JAEnhanced/JAEnhanced) with a heavily extended Rend2 renderer, reworked saber combat and new movement. Everything can be tuned in the in-game menus.

![An empty hangar on Vjun with the title Jedi Academy Ultra reflected in the polished floor](docs/images/hero.jpg)

## Before and after

**[Drag-to-compare page](https://kozakbartosz.github.io/jedi-academy-ultra/)**

| Original | Ultra |
|---|---|
| ![](docs/images/academy-original.jpg) | ![](docs/images/academy-ultra.jpg) |
| ![](docs/images/tomb-original.jpg) | ![](docs/images/tomb-ultra.jpg) |
| ![](docs/images/jungle-original.jpg) | ![](docs/images/jungle-ultra.jpg) |
| ![](docs/images/city-original.jpg) | ![](docs/images/city-ultra.jpg) |
| ![](docs/images/reactor-original.jpg) | ![](docs/images/reactor-ultra.jpg) |
| ![](docs/images/energy-original.jpg) | ![](docs/images/energy-ultra.jpg) |
| ![](docs/images/arena-original.jpg) | ![](docs/images/arena-ultra.jpg) |
| ![](docs/images/statue-original.jpg) | ![](docs/images/statue-ultra.jpg) |

### The PBR textures are fixed, not just used

In plain Rend2 the depth from the PBR pack leaves saw teeth along every edge. Ultra traces that depth properly, so the edges stay clean. Floor slabs in the Jedi Academy, up close:

| Original | PBR pack in plain Rend2 | Ultra |
|---|---|---|
| ![](docs/images/floor-original.jpg) | ![](docs/images/floor-pbr.jpg) | ![](docs/images/floor-ultra.jpg) |

"Original" is the untouched game data with the classic renderer, running on the Enhanced engine, because the 32-bit Steam build no longer starts on current macOS. "Ultra" runs at 2560x1440 with everything at maximum and the mods listed below. Fights are not scripted, so poses differ.

## What this fork adds

**Graphics**
- Screen-space reflections on water, wet floors, metal, glass and stone that follow the relief and roughness of each surface
- Light in the air: shafts from windows, lamps, the sun and lightsabers
- Light bouncing off walls and floors, ambient occlusion, bloom and eye adaptation
- Soft shadows from lightsabers and other moving lights, and sabers that light up the whole room
- Temporal anti-aliasing, colour styles, sharpening
- Separate resolution for the 3D world, reflections and occlusion, so the menus stay sharp
- Temporal upscaling: below the full 3D resolution several frames are joined at the size of the screen, so the picture stays sharp
- New water and lava, and a fix for parallax mapping that Rend2 lost on some surfaces

**Combat**
- Manual saber block with several guard poses, and a perfect block that sends the shot straight back
- Dodge, including once in mid-air
- Wind-up on the saber throw, and a throw for the double-bladed saber
- Sparks and impact sounds on walls and enemies, rounder saber trails
- Off-hand pistol on its own key, kick with any weapon, blocking Force lightning

**Movement and camera**
- Fluid wall running in any direction, wall jumps and smooth ledge climbing
- Roll on a tap of crouch, slide when you hold it
- Over-the-shoulder camera with adjustable distance, side and field of view

New *Ultra*, *Light & Materials*, *Gameplay* and *Combat* tabs in the settings control most of this, and many options go back to the original behaviour.

## Mods and projects used

This build stands on other people's work. Please support the original pages.

| Project | What it gives |
|---|---|
| [Jedi Academy: Enhanced](https://jkhub.org/files/file/2550-jedi-academy-enhanced) ([code](https://github.com/JAEnhanced/JAEnhanced)) | The base of this fork: RGB sabers, holsters, new Force powers, character customization and its bundled packs (head swaps, Jedi and stormtrooper models, weapons, lightsaber hilts, saber builder). [Full feature list](README-JAEnhanced.md) |
| [OpenJK](https://github.com/JACoders/OpenJK) | The engine under Enhanced |
| Rend2, by SomaZ, Xycaleth and other OpenJK contributors | The modern renderer that all the graphics work here extends |
| [Jedi Academy PBR Retexture 0.8](https://jkhub.org/files/file/4240-jedi-academy-pbr-retexture/) by anti2 | PBR textures and reflection probes for most single player levels |
| [The Jedi Academy Texture Overhaul 0.3](https://www.moddb.com/mods/the-jedi-academy-texture-overhaul) | HD textures where the PBR pack has none |
| [PBRify Remix](https://github.com/Kim2091/PBRify_Remix) by Kim2091 (CC0) | AI models that make the missing normal and roughness maps, run locally |
| [SMAA](https://github.com/iryoku/smaa) by Jorge Jimenez and others | Edge anti-aliasing in Rend2 |

**None of the texture packs, models or game files are in this repository.** It has only code and scripts. Download the packs from their own pages. Some scripts then build extra files from your own copy of the game.

## Status and building

There is no ready-to-play download yet. You need your own copy of Jedi Academy ([Steam](https://store.steampowered.com/app/6020/), [GOG](https://www.gog.com/game/star_wars_jedi_knight_jedi_academy)) and a working Jedi Academy: Enhanced install.

```sh
brew install cmake ninja ffmpeg
tools/ultra/build.sh                 # builds the engine, game and renderers into build/
python3 tools/ultra/menu/gen.py      # builds the settings menus from your Enhanced files
```

`tools/ultra/install.sh` updates an existing `/Applications/Jedi Academy Ultra.app`. It does not create the app from scratch.

Only macOS on Apple Silicon has been built and tested. The full guide, all settings and the layout of the code are in [ULTRA.md](ULTRA.md).

## License

The code is under [GPLv2](LICENSE.txt), like OpenJK and Jedi Academy: Enhanced.

This is a non-commercial fan project. It is not affiliated with or endorsed by Lucasfilm, Disney, Activision or Raven Software. Star Wars, Jedi and Jedi Knight are trademarks of Lucasfilm Ltd.
