# Jedi Academy Ultra

My version of [JAEnhanced](https://github.com/JAEnhanced/JAEnhanced) (Jedi Knight: Jedi Academy, single player) for Macs with an Apple processor.
Base: commit `c94fd795`, GPLv2 license. My changes are on the `ultra` branch.

The repo holds only code and scripts. The game is not here, you need your own copy.

## What it adds

**Graphics** (the Ultra tab in the settings)
- reflections on water, concrete, glass, metal, grates and models (`M` turns them on and off),
- saber blades in reflections are calculated from where the blade is, so they stay whole, soft and visible even when the blade is outside of the picture (`r_ssrSabers`, 0 = found on the screen; `r_ssrSaberBlur`),
- soft shadows in corners, also called ambient occlusion (`O` turns them on and off),
- colour styles, sharpening and darker edges of the picture,
- separate resolution for the 3D world, reflections and shadows, while the menus stay sharp,
- a lower 3D resolution stays sharp, because several frames are joined at the size of the screen (`r_taaUpscale`, 0 stretches the picture as before; needs Smooth Picture),
- sabers light up the whole room, not just what is next to the blade (slider in Light & Materials, `cg_saberLight`, 0 = as in the original),
- water is no longer blue and reflects its surroundings,
- lava with a solid crust and glowing cracks,
- smoke, fire and glows fade out near walls and floors instead of being cut off in a hard line, and floors do not shine through smoke (`r_softParticles`, 0 = as in the original),
- Force powers: Protect, Absorb and Rage are a thin light around the body that flares up when something hits it, lightning is violet as in Outcast with thin arcs that catch on bodies, sabers and objects, and Heal has no blue cloud; the bowcaster is green again (`cg_ultraEffects`, 0 = as in the game files, from the next map).

**Camera** (the Gameplay tab): over-the-shoulder view, field of view, distance, switching shoulders.

**Combat** (the Combat and Guns tabs)
- manual saber block on the right mouse button, best just before the hit,
- a perfect block also reaches for shots that would fly past (`g_saberBlockReach`); with a normal one the saber and the body turn towards the shot or the enemy's blade,
- a shot stopped without a perfect block costs Force: 8, 7 or 6 points by Saber Defense level, and the Force does not come back for half a second (`g_saberBlockForce`, 0 = free); without the Force the block stops only what hits the blade itself, shots and sabers alike (`g_saberBlockEmpty`, % of the rest that is still stopped); a perfect block gives 5 points and a dodged attack 3 (`g_saberBlockReward`, `g_dodgeReward`),
- dash: block + direction + jump, or a quick click of crouch in mid-air with any weapon; once per flight and longer in the air, with the body stretched out in the direction of the jump; a click without a direction dashes where the player looks; crouch held longer never dashes: still held at the landing it slides, released around the landing (or clicked right before it) it rolls; a higher Force Jump level makes it stronger; it costs 15 Force points and is much weaker without them (`g_dash`, `g_dashSpeed`, `g_dashForce`, `g_dashPause`),
- the player's legs turn more smoothly (`cg_smoothLegs`: time in ms, 0 = as in the original),
- the player's Force lightning goes by time and not by frames: about 60 damage per second, 40 to 80 on level 3 (up to 110 with both hands), and a full gauge lasts 5 seconds, 3.3 with both hands (`g_lightningDamage`, `g_lightningCost`, 0 = as in the original),
- the powers of JA Enhanced that had no icon have a violet one and a name; Blinding and Invulnerability do nothing yet, only their icons are ready (`NEW_POWERS` in `tools/ultra/menu/blue_theme.py`), and Destruction is louder when thrown and in flight (`cg_ultraEffects`),
- holding the block stops 60% of the damage from Force lightning (`g_saberBlockLightning`), and the blade collects it: arcs wind around the blade and die out slowly,
- a burst of sparks and a strong sound when a swing hits a wall, and a flash as well when it hits an enemy (`cg_saberSparks`: 0 = as in the original, 1 = default, 2 = twice as many sparks),
- the edge of the saber trail follows a round arc (`CG_SaberArc`),
- the player runs at 85% of the original speed, walking and enemies are unchanged (slider in Gameplay, `g_playerSpeed`),
- with a saber in hand, a shot at the player either hurts or is deflected, it never flies through the body (except during evasive moves, see below); a held block starts at 100% and falls over 2.5 s (`g_saberBlockTire`) to 50%, or to 75% with Saber Defense level 3 (`g_saberBlockShots`, `g_saberBlockShotsMax`); after the button is released the arms need 1.5 s to rest; a shot that hits the blade is always deflected,
- a normal block picks its move at random from a pool of animations (`WP_ManualBlockPickSwing`), 5 in a row are always different; with a perfect one the saber moves to the path of the shot without a swing and soon returns to the basic pose (`CG_GuardMove`),
- in strong wind (the train, `t1_rail`) the character does not cover their face while blocking,
- perfect block: the character stays still, the shot goes straight back to the enemy, with a bright flash and a loud sound (effect `saber/perfect_block`); normal block: the character swings the saber and the shot flies off at random, up to 60 degrees away from the enemy (`g_saberBlockSpread`),
- when standing, a held block is the saber held diagonally in front of the body with both hands, like a screen (`CG_GuardArms` in `code/cgame/cg_players.cpp`); when moving forward or back the saber is level, when moving sideways it guards that side; two sabers are crossed when standing or moving forward,
- rolls keep the speed of the run, start with a burst and go in eight directions; the keys and the view steer them all the way (`g_rollTurn`), and after 70% of the roll any key goes over to running, jumping or fighting (`g_rollFree`) (`g_roll`, 0 = as in the original; `g_rollBoost`, `g_rollFriction`, `g_rollTime`); a roll right after a hard landing gives back half of the fall damage,
- nothing hurts the player in the middle of a roll, at its start and end 50% of the hits pass through (slider in Combat, `g_rollDodge`, 0 = as in the original),
- during flips and wall runs 30% of the shots pass through the player and fly on (slider in Combat, `g_rollEvade`),
- wall running as one smooth move in any direction: level, diagonal and up (the direction comes from the keys and from how hard the player runs into the wall or looks up), jumping off to the next wall, holding on to a wall by keeping jump pressed, smooth climbing over ledges; it needs a run-up and a moment in the air (`g_wallRunDelay`, twice as long without a jump), so stepping off a kerb next to a wall does nothing (`g_wallRun`, 0 = the old move; `g_wallRunForce`: Force points for a second on the wall, much less than a Force jump takes, and without the Force the run ends three times sooner; `g_wallRunTime`, `g_wallRunSpeed`, `g_wallRunMin`, `g_ledgeClimb`; code in `code/game/bg_wallmove.cpp`),
- the shoulder camera stays on its shoulder during a wall run and only moves a little away from a wall on its side (`cg_wallCamera`, 0 = it does not move),
- when running along a wall the legs lean as in the animation and the upper body straightens up a little (40%, `WALLTORSO_PART` in `code/cgame/cg_players.cpp`), the hand next to the wall slides along it, a lit blade keeps away from the wall, and holding the block raises the saber,
- crouching while running: a tap rolls, holding the key slides with a boost at the start; the keys turn the slide only a little; on flat ground it lasts about a second, braking harder the longer it lasts and the slower it gets, and downhill it speeds up; saber, block, weapons and the Force work during it, and a jump keeps the speed (`g_slide`, 0 = as in the original; `g_slideBoost`, `g_slideFriction`; code in `code/game/bg_crouchslide.cpp`),
- blaster damage is 1.5 times higher, for the player and for enemies, except sniper rifles and explosions (slider, `g_laserDamage`),
- saber throw with a wind-up: the saber leaves the hand after 300 ms, blocking before that cancels the throw (`g_saberThrowWindup`, 0 = as in the original),
- a double-bladed saber can be thrown too (`g_saberThrowStaff`),
- a kick with any weapon, and a separate key for the special attack,
- a pistol in the left hand on its own key (T): works with every saber and style, draws and holsters itself,
- the pistols of the player fire with every click, at most once in 140 ms; holding the button fires at the old speed, and only the Bryar keeps the charged shot (`g_pistolClickTime`, 0 = as in the original),
- with a gun in the hand the right button aims: the gun comes closer to the middle and the view zooms in a little (`cg_gunAimZoom`), but you only walk (`g_gunAimWalk`). Without aiming shots spread more (`g_gunHipSpread`, degrees on top of the usual spread, half for pistols; not for the flechette, the rocket launcher and the concussion rifle). The second fire is on the special attack key (R). The disruptor keeps its scope and explosives keep their second throw on the right button (`g_gunAim`, 0 = the original buttons),
- rifles (E-11, E-5, DC-15S, DC-15A) fire with every click, at most once in 200 ms (`g_rifleClickTime`, 0 = off), and have a magazine of 30 shots (`g_rifleMagazine`, 0 = no reloading; `g_reloadTime`). A tap of the special attack key reloads, an empty magazine reloads by itself, holding the key switches between single shots and automatic fire (`g_rifleAuto`). Both modes use one unit of ammo for a shot, hit equally hard and have the same spread (`g_rifleSpread`). The code is in `code/game/bg_playerguns.cpp`,
- pistols and the bowcaster have magazines and use the special attack key in the same way (`g_pistolMagazine`, 15 shots; `g_bowcasterMagazine`, 10 bolts; 0 = no reloading). Holding the key switches the pistol of Kyle between normal and charged shots (`g_pistolCharged`) and the bowcaster between normal and bouncing ones (`g_bowcasterBounce`), and the left button fires them. A charged shot uses up to 5 shots of the magazine,
- the HUD shows the magazine, the rest of the ammo to the right of it, both in shots, and what the gun fires: one stroke for single shots, three for automatic fire, a thick one for charged shots, a bolt jumping off the floor for bouncing ones,
- extra weapons: the Bryar always comes with the pistol, and the weapon choice before a mission has a third row with the Imperial pistol, DH-17, E-5, DC-15S, DC-15A and Z-6. The number key pressed again goes through the pistols, the carbines or the heavy guns (`g_extraWeapons`, 0 = original weapons only, 2 = you always have them all). The Imperial pistol and the DH-17 need `zZz_ultra_weapons.pk3`,
- through the eyes the guns are closer and larger (`cg_gunClose`, 1 = as in the original) and rest a little to the side until the player aims (`cg_gunAside`, 0 = always in the middle). While crouching and sliding they point lower and turn to the left (`cg_gunTilt`, 0 = off). The hands of the character hold the guns that have our own models: DL-44, Bryar and E-11 (`cg_gunHands`, 0 = as in the original; the places are in `viewGrips` in `code/cgame/cg_weapons.cpp`).

**Path of Jedi, the skill tree** (the Combat tab, `g_skillTree`, 1 = on, the default; 0 = the original Force powers)
- the player starts with 3 points and gets 1 for each finished mission and 1 for every 1000 XP; an older save gets the points for the missions it has behind it. One rank in a skill opens the skills connected to it. The design is in `docs/path-of-jedi.html`,
- XP comes during the mission: 100 for a goal, also for each planted or disarmed charge, 50 for a secret, 5 for ammo and supplies that lie on the map, and 5 to 100 for an enemy, at most 2000 for the enemies of one map. A fall or a trap counts when the player pushed or hurt the enemy just before. `g_skillTreeXP 0` turns XP off and gives 2 points for a mission,
- a bar at the bottom of the screen shows the level and the XP to the next point (`cg_skillXPBar`, 0 = off), the same bar is next to the tree,
- the loading screen shows the weapons and the skills that the player will have on the map,
- it is the SKILLS tab of the datapad (Tab). The first 3 points are spent before a new game, on a screen between the character and the lightsaber. The tab opens by itself once after loading an older save. Between missions the tree takes the place of the Force power choice,
- between missions every point can be moved for free. During a mission only the ranks taken since the datapad was opened can be given back, except when the player lacks Jump, Push or Pull that the story has already given: then Respec works, so nobody gets stuck,
- skills that are not in the game yet are crossed out and cannot be bought; the path leads through them to the skills behind,
- the ranks are kept in the save in `g_skillTreeData`, next to the Force levels of the story, so turning the tree off brings those levels back. Force points that were not spent on the original screen while the tree was on do not come back,
- the canister of bacta heals when it is picked up, so Toughness doubles that.

**Jedi Outcast** (New Game, the JEDI OUTCAST button; it shows up when the Outcast pack is installed)
- the whole campaign of the previous game with the combat, graphics and characters of Academy; the scenes keep Kyle,
- before the start the player picks the weapons, with or without the lightsaber (`g_outcastArsenal`: the sum of 2^number of each weapon from `code/game/weapons.h`, -1 = all of them, 0 = as in Outcast). The chosen weapons are there on every map, the story can only add to them,
- single, dual and double-bladed sabers are available from the start,
- Kyle is one of the characters, in Academy as well,
- the CO-OP button is a placeholder, the plan is in `docs/coop-plan.md`.

## Where things are

| Place | What |
|---|---|
| `shared/rd-rend2`, `code/rd-rend2` | graphics, the effects are in `glsl/ssr.glsl`, `ssrmask.glsl`, `gtao.glsl`, `tonemap.glsl` |
| `code/game`, `code/cgame` | combat and camera |
| `code/ui`, `tools/ultra/menu/gen.py` | menus, the tabs are described at the top of `gen.py` |
| `code/game/bg_skilltree.cpp` | the skill tree: skills, prices, texts and rules, built into the game and the engine |
| `code/game/g_skilltree.cpp` | the skill tree in the game: points, saves and what each rank does |
| `code/ui/ui_skilltree.cpp`, `tools/ultra/menu/skilltree.py` | the screen of the skill tree, its tab in the datapad and its pictures |
| `code/game/g_outcast.cpp` | the Outcast campaign: weapons, Force and objectives |
| `tools/ultra/outcast/build_pack.py` | turns the owner's copy of Jedi Outcast into a pack for this game: maps, scenes, animations, texts |
| `tools/ultra/water/water.py` | changes the water textures |
| `tools/ultra/lava/lava.py` | makes the lava and the darker fog on `taspir1` |
| `tools/ultra/sparks/sparks.py` | makes the saber spark effects |
| `tools/ultra/effects/effects.py` | makes the lightning, Rage, Heal and bowcaster effects; the light around the body is `Aura` in `glsl/generic.glsl` and `CG_AddAuras` in `code/cgame/cg_players.cpp` |
| `tools/ultra/textures/textures.py` | picks HD textures from the Texture Overhaul where there is no PBR |
| `tools/ultra/textures/pbr.py` | uses an AI model to compute normal and roughness maps for textures without PBR |
| `tools/ultra/textures/outcast.py` | makes HD textures with PBR maps for the Outcast maps, with the materials of Academy where the pattern is the same |
| `tools/ultra/textures/looks.py` | how smooth, deep and metallic each Outcast texture is; change the look of a wall or floor here |
| `tools/ultra/textures/shapes.py` | the relief of the Outcast walls and doors where a model took the painted shadows for depth, described by hand |
| `tools/ultra/textures/weapons.py` | brings the original weapon models back in place of the ones from the Ultimate Weapons mod, with sharper textures and PBR maps, and puts in detailed models of the Bryar, the DL-44 and the E-11 (authors and licences at the top of the file) |
| `tools/ultra/textures/gltf.py` | turns a glTF model into the formats of the game (.md3, .glm) |
| `tools/ultra/textures/guns.py` | model work for weapons.py: pistols from the ground turned into the hand, a painted picture for the DC-15S, icons |
| `tools/ultra/textures/upscale.py` | enlarges a picture with an AI model, for outcast.py and weapons.py |
| `tools/ultra/outcast/probes.py` | picks the places where the Outcast maps take their reflections from |
| `tools/ultra/textures/ground.py` | parallax for the leafy ground on Yavin (its height has the wrong scale in the PBR pack) |
| `tools/ultra/launcher` | a small program that starts the game and picks the external monitor |
| `tools/ultra/icon/icon.py` | makes the app icon `ultra.icns` in the sea colours of the menus |
| `tools/ultra/tests` | test scripts and the `M`/`O` keys (`autoexec_sp.cfg`) |
| `tools/ultra/comparison/compare.py` | pictures of the same places in the original and in Ultra, the result is `build/comparison/comparison.html`; `--github` updates the pictures in the README and on the page from `docs/` |

## Building

Once: `brew install cmake ninja ffmpeg`

```sh
tools/ultra/build.sh                    # the game and the renderers, into build/
python3 tools/ultra/menu/gen.py         # menus, only after a change to gen.py
python3 tools/ultra/outcast/build_pack.py  # the Outcast campaign, once; needs Jedi Outcast from Steam, for another folder set OUTCAST_DIR=/path
python3 tools/ultra/water/water.py      # water, only after a change to water.py
python3 tools/ultra/lava/lava.py        # lava, only after a change to lava.py; pip install pillow numpy
python3 tools/ultra/sparks/sparks.py    # sparks, only after a change to sparks.py
python3 tools/ultra/effects/effects.py  # Force powers and the bowcaster, only after a change to effects.py; pip install pillow numpy
python3 tools/ultra/textures/textures.py ~/Downloads/JKA_Tex_Overhaul_0.3.pk3.zip  # HD textures, once; pip install pillow numpy
python3 tools/ultra/textures/pbr.py     # maps for textures without PBR, after textures.py, about 5 min; pip install torch torchvision spandrel packaging
python3 tools/ultra/outcast/probes.py   # reflections on the Outcast maps, after build_pack.py, about 2 min
python3 tools/ultra/textures/outcast.py # HD textures for Outcast, after the ones above; the first run takes a few hours, --minutes=60 does a part
python3 tools/ultra/textures/weapons.py # original weapons in HD, after textures.py and build_pack.py, about 20 min the first time
python3 tools/ultra/textures/ground.py  # leafy ground, only after a change to ground.py
```

The menus and the water are made from the game files in `~/Library/Application Support/JAEnhanced-Rend2`. For another folder set `GAME_DIR=/path`.

## Testing

```sh
tools/ultra/test.sh falcon.cfg auto_t1_fatal   # a script, and a save or a map
```

For the Outcast maps add the pack, for example:

```sh
EXTRA_PAKS=build/ultra_outcast tools/ultra/test.sh outcast.cfg kejim_post
tools/ultra/test.sh menu_story.cfg none      # choice of the story and Kyle; menu_outcast.cfg: weapons and sabers
```

The skill tree: `tools/ultra/test.sh skill_tree.cfg jedi_05`, with a save made without the tree, and `tools/ultra/test.sh skill_tree_new_game.cfg none` for the screen before a new game. XP and its bars: `tools/ultra/test.sh skill_xp.cfg auto_artus_topside`. `g_skillTreeDebug 1` prints what each click and skill did, `skilltree print` shows the state, `skilltree points 20` adds points and `skilltree points -5` takes them away, `skilltree xp 500` adds XP, and `ui_skillTreeTest "<skill or button> <0, 1 or 2>"` clicks on the screen. Commands that the game sends to the console wait for the end of the script, so a script opens the screen with `uimenu datapadSkillsMenu`. The other scripts run without the tree, `test.sh` turns it off.

Lips move with the sound of the voice, so they stand still while the game window is in the background and muted.

Tests run on a separate profile in `build/test`, so it does not touch your saves or settings. The script has to end with `quit`.

## Installing and going back

```sh
tools/ultra/install.sh
```

This updates the existing app `/Applications/Jedi Academy Ultra.app`. It changes nothing while the game is running.
It also sets the app's name, icon and version, and takes the test copies and backups in `build/` off the list of apps that Raycast and Spotlight show.
It does not create the app from scratch: on a new Mac, copy the app over together with the game folder.

The previous version goes to `build/backups/<date>`. To go back, move the app from there to `/Applications`, and the `zZz_ultra_*.pk3` files to `jaenhanced` in the game folder.

## Rules

- Game files, other people's mods, saves and `.pk3` packs stay out of the repo.
- To get news from JAEnhanced: `git fetch upstream`.
