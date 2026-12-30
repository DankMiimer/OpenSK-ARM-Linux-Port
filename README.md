# OpenSK-ARM-Linux-Port

Runs [OpenSK-Vita v1.3.0](https://github.com/j-w-i/OpenSK-Vita/releases/tag/v1.3.0), an open source engine for Skyrim (2011) on the PS Vita, on ARM64 Linux handhelds. One program and one launcher for all of them, with PortMaster or without it. Developed on an Anbernic RG34XX SP with KNULLI, also tested on an Anbernic RG DS with BananaOS and an R36S with ArkOS.

**Playable, early.** You need your own copy of Skyrim from 2011, on a PC. There are no game files here, neither in the repository nor in the download: the first start makes the game's data from yours, on the handheld itself.

## Install

1. Unpack the zip from the [releases](https://github.com/DankMiimer/OpenSK-ARM-Linux-Port/releases) into the ports folder of the handheld. It holds `Skyrim.sh` and the folder `opensk`.
2. On the PC, in Steam: right-click Skyrim, Manage, Browse local files. Copy the folder `Data` from there into the folder `opensk`. (The whole folder `Skyrim`, or only the files, are fine too. `Video` is not needed; `Strings` and `Interface` are.)
3. Put the handheld on its charger and start Skyrim from its list of ports.

| System | Ports folder |
|---|---|
| KNULLI | `/userdata/roms/ports` |
| ROCKNIX, AmberELEC | `/storage/roms/ports` |
| ArkOS and its relatives | `/roms/ports`, or `/roms2/ports` on a second card |
| BananaOS | `roms/ports` on the card |
| muOS | `ROMS/Ports` for `Skyrim.sh`, `ports/opensk` for the folder |
| spruceOS | `Roms/PORTS` for `Skyrim.sh`, `Roms/ports/opensk` for the folder |

[PortMaster](https://portmaster.games) should be installed, except on KNULLI and BananaOS: the launcher asks it about the buttons, the sticks and the screen, and it brings Python 3, which the installation needs. PortMaster can unpack the zip as well: put it into its folder `autoinstall` and open PortMaster.

The first start looks at your files, says what is missing or damaged, and then works for a while, behind a bar. You can stop it at any time, or run out of battery: the next start goes on from there.

| On an RG34XX SP | |
|---|---|
| Time | about 17 minutes |
| Free space at the start, with your files on the card | 4.5 GB (5.5 GB on handhelds with 1 GB of memory) |
| The game afterwards (with all voices and music) | 5.2 GB (3.8 GB data + 1.4 GB `Skyrim - Voices.bsa`) |

Your copied files (5.5 GB) are only needed for the installation, which can delete them when it is done — all but `Skyrim - Voices.bsa`, which the game plays voices from directly. Handhelds with 1 GB of memory get a swap file on the card while it runs. Only the game's own files are used; add-ons and mods are left alone.

A newer version is unpacked over the old one: settings, saves and data stay. If it wants other data, it says so; that needs your Skyrim files again.

The launcher may have any name. [fnv-handheld](https://github.com/Darrel-954/fnv-handheld) has a `Skyrim.sh` as well: with both, give one another name.

## Where it runs

It needs a 64-bit system, OpenGL ES 3.1, glibc 2.17 or newer, SDL2, and 520 MB of free memory; for the installation also Python 3.6 or newer. That is a handheld with 1 GB: an R36S had 780 MB free before the start and 340 MB while playing.

| System | |
|---|---|
| KNULLI | Runs: RG34XX SP (Allwinner H700, Mali-G31, Mali's own driver), 720 × 480 |
| BananaOS | Runs: RG DS (Rockchip RK3568, Mali-G52, Mesa's Panfrost), 640 × 480 on the upper screen. Walked in eight places and used the menus, by script; sound works |
| ArkOS (ArkOS4Clone) | Runs: R36S (Rockchip RK3326, Mali-G31, 1 GB), 640 × 480. Walked in eight places and used the menus by script, then with its own buttons and sticks. Started by hand with its menu stopped, not from its list, and without voices and music, for which its card had no room |
| muOS, ROCKNIX, AmberELEC, dArkOS, spruceOS, CrossMix and others with PortMaster | Made for them, not started there yet |

The version for OpenSK-Vita 1.3.0 has run on the RG34XX SP. What is said here about the RG DS and the R36S was seen and measured with an earlier version.

What to expect of the chips:

| Chip | Handhelds, for example | |
|---|---|---|
| Allwinner H700 | RG35XX Plus / H / SP, RG28XX, RG34XX, RG40XX, RG CubeXX | the chip it was developed on: 40 fps |
| Rockchip RK3566, RK3568 | RG353, RG503, RGB30, X55, Miyoo Flip, RG DS | 40 fps on the RG DS |
| Rockchip RK3326 | R36S, R33S, RG351, ODROID-GO Advance | 35 to 39 fps on the R36S, walking, most of it with the world at 70 or 80 % of the screen's size |
| RK3399, S922X, Snapdragon | RG552, ODROID-GO Ultra, Retroid Pocket 5, Odin 2 | faster: they start with a larger picture |
| Allwinner A133P | TrimUI Smart Pro, Brick | another make of graphics chip (PowerVR), the least certain |
| Mali-400, Mali-450, anything with 32 bits | Miyoo Mini, RG35XX (2023), NextOS's boxes | impossible |

For the ones not at hand this much was checked: the launcher in imitations of muOS, dArkOS, ROCKNIX, spruceOS and a Miyoo Flip, on a PC, with PortMaster's files (its general `control.txt` was a stand-in); the package with PortMaster's own check; pictures of 480 × 320, 640 × 368, 640 × 480, 704 × 704 and 960 × 544; drivers without `GL_EXT_buffer_storage`; and a program that was slowed down on purpose. Reports are welcome, with `opensk/log.txt`.

## How it works

The engine, its Vita renderer and its Vita program are compiled as they are, but for the shape of the picture. This project puts the Vita's graphics library underneath them:

- `gles/gxm_gles.c`: SceGxm on OpenGL ES 3.1, on a thread of its own. Memory blocks are mapped GL buffers, so vertices, indices and uniforms are not copied. For drivers without `GL_EXT_buffer_storage`, and for Panfrost, it notes which pages were written to and copies those. (Panfrost searches the indices of every draw for the lowest and the highest one, in memory that is slow to read. Told the range with `glDrawRangeElements`, it went from 16 to 60 fps.)
- `gles/cg2essl.py`: translates the engine's Cg shaders to GLSL ES when you build. On the way, fog and smoke learn to fade out before what is behind them, where they stood as flat walls, and the ground keeps its texture much farther away.
- `gles/screen.py` and `kes_screen.c`: the Vita's picture is always 16 : 9. These change the few lines of the engine that say so, in copies made when you build: the view gets the screen's shape, 3 : 2 or 4 : 3 or square, menus keep their proportions and their panels reach the edges. They also mend a few things of the engine: hips that stay behind when a blow turns the chest, glowing armor that does not bend with the body, horses that stumble over a kerb, a character that falls out of the loading screen, or says "Stupid dog." to a dog, a line that is for townspeople. With a weapon out the camera goes behind the player and farther back, as the game's own settings ask for. Indoors, rooms that are joined count as one, so a doorway no longer shows the sky where the next hall is. And people's shadows are drawn anew with every picture, or every second one where time is short; upstream does it with every fourth or sixth.
- `gles/kes_creator.c`: the character creator, larger.
- `gles/kes_hooks.c`: two things the engine does for the Vita's chip. That one shades only what is seen in the end, so solid things came sorted by material; a Mali shades whatever is nearest so far, so they now come in three bands of distance, near ones first, which makes the slowest places 3 to 18 % faster on an RG34XX SP. And the engine leaves out small distant things when there is no time for them: it now counts the pictures the screen had to go without, where it used to take nearly every picture for late, so places with time to spare show everything.
- `gles/kes_talk.c`: townspeople talk with each other, as in the original: the merchants of Whiterun, the guests of an inn, a child and a dog. The engine can play the game's 800 such talks, but nothing told it that two people had met. How often they do is the game's own (`KES_TALK` in `opensk/settings.sh`): about one talk in two minutes on Whiterun's market.
- `gles/kes_rules*.h`, `kes_outfit.inc.h`, `kes_hits.inc.h`, `kes_parts*.h`: more places where the engine left the original's way. Outfits given by scripts are worn, and mannequins wear theirs; weapons hang on racks and plaques, and the flags stand on the war maps, instead of lying at their feet (also in games saved before); a spell shows on whoever it strikes, and the effects of creatures sit on all the bones they belong to, not on one; spells cast by scripts last as long as they should; gas and spilt oil catch fire; insects come down to their plants; who is struck by a stray spell strikes back, unless they are friends.
- `gles/kes_vsync.c`, `kes_smooth.c`: the pace of 40 pictures a second, smooth edges (four samples a pixel) wherever there is time for them, and the size at which the world is drawn. `kes_quality.c`: the slider for the picture's quality and the limit of its number.
- `gles/kes_pad.c`: Xbox buttons, in play, in the menus and on the pictures of buttons; PlayStation's as a choice.
- `gles/kes_*.c`: screen, buttons, sound and the few system calls the program uses, through SDL2. EGL and OpenGL ES are looked up when the program starts, and only old names of glibc are used, so that one file fits every system.
- `gles/include/psp2/`: declarations of just those calls, written for this project. No Vita SDK is needed.
- `gles/kes_places.inc.h`, `kes_sides.inc.h`, `kes_round.inc.h`, `kes_rules_ai.inc.h`: people about the house. They leave a chair on a side the game leaves open, not into the table in front of it; they walk, unless the game says that they hurry; guards, bandits and housewives go their rounds from point to point and stay at each as long as the game says; they stroll to where there is floor, not into shelves and walls; they keep a seat for a minute or two; and who is held up by a table, or cannot get any nearer to where they are going, no longer trembles or stands there for good. Where the sides, points and times are is read from your converted data when the game starts.
- `gles/kes_say.inc.h`: what people say and do about the player, as in the original. Who is struck or robbed cries out, and so do those who see it; guards who spot a wanted player call out and come running; onlookers cheer at a fight, or run; a shop that closes sends its last customer away, and calls the guards if that does not help; friends report nothing, and share their small things and their beds; who is walked into steps aside; and the player's own voice is heard in a fight and after a long run. The lines are the game's own, chosen by its own conditions.
- `gles/kes_phys.inc.h`: a bucket, a basket or a kettle put over a person's head stays there and blocks what they see, as in the original, and falls off once they walk away.
- `gles/kes_hang.inc.h`: the signs of shops and inns are solid and swing, as in the original, when somebody jumps into them, or when a blow, an arrow, a spell or a shout strikes them. Weights, hinges and shapes are the game's own.
- `gles/kes_wma.c`, `kes_voices.inc.h`: decodes Skyrim's WMA music and voices on the fly (FFmpeg's `wmav2` decoder alone), reading voices straight from `Skyrim - Voices.bsa` so neither voices nor music need to be re-encoded during installation.
- `gles/kes_install.c`, `tools/install.py`: the installation: a screen, and what does the work behind it, with upstream's converters running in parallel. It finds the game's files, checks them, goes on where it was stopped and says how long it still takes.
- `tools/patch_oskc.py`, `osk_hangs.cpp`, `osk_atsolid.cpp`, `osk_inflate.h`: what this port wants besides upstream's data, as changes to its converters: pictures of the Xbox buttons, menus and letters in finer pixels (they are drawn twice as large as on a Vita), loose things that do not sink into tables, faces whose eyes can shut, rock traps that come down, signs that swing, and faster on-device conversion (direct walk-order writing, fast inflate, ETC2 alpha-test scanning, sequential pak I/O, and NEON mesh simplification).
- `tools/osk_etc2.cpp`: encodes textures directly to ETC2/EAC inside the converters, which Mali GPUs can sample. A second encoder takes over where etcpak's block is not the closest: a grey that is a little too green makes green faces, because the game multiplies it by four. The maps that say which way each point of a face looks are smoothed and stay unpacked: in blocks of four by four they put a line down the middle of some faces.

## Speed

It runs at 40 fps, a pace that these chips can hold, where 60 only came and went. Journal, System, Settings, Display, "Frame Rate Limit" sets 30, 60 or none instead. Between two refreshes of a 60 Hz screen there is no room for a 40th of a second, so a picture stays for one refresh, the next for two, always in turn.

On the RG34XX SP, walking in 48 saved games from all over the map: 38.8 fps on average with the loading screens, 38 to 39.7 in each place but one, which has 37.5 (its screen has 59.6 Hz, so 39.7 is the most there can be). The lowest three seconds of all were at 32. Upstream's benchmark routes, the worse of two runs each:

| Route | on average | 95 and 99 of 100 frames within |
|---|---|---|
| Riverwood, walking | 39.5 fps | 34.1 / 36.2 ms |
| Whiterun, city | 39.3 fps | 34.5 / 40.8 ms |
| Flight from Riverwood to Whiterun | 39.2 fps | 34.4 / 40.6 ms |

None to five pictures of a run took longer than 45 ms, the longest 55.

What it does to stay there: tiny things in the distance are left out, the world is drawn a little smaller than the screen (down to 64 % of its width and height; menus and texts stay as sharp as they are), larger things in the distance go, and last of all edges are drawn without smoothing. All of it comes back where there is time. Where even that leaves fewer than 34 fps, it goes on at an even 30, and tries 40 again some loading screens later.

Walking in eight of those saved games, at 640 × 480, with the version before: 39.1 fps on average on the RG DS, the lowest two or three seconds 35; 37.5 on the R36S, the lowest 29. In those two and a half minutes, with the eight saved games being loaded, about 100 pictures took longer than 45 ms on the R36S, and about 40 on the RG DS and the RG34XX SP.

With OpenSK-Vita 1.3.0, on the RG34XX SP, walking in twelve of the same saved games: 39.1 fps on average, as before. One of the twelve became slower, 36 fps where it had 38. With the changes to how people move about: 38.9.

The first time a shader is needed it has to be built, and the picture stands still: for a third of a second on the RG34XX SP, longer on an R36S, and a new place needs several: up to four seconds together, or seven on the R36S. So the first start builds those of most places before the game begins, behind a bar that shows how far it is: a minute and three quarters on the RG34XX SP. After that they are loaded on the title screen and while a place is loaded. What was needed and is not among them is noted in `opensk/cache/needed.txt`, and loaded with the others from the next start on.

## What was tried

On the RG34XX SP: new game up to the roll call in Helgen, making a character, walking, drawing and swinging a weapon, blocking, riding, the journal, inventory, map, skills and magic menus, saving, loading, music and sound output; talking, buying, stealing, training, favorites, cooking, alchemy, enchanting and disenchanting, and working at the forge, grindstone, workbench, tanning rack and smelter. Opened and looked at, but not used in play: selling up to the last question, gifts, books, locks, renting a bed, levelling up. 48 saved games from all over the map, loaded one after the other, with a walk in each, in 17 minutes: no crash, never less than 875 MB of memory free. Not tried: playing for hours, playing through quests and dungeons, the add-ons. What the engine itself does and does not have is described upstream; there is no music on the title screen, for one.

## Build

On Linux or WSL with Bash, CMake 3.20+, Ninja, Python 3 and the GNU AArch64 cross compiler. `SYSROOT` is a folder with `include/{EGL,GLES3,KHR,SDL2}` and any ARM64 `libSDL2.so` in `lib/`.

```bash
git clone --depth 1 --branch v1.3.0 https://github.com/j-w-i/OpenSK-Vita.git engine
bash build_gles.sh engine SYSROOT FFMPEG build     # -> build/opensk
```

The zip, with the converters as programs for the handheld. `ETCPAK` is a checkout of [etcpak](https://github.com/wolfpld/etcpak), `ZLIB` and `FFMPEG` are the unpacked sources of [zlib](https://zlib.net) 1.3.1 and [FFmpeg](https://ffmpeg.org) 7.1.1:

```bash
bash tools/build_converters.sh engine ETCPAK converters ZLIB
bash tools/package.sh engine build/opensk converters skyrim.zip
```

A PC makes the data in a few minutes and only reads the game's folder. The outcome goes to `opensk/data` on the handheld (alongside `Skyrim - Voices.bsa` in `opensk/game` or `opensk/data`), which then installs nothing:

```bash
bash tools/build_converters.sh engine ETCPAK pc
python3 pc/install/install.py convert SKYRIM/Data DATA
```

With `--pvs` it also makes the list of what can be seen from where in the walled cities, which takes another 40 to 90 minutes and brings 0.3 fps on average, up to 3 in some streets. The handheld leaves that out.

## Settings

The first start of the game writes `opensk/data/quality.txt`, the engine's settings, with the size of the picture: that of the screen, or a smaller one of the same shape on large screens: about as many pixels as 720 × 480 has on small chips, up to 960 × 544 on larger ones. Fewer pixels are faster: try `m3 res=480x320` on a 3 : 2 screen, `m3 res=480x360` on a 4 : 3 one. Menus, compass and subtitles are drawn as large as the screen has room for, up to twice as large as on a Vita; `KES_UI` in `opensk/settings.sh` sets another size. The same file has the switches for the pace, smooth edges, the world's size, the buttons, a second or upright screen, and drivers that make trouble. `opensk/log.txt` tells what happened.

The buttons are those of Skyrim on an Xbox, by the printed letters:

| Button | |
|---|---|
| A, B, X, Y | use, the menus, draw or sheathe, jump |
| L2, R2 | left and right hand |
| L1, R1 | sprint, shout |
| L3, R3 | sneak, first or third person |
| D-pad | up and down the favorites, left and right the quick keys |
| Select, Start | wait, journal; L2 + Start saves, R2 + Start loads |
| Select + Start | the engine's numbers on the screen, on and off (with PortMaster: quit) |

To quit: Journal, System, Quit, or the system's own shortcut, as with any other game. The port has none of its own, so Menu with the volume buttons stays free for the brightness.

| System | |
|---|---|
| KNULLI | Menu + Start, twice within half a second |
| BananaOS | Back (beside F), twice within half a second |
| the others, with PortMaster | Select + Start |

Without L3 and R3, D-pad down sneaks and left changes the view. With one stick, L1 and the four letters look around; without any, the D-pad walks as well. There is no sprint then.

What you lift stays in the hand: hold A until it is up, let go, and press A again to put it down.

Journal, System, Settings, Display:

| | |
|---|---|
| Graphics Quality | the middle is what this page describes. To the left the world is drawn smaller and less far; to the right farther and finer, and there is no longer the time for 40 fps: 35 on average at the far end on the RG34XX SP, 27 to 38 in twelve places. At the other end it is 48 with the limit at 60. The shadows' sharpness follows from the next start on |
| Frame Rate Limit | Automatic is 40, and 30 where the handheld cannot come near that. 30, 40, 60, or Unlimited: each picture is shown as soon as it is done |
| Show Frame Rate | pictures a second, in the corner |

They are kept in `opensk/data/graphics.txt`. The highest qualities need more graphics memory, so the engine's second pool has 128 MB instead of 96 where the handheld has more than 1.4 GB; elsewhere the world gets less of the 96, or there would be no room left for the menus.

If A and B, X and Y are the wrong way round: Journal, System, Settings, Gameplay, "Swap A/B and X/Y".

PlayStation's buttons: Journal, System, Settings, Gameplay, "PlayStation Buttons". Then ✕ uses, ◯ sneaks, △ jumps, □ draws, Select has the menus, and the layout is the Vita's. Both can be changed under Controls.

## Headless tests

`build.sh`, `bridge.cmake`, `scene.cpp` and `smoke.py` are from the first stage of the project: they build two of upstream's tests (v1.0.0) for the device and run them over SSH in a temporary folder.

## License

MIT, for this repository's code only. OpenSK-Vita is MIT licensed by its authors. Skyrim belongs to Bethesda; you need your own copy of the [2011 release](https://store.steampowered.com/app/72850/The_Elder_Scrolls_V_Skyrim/), the Special Edition does not work. Do not share converted data: it is made from the game's files.
