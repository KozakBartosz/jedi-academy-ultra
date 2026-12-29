# Jedi Academy Ultra

Single player Jedi Academy for Apple Silicon Macs, a fork of JAEnhanced (base commit `c94fd795`). Our work is on the `ultra` branch.
Read `ULTRA.md` before building, testing, installing or changing a setting: it lists the scripts, the features and their cvars.

## Language

- Write everything in the repo in English: code, comments, documents, web pages, script output, file, variable and option names, screenshot names, commit messages.
- Reply to the owner in short, plain Polish, describing what changes in the game rather than in the code.
- Use simple, natural English. A comment gives the reason, the unit or the trap that the code itself does not show.
- Leave comments and names from JAEnhanced and OpenJK as they are, so upstream merges stay easy.
- Game-facing names keep their spelling everywhere, because the game looks them up: cvars, commands, maps, saves, `zZz_ultra_*.pk3`, `autoexec_sp.cfg`.

## Working here

- The repo is public. It holds code and scripts only; game files, other people's mods, saves and `.pk3` files stay out.
- Several agents share this folder. Treat uncommitted changes you did not make as someone else's work, and commit your own files by name.
- Commit, push and install when the owner asks for it.
- The owner may be playing. Run `pgrep -x ja_enhanced.arm64` before a test or an install, and wait while it finds a game.
- A game started straight from an agent's shell can die with the agent's session. Start one for the owner with `open`.

## Combat

Defence rewards timing. A perfect block should look effortless, a normal one should look like work, and holding the button should tire the character.

**What the owner settled on.** Keep these unless asked to change them:
- Perfect block: just before the shot lands the blade makes a short move to meet it, without a swing. It then returns to the base guard pose, or goes straight to the next shot. The shot flies back at the shooter with a flash and a loud sound.
- Normal block: a swing picked from a pool of animations, all different within five blocks, and the shot leaves in a random direction. Clips that throw an arm high up were rejected.
- Held block against shots: starts at 100% and falls to the Saber Defense value as the character tires. Blocks against sabers have their own, separate chance.
- Force economy: imperfect blocks of shots and time on a wall cost Force, perfect blocks and dodges give some back. A wall run has to stay cheaper than a Force jump.
- A quick click blocks without showing the guard pose. A click that blocked nothing delays the next perfect block, so mashing the button does not pay.
- While the saber is in hand, a shot either hurts the player or is deflected. It passes through only during rolls, flips and wall runs.
- Roll: a tap of crouch, keeps the momentum, no slide pose may show before it. It must never feel locked: the keys steer it and take over before the animation ends. The middle is fully safe, the start and end 50%.
- Crouch in the air: only a quick click dashes. Held through the landing it slides, released around the landing it rolls.
- Slide: hold crouch. Clear boost at the start, little steering, short on flat ground with a clear end, long only downhill.
- Wall run: short delay in the air and a short reach, so it never starts by accident. The camera stays on its shoulder.
- Special attack, off-hand pistol and kick have their own keys. Saber throw is a Force power.

**Rules for the code:**
- New moves and blocking are for the player only (`s.number == 0`). Enemies keep their original behaviour.
- Old saves must load: keep `playerState_t` and the size of the animation table unchanged. Put new state in our own structures, such as `playerAction` in `wp_saber.cpp`.
- Give every new feature a cvar with a value that brings back the original behaviour. Settings for players also get a row in `tools/ultra/menu/gen.py`.
- The defaults were tuned by playing. Change a number only when that is the task.

**Where it is:** blocking, throw and dash in `code/game/wp_saber.cpp`, reflected shots in `g_missile.cpp`, wall running in `bg_wallmove.cpp`, slide and roll in `bg_crouchslide.cpp`, guard poses and arms in `code/cgame/cg_players.cpp`.

**Testing:**
- `g_saberBlockDebug 1`, `g_wallRunDebug 1` and `g_slideDebug 1` print what happened and why. Check the log together with the screenshots.
- In a test script write `set name value` for cvars. The test profile remembers saved ones, so set every value the test depends on.
- Use a few enemies at a time. More than about 30 different enemy types in one session throws the game back to the menu.
- Look at a new pose while standing, walking in each direction and turning, with one saber, two sabers and a staff.
