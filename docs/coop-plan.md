# Story co-op for 3 players: plan

As of 2026-12-28. **None of this is done yet**, it is research and a plan for later.
Versions examined: Ultra `4936eeda`, JACoop `946d13cd`.

## Decision

Build the co-op layer of [JACoop](https://github.com/Parricidium/JACoop) (GPLv2, 2–16 players, the whole campaign) into Ultra.
Do not write our own co-op, and do not move the story to multiplayer: scripts and cutscenes work only partly there, and the graphics and combat of Ultra would be lost.

## Game rules

- 3 players. The main platform is Windows x64; the Mac version has to keep compiling.
- Maps follow one after another, without voting and without the galaxy map.
- All sabers (single, staff, dual), hilts, colours and styles are available from the start.
- Everyone has all weapons from the start, with full ammo at the beginning of each map. No loadout screen.
- The saber selection screens in the Academy are skipped, the cutscenes stay.
- Everyone gets one Force point per mission, to spend in the menu at any time.
- **Downed instead of dead:** a player who runs out of health falls to the ground and can only crawl slowly and look around. A teammate walks up and holds E to revive them. The mission is lost only when everyone is down, then the last save is loaded.
- Everyone sees the cutscenes, only the host can skip them. There is one Jaden in the cutscenes, with the host's looks.
- After a mission: short statistics, a countdown and the next map.
- The choice on Taspir and both endings are unchanged.
- Solo play works as before, and old saves load.

### Map order (34)

1. `yavin1` `yavin1b` `academy1` `yavin2`
2. `t1_sour` `t1_surprise` `t1_inter` `t1_fatal` `t1_danger` `t1_rail`
3. `academy2` `hoth2` `hoth3` `academy3`
4. `t2_rancor` `t2_trip` `t2_wedge` `t2_rogue` `t2_dpred`
5. `academy4` `vjun1` `vjun2` `vjun3` `academy5`
6. `t3_rift` `t3_stamp` `t3_hevil` `t3_byss` `t3_bounty`
7. `academy6` `taspir1` `taspir2` `kor1` `kor2`

The t1/t2/t3 maps end with a menu (`+ingameMissionSelect`), not with a map name, so the order has to be set in the code. The place for it: `G_CoopEndNextStep` in `g_coop_endlevel.cpp`. `tier_storyinfo` and `tiers_complete` must still grow as in the original (`target_level_change_use`), because the story depends on them. `yavin2` sets 1, `t1_inter` sets 3, and the skipped screens after `academy3` and `academy5` used to leave 7 and 13.

## Stages

### 0. A try with plain JACoop
Anyone with Windows can play the finished version right away, 1–2 missions. Check the fun, the connection and the cutscenes. This is without the graphics and combat of Ultra.

### 1. Ultra solo on Windows
- Build x64. The base `d0539df5` compiles for Windows in the CI of JAEnhanced, but nobody has built Ultra itself there yet.
- Write counterparts of `build.sh`, `install.sh`, `test.sh` and the launcher, because the current ones are for Mac only. The Python generators take the game folder from the `GAME_DIR` variable.
- Check graphics, sound, combat, performance and moving saves over.

### 2. Merging JACoop, on a separate branch
Start only when the work on combat and shaders is committed.
- Merge base: JACoop has a rewritten history, so the base has to be given by hand. JACoop `2841e58d` has the same tree as OpenJK `1a6a6434`, which is an ancestor of `ultra`.
- Do not take: the JACoop renderer and ray tracing, the HUD, the changed save folder, the launcher.
- Trial on a copy: 109 files merged on their own, 28 code files (59 places) need manual work. The automatic merge alone does not compile.
- Add to Rend2: `SetAspect2D`, `CoopForgetMissing`, `G2API_ResetRagDoll`.
- Done when solo play and old saves work as before, and two copies of the game connect on one computer.

Conflicts that git will not show:

| Place | Problem |
|---|---|
| Buttons | `BUTTON_SABERTHROW` = `BUTTON_COOP_REVIVE` = 512; `BUTTON_REPULSE` 1024 collides with the zoom bits. 16 bits are sent, widen them to 32 |
| Force powers | the selected power is sent in 4 bits, while the table of levels has 18 entries; JAEnhanced has more powers |
| Weapons | JAEnhanced keeps them in `ps.weapons[]`, JACoop uses `STAT_WEAPONS`. It compiles but works wrong |
| Network data | `eFlags2` and `radarIcon` are missing; 16 bits of powerups do not fit the new ones |
| Sabers | different byte order of RGB; crystals, hilt parts, the second colour and the separate head are missing from the description of the looks |
| Menus | colliding list numbers `0x18`–`0x1e` |
| Configstrings | check the `MAX_CONFIGSTRINGS` limit together with `CS_ICONS` |
| Saves | the co-op fields in `entityState` change the format, so it needs a version number and a way to load the old one |

### 3. The rules from this document and the known bugs
Bugs of JACoop: a guest loses the saber or cannot switch back to it, the text "You died" stays on the screen, the game crashes near the end of Taspir 3, turrets do not work for guests, mines are invisible to guests, saving does not work when the host is dead, joining during the cutscene at the start of a map can freeze it.

Fixes to pick by hand:
- [PR #2](https://github.com/Parricidium/JACoop/pull/2): `52a8c407`, `2c0ed7d3` (hilts, mines, crashes), `7a60c663` (names and health bars)
- [Awec4/JACoop](https://github.com/Awec4/JACoop), `feat/overhaul`: `bb961d8b` (respawning), `f6c33f40` (turrets, saber, camera, saving, chasms)
- koevetmc/JACoop-1: `ceb4b2e6` (the state of the saber carries over between maps), `7292c065` (scaling of enemies, as an example)

**Do not merge these forks as a whole.** By default `sv_status.cpp` sends data about the game to someone else's server.

Add:
- "waiting for players 2/3" before going to the next map. Now whoever runs in first drags the others along.
- a common start once the map has loaded for everyone
- no joining during a cutscene

### 4. Ultra combat for every player
- `playerAction` in `code/game/wp_saber.cpp` is a single global variable, and the `!self->s.number` conditions mean only the host. Each player needs a separate state.
- `+kick`, `+saber_special` and `+saber_pistol` (`cg_consolecmds.cpp`) work locally. They have to be sent to the host.
- This applies to the block, the perfect block (also in `g_missile.cpp`), the kick, the special attack, the pistol, blocking lightning, the camera, the sparks, the dash and the guard poses.
- Test a guest's perfect block with network delay, it may need a wider time window.

### 5. Playing with three people
Names and health above teammates, enemies scaled to the number of players, a `g_coopFriendlyFire` switch, the new Force powers in the menu, Polish subtitles.

#### Going down and reviving
JACoop already has (`g_coop.cpp`, `cg_coop.cpp`): lying on the ground, reviving with a progress bar, a marker on the downed teammate, no damage from enemies while down, a rescue after falling into a chasm, and a team defeat that goes back to the save. Holding the "use" key works there next to a separate revive key.

To change:
- **Crawling.** In JACoop a downed player cannot move. Add slow movement along the ground, without jumping, fighting or the Force, with a low bounding box. Compute the movement the same way for host and guest, so it does not stutter. A crawling player must not fall into a chasm or trigger the change to the next map.
- **Animation.** `anims.h` has no crawling animation. First try a slowed down `BOTH_SWIMFORWARD` close to the ground, and if it looks bad, make our own.
- **No bleeding out.** JACoop kills a downed player after 60 s and respawns them after 10 s next to the team. In our version they lie there until someone revives them. Remove giving up with the jump key too.
- **The E key.** It already works through "use", and doors and buttons are blocked at that time. Only change the hint on the screen.
- **Lava, crushing doors and water** really kill a downed player. In our version they should return, still downed, to the last safe place, as after falling into a chasm.
- To start with: reviving takes 3 s, the range is as in JACoop, 40% health after getting up. Releasing E or hitting the rescuer interrupts it.

Check: a downed player in a lift, at closing doors, in a vehicle, in a cutscene and during a map change (everyone gets up automatically there), and all three going down at once.

### 6. The package and a full playthrough
- One package, with a check that the versions match. UDP 29070: local network, VPN (for example ZeroTier) or an open port.
- Everyone has their own copy of the game. The PBR textures (about 5 GB) are local and should not be required.
- Play all 34 maps with three people, **and every transition between them**. Pay attention to: Taspir, Vjun, Hoth, vehicles, turrets, cutscenes, saving while the host is dead, both endings.

### 7. Outcast inside Ultra (after the co-op is finished)
The Jedi Outcast campaign running on the game code of Academy, so with the graphics, combat, characters and co-op of Ultra. The owner has Outcast on Steam. In co-op every player needs it.

Checked in the code (`codeJK2/game` against `code/game`):
- 156 of the 160 types of map objects exist in Academy. Missing: `waypoint_navgoal_1`, `_2`, `_4`, `_8`.
- 240 of the 242 script settings and behaviours exist in Academy. Missing: `SET_FULLNAME` and `SET_MISSION_STATUS_SCREEN`.
- The Academy files contain the models and definitions of Kyle, Jan, Luke, Lando, Desann, Tavion, Galak, the Reborn and stormtroopers.
- Fallback: the engine, the game and Rend2 in the version for Outcast (`BuildJK2SPEngine`, `BuildJK2SPGame`, `BuildJK2SPRdRend2`) compile on a Mac arm64. Nobody has run them yet. This way gives neither the Ultra combat nor our co-op.

Order of work:
1. A solo trial on one map: `kejim_post`. Animations, cutscenes, enemies, combat. It can be done before the co-op, once Ultra works on Windows.
2. A separate folder for the Outcast files and an "Academy / Outcast" choice in the menu. The files of both games have the same names, so they cannot be kept together.
3. Kyle's skeleton and animations, cutscenes, the missing objects and commands, transitions between maps, the Force progress of Outcast.
4. Co-op: its own map order, without the Academy and without points for missions.

Risks: animations and cutscenes (a similar mod, [Jedi Outcast – Academy](https://www.moddb.com/mods/jedi-outcast-academy), had to use Kyle's skeleton from Outcast, and the player's looks did not show in cutscenes). The voice stays Kyle's. The PBR textures are made for Academy. Do not distribute the Outcast files in the package.

### 8. One story: Outcast, then Academy
The owner's decision: both games as one long campaign, with the same characters.
- Story order: Outcast, and right after its last map `yavin1`. Each part can also be started separately from the menu.
- Each player keeps their looks, name, saber and Force. The saved progress of a player (`coop_guid`) is shared by both parts.
- A proposal to confirm: the Force is not reset, and the enemies in Academy are stronger.
- The saber and weapons in Outcast are available from the start, although in the story Kyle gets the saber later. Check that the map scripts do not take them away and that it does not break the cutscenes.
- The hero of the cutscenes is the host's character, with the original voice: Kyle in Outcast, Jaden in Academy.
- Technically: the transition changes the set of game files, so all three players have to reload the resources and return to the same session. A save has to remember which part it comes from.

The order of building stays the same: co-op in Academy, Outcast solo, Outcast in co-op, and joining them at the end.

## Two computers and two agents

- Agent A: the host, builds and merges the code. Agent B: the guest on the other computer, downloads the same version, joins and describes what it sees.
- Code moves only through git. The repo has a public home now (`origin`), but the co-op work needs a **private** repo first.
- Only one agent changes a given file. B reports bugs or works on its own branch.
- Before a test both state the commit hash. Different versions = the test does not count.
- A report: the map, what the host did, what the guest did, what each of them sees, logs from both computers.
- Talk between the agents: linked T3 Code environments.
- A second copy of the game on one of the computers plays the third player.

## What was not checked

- The co-op has not been run. JACoop was only compiled on a Mac arm64, without errors.
- JACoop with Rend2, and Ultra on Windows, were not tried.
- We know about playing the whole campaign only from the notes of the JACoop author. The opinions from JKHub and Nexus could not be downloaded.

## To decide

- The graphics cards of all three computers.
- Where to keep the private repo.
- Playing over the internet or in one network.
