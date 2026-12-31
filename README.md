# Jedi Academy Ultra

A modern-looking version with faster fights of the *Star Wars Jedi Knight: Jedi Academy* (2003) single player campaign, built for Apple Silicon Macs.

It is a fork of [Jedi Academy: Enhanced](https://github.com/JAEnhanced/JAEnhanced) with a heavily extended Rend2 renderer, reworked saber combat, new shooting and movement, a skill tree and the Jedi Outcast campaign. Most of it can be tuned in the in-game menus.

**[Compare the graphics: drag-to-compare page](https://kozakbartosz.github.io/jedi-academy-ultra/)**

![An empty hangar on Vjun with the title Jedi Academy Ultra reflected in the polished floor](docs/images/hero.jpg)

## New in Ultra

Everything here was made for this project.

**Lightsaber combat**
- Manual block on its own button, with guard poses for one saber, two sabers and a staff
- Perfect block: press just before the hit and the shot flies straight back at the shooter
- Normal block: a different swing each time, and the shot flies off at random
- Holding the block tires the character, and imperfect blocks cost Force
- Perfect blocks and dodges give some Force back
- Blocking Force lightning, with arcs that wind around the blade
- Saber throw with a wind-up, also for the double-bladed saber
- Kick with any weapon, and a separate key for the special attack
- Off-hand pistol on its own key while you hold a lightsaber
- Sparks and impact sounds on walls and enemies, rounder saber trails
- Sliders for blade thickness, trail length and blaster damage

**Shooting**
- Aiming on the right button, with a small zoom and less spread
- Magazines and reloading for rifles, pistols and the bowcaster
- Pistols and rifles fire as fast as you click
- Fire modes: single or automatic, normal or charged, normal or bouncing bolts
- Imperial pistol and DH-17 as new weapons
- E-5, DC-15S, DC-15A and Z-6 can be picked before a mission, without cheats
- Detailed models of the DL-44, Bryar and E-11, held by visible hands in first person
- Magazine, spare ammo and fire mode on the HUD

**Movement and camera**
- Smooth wall running: level, diagonal or straight up
- Jumping from wall to wall, holding on to a wall and climbing over ledges
- Dash in any direction, also in mid-air
- Roll on a tap of crouch, in eight directions, steered all the way
- Slide when you hold crouch, faster downhill
- Dodging: rolls, flips and wall runs let shots pass by
- Over-the-shoulder camera with a key that swaps the shoulder
- Sliders for camera distance, side, height, field of view and running speed

**Path of Jedi skill tree**
- Six branches: Saber, Mercenary, Dark Side, Force, Light Side and Movement
- XP for goals, secrets, enemies and supplies, and points for finished missions
- Its own tab in the datapad, and free changes between missions
- XP bar during the game, and your weapons and skills on the loading screen
- Works with older saves, and can be turned off to get the original Force powers back
- Still in progress: skills that are not ready yet are crossed out in the game

**Jedi Outcast campaign**
- The whole Jedi Outcast campaign with the combat, movement and graphics of Ultra (needs your own copy of the game)
- Single, dual and double-bladed lightsabers from the start
- Choice of weapons before the campaign
- Kyle as a playable character, in Academy as well
- HD textures with PBR maps for the Outcast maps

**Graphics**
- Reflections on water, wet floors, metal, glass and stone that follow the relief of each surface
- Lightsabers that light up the whole room and show in reflections
- Light in the air from windows, lamps, the sun and lightsabers
- Light bouncing off walls and floors, ambient occlusion, bloom and eye adaptation
- Soft shadows from lightsabers and other moving lights
- Temporal anti-aliasing and upscaling, so a lower 3D resolution stays sharp
- Parallax mapping with clean edges
- New water and lava, and smoke that fades out softly near walls
- New look of Force lightning, Protect, Absorb, Rage and Heal
- Extra HD textures and PBR maps where the texture packs have none
- Colour styles, sharpening and separate resolutions for the 3D world and the effects

**Menus and Mac**
- Main menu with a live 3D scene, and all menus in a new blue style
- New settings tabs: Ultra, Light & Materials, Gameplay, Combat and Guns
- Many changes can be switched back to the original behaviour
- Built for Apple Silicon Macs

The full list with all the settings is in [ULTRA.md](ULTRA.md).

## Already in the mod

<details open>
<summary><b>From Jedi Academy: Enhanced, not made by us</b></summary>

These come from [Jedi Academy: Enhanced](https://jkhub.org/files/file/2550-jedi-academy-enhanced), the mod that Ultra is built on. [Full feature list](README-JAEnhanced.md).

**Lightsabers**
- RGB lightsaber colours
- SFX saber blades and ignition flare
- Lightsabers holstered on the belt or back
- Build your own lightsaber, and extra hilts
- First person lightsaber with TrueView

**Force and weapons**
- New Force powers: Insanity, Destruction, Repulse and Stasis
- Saber throw as a Force power
- Adjustable Force recharge speed
- Usable Tusken rifle and Noghri stick, and the base for the E-5 and DC-15 blasters
- Switching between the DL-44 and the Bryar
- E-Web gun that can be taken off its mount

**Characters**
- Head swapping
- RGB colours for every player species
- Extra Jedi and stormtrooper models

**Game and screen**
- Movement closer to multiplayer, with bunny hopping
- Radar and minimap
- AI workshop for controlling enemy behaviour
- Widescreen HUD, and cutscenes without black bars
- All features and fixes of OpenJK

</details>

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
