# OpenSK-ARM-Linux-Port

Play **The Elder Scrolls V: Skyrim (2011)** on ARM64 Linux handhelds, powered by [OpenSK-Vita v1.5.1](https://github.com/j-w-i/OpenSK-Vita/releases/tag/v1.5.1). One download works across KNULLI, BananaOS, ArkOS, muOS, ROCKNIX, AmberELEC, and spruceOS — with or without PortMaster.

> **Early / playable.** No game files are included. You must own a legal PC copy of **Skyrim (2011)** or **Legendary Edition** (**Special Edition / Anniversary Edition does not work**).
>
> - **Get Skyrim (2011) on Steam** *(unlisted from Steam search)*: https://store.steampowered.com/app/72850/The_Elder_Scrolls_V_Skyrim/
> - **Step-by-step visual guide:** [How to find, buy & download the right version on Steam](docs/steam-guide.md)

## Quick Install

1. **Download [`skyrim.zip`](https://github.com/DankMiimer/OpenSK-ARM-Linux-Port/releases/latest/download/skyrim.zip)** from [Releases](https://github.com/DankMiimer/OpenSK-ARM-Linux-Port/releases/latest) (you do **not** need the `ffmpeg` file — that's just license source code). Unpack it (`Skyrim.sh` + `opensk/`) into your handheld's ports folder, or drop `skyrim.zip` directly into PortMaster's `autoinstall/` folder.
2. **Copy your Skyrim (2011) files** from your PC into the `opensk/` folder ([need help finding/buying it on Steam?](docs/steam-guide.md)):
   - In Steam (using [Skyrim 2011 / AppID 72850](https://store.steampowered.com/app/72850/The_Elder_Scrolls_V_Skyrim/)): right-click **The Elder Scrolls V: Skyrim** → **Manage** → **Browse local files** → copy the **`Data`** folder into `opensk/`.
   - `Strings` and `Interface` are required; `Video` holds the logo film before the title (`BGS_Logo.bik`, 2 MB): without it the game starts without the film. Add-ons (including Legendary Edition DLCs) and mods are ignored.
3. **Plug in your charger and launch Skyrim** from your ports list.
   - First launch converts your files once on the handheld (**~20 minutes** on an RG34XX SP, with all voices and music). You can quit or run out of battery anytime — the next launch picks up where it left off.
   - **Space needed:** 5.9 GB for your copied files + **4.6 GB free** while installing (**5.7 GB** on 1 GB handhelds). When done, the installer can delete the leftover copied files, leaving **5.5 GB** total (4.1 GB game data + 1.5 GB `Skyrim - Voices.bsa`).

| System | Ports folder |
|---|---|
| KNULLI | `/userdata/roms/ports` |
| ROCKNIX, AmberELEC | `/storage/roms/ports` |
| ArkOS & relatives | `/roms/ports` (or `/roms2/ports` on a second card) |
| BananaOS | `roms/ports` |
| muOS | `ROMS/Ports` for `Skyrim.sh`, `ports/opensk` for `opensk/` |
| spruceOS | `Roms/PORTS` for `Skyrim.sh`, `Roms/ports/opensk` for `opensk/` |

*Need [PortMaster](https://portmaster.games)?* Not required on KNULLI or BananaOS; recommended on other systems so the launcher gets your controls, screen size, and Python 3. To update later, just unpack a newer `skyrim.zip` over the old one — saves, settings, and data are kept. **From 1.5.1 that is all. Coming from 1.4 or older, 1.5 needs new game data.** The first start offers to make it: that needs your Skyrim files in the folder again and takes up to as long as the first time. With the old data the game still starts and your saves load, but what is new in 1.5 is missing and parts may not work. Data you made on a PC is never touched: [make it anew](#converting-data-on-a-pc-instead-of-a-handheld) there and copy it over the old. Your saves work with both.

## Controls & In-Game Settings

Xbox layout is used by default (swap A/B & X/Y or switch to PlayStation prompts under **Journal → System → Settings → Gameplay**).

| Input | Action |
|---|---|
| **A / B / X / Y** | Use (hold to lift an item, tap again to drop) / Menus / Draw or sheathe / Jump |
| **L2 / R2** | Left hand / Right hand |
| **L1 / R1** | Sprint / Shout |
| **L3 / R3** | Sneak / First or third person |
| **D-pad** | Favorites (up/down) / Quick keys (left/right) |
| **Select / Start** | Wait / Journal (`L2 + Start` quick save, `R2 + Start` quick load) |
| **Quit** | **Journal → System → Quit**, or your OS shortcut: KNULLI `Menu + Start` (×2), BananaOS `Back` (×2), PortMaster and ArkOS / dArkOS `Select + Start` |

Under **Journal → System → Settings → Performance**, you can tune the **Graphics Quality** slider, pick a **Frame Rate Limit** (`Automatic`, `30`, `40`, `60`, or `Unlimited`), and toggle the **FPS Counter**. Favorites and Wait can be put on other buttons like the rest, under **Journal → System → Controls**.

## Supported Handhelds

Requires 64-bit ARM Linux, OpenGL ES 3.1, glibc 2.17+, SDL2, 1 GB+ RAM, and Python 3.6+ for installation. 512 MB is enough to play with compressed swap (zram), which most firmwares have on, but slower; converting the data on such a handheld has not been tried.

| Chip | Example handhelds | Status / Expected speed |
|---|---|---|
| **Allwinner H700** | RG34XX SP, RG35XX Plus/H/SP, RG28XX, RG40XX, RG CubeXX | **Tested (KNULLI)** — ~40 fps, or 56–60 with the limit `60` and a softer picture |
| **Rockchip RK3566 / RK3568** | RG DS, RG353, RG503, RGB30, X55, Miyoo Flip | **Tested (BananaOS, RG DS)** — ~40 fps; with the limit `60` 40 in towns, 45–60 elsewhere |
| **Rockchip RK3326** | R36S, R33S, RG351, ODROID-GO Advance | **Tested (dArkOS4Clone, R36S with 1 GB and with 512 MB)** — set the limit `30`. 1 GB: 28–30 everywhere. 512 MB: 24 on average, 16–17 in the heaviest places |
| **RK3399, S922X, Snapdragon** | RG552, Retroid Pocket 5, Odin 2 | Should be faster: up to 60 fps and the screen's own resolution — untested |
| **Allwinner A133P** | TrimUI Smart Pro, Brick | PowerVR GPU — untested |
| **Mali-400 / Mali-450 / 32-bit** | Miyoo Mini, RG35XX (2023), NextOS | Not supported |

## Testing & Bug Reports

Trying it on another handheld or firmware? Reports are hugely helpful — open a **[Device Compatibility Report or Bug Report](https://github.com/DankMiimer/OpenSK-ARM-Linux-Port/issues/new/choose)** and attach **`opensk/log.txt`** (it automatically logs your device, OS, processor, graphics chip, resolution, and RAM).

---

## More Information

<details>
<summary><strong>Performance, benchmarks &amp; what has been tested</strong></summary>

### Frame rate &amp; pacing
The port does not go by device names: it measures how long the graphics chip, the drawing and the game itself take, and uses what is left.

| Part | What it adapts to |
|---|---|
| **Frame rate** (`60`) | A steady 60: every part of a picture has a budget, and what does not fit is given up *before* pictures come late: first the world's resolution down to 70%, then simpler shapes and small distant things, then the resolution down to half, smooth edges last. HUD and text stay sharp. Comes back where there is room. Where even that is not enough there are an even 40 until it is |
| **Frame rate** (`Automatic`) | 40 fps (smooth pacing on 60 Hz screens via alternating 1- and 2-refresh frames). 60 fps where all of it fits with nothing left out, an even 30 fps where 40 is out of reach, and back again by itself |
| **World resolution** | From 64% of the picture up to the screen's own resolution on 720p, 1080p and square screens, as far as the chip has time. HUD and text are never drawn smaller |
| **Detail** | Small and distant things are left out where time is short |
| **Picture shape** | 3:2, 4:3, 1:1, 5:3 and 16:9, also on panels that stand upright. Chosen on the first start, and anew when the card moves to another handheld (unless you changed `data/quality.txt`) |
| **RAM** | 128 MB graphics pool with 2 GB, 192 MB with 3 GB or more, where more meshes and textures stay loaded. With 1 GB and less (72 and 40 MB) nothing of the graphics is kept twice: a texture's memory goes back to the system once the graphics driver has it. With 512 MB fewer textures stay loaded, and shadows are coarser |

Resolutions above the engine's own were tried on a PC so far, not on a fast handheld: reports are welcome.

**The limit `60`, over the engine's 17 benchmark routes** (default quality; "slowest" = average of the slowest 5% of pictures):

| | v1.5.1 | v1.5.2 |
|---|---|---|
| RG34XX SP | 53.9 fps, slowest 46.9 | **58.0 fps, slowest 53.3**; 16 of 17 routes at 56-60, a busy market 51.4 (the panel shows 59.6) |
| RG DS | 51.0 fps, slowest 43.1 | 49.3 fps, slowest 42.6, so no faster: 6 of 17 routes at 57-60, 7 at 45-50 (forest, fights, some dungeons), 4 at about 40 (towns, Dragonsreach) |

What it costs: on the RG34XX SP the world is mostly drawn at 50-57% of the picture's width and height, often without smooth edges. `Automatic` (40 fps) looks clearly sharper. On the RG DS it is the processor that sets the limit: its graphics driver needs twice as long for every object.

**v1.5.1 on an RG34XX SP:** walking in 12 saved games across the map **38.3 fps** on average (v1.4.4: 38.1), the opening through Helgen with the dragon **39.0 fps** (v1.4.4: 38.9). including loading screens (38.0–39.7 fps in 47 of 48 saves, 37.5 fps in one; 59.6 Hz panel caps 40 fps at 39.7). Upstream benchmark routes (worse of 2 runs each):

| Route | Average | 95th / 99th percentile frame time |
|---|---|---|
| Riverwood, walking | 39.5 fps | 34.1 / 36.2 ms |
| Whiterun, city | 39.3 fps | 34.5 / 40.8 ms |
| Flight from Riverwood to Whiterun | 39.2 fps | 34.4 / 40.6 ms |

Earlier 8-save walk at 640 × 480: **39.1 fps** average on RG DS (lows 35), **37.5 fps** on R36S (lows 29). With OpenSK-Vita 1.3.0 + NPC movement fixes on RG34XX SP (12 saves): **38.9 fps** average.

**The limit `30` on the R36S, v1.5.2, the same 17 routes** (two runs each): with 1 GB **29.2 fps**, slowest 27.0, no route under 27.7. With 512 MB **24.4 fps**, slowest 16.2; Solitude 16.3 and Karthspire 17.3 with short dips below 10.

### First-start shader cache
The first start after installation pre-compiles the most common shaders behind a progress bar (~1 min 50 s on RG34XX SP) to avoid multi-second hitches in gameplay. Any newly encountered shaders are logged in `opensk/cache/needed.txt` and preloaded on future launches.

### What was tested
- **v1.5.2 on RG34XX SP (KNULLI):** updating from v1.5.1, a complete first installation from a PC copy of Skyrim (22 minutes), a new game with that data, menus.
- **v1.5.2 on RG34XX SP, RG DS (BananaOS) and two R36S (dArkOS4Clone, 1 GB and 512 MB):** start, logo film and title, and the 17 benchmark routes; menus on all but the one with 512 MB. **Not tried:** long sessions, and other handhelds and firmwares.
- **v1.5.1 on RG34XX SP (KNULLI, 720 × 480):** installation on the handheld from a PC copy of Skyrim, the opening through Helgen, 12 saved games, menus and settings. On the PC, 57 scripted gameplay scenarios next to the unchanged engine.
- **RG34XX SP (KNULLI, 720 × 480):** new game through Helgen roll call, character creation, combat, riding, all core menus, saving/loading, music/voices/SFX, buying, stealing, crafting stations (forge, grindstone, workbench, tanning rack, smelter), and a 48-save soak walk (17 minutes, zero crashes, ≥ 875 MB free RAM).
- **RG DS (BananaOS, 640 × 480 upper screen):** 8-save scripted walk, menus, sound (earlier build; v1.3.0 verified in live Riverwood gameplay).
- **R36S (dArkOS4Clone, 640 × 480, one with 1 GB and one with 512 MB), builds on the way to v1.5.2:** started from the system's own menu with the pad: first start (107 s of building shaders with 512 MB), logo film, title, new game, menus, out with Select + Start; benchmark routes in Riverwood, Whiterun and Solitude. Data converted on a PC. A long session was not tried there.
- **R36S (ArkOS4Clone, 1 GB), an earlier version:** 8-save scripted walk + live controls without voices/music due to card space.
- **Other firmwares (muOS, ROCKNIX, AmberELEC, dArkOS, spruceOS, CrossMix):** launcher and PortMaster packaging tested in simulated environments on PC; not yet run on physical hardware. Reports with `opensk/log.txt` are welcome.

</details>

<details>
<summary><strong>Advanced controls, config files &amp; troubleshooting</strong></summary>

- **Controls without L3/R3 or sticks (e.g. RG35XX SP):** without L3/R3, D-pad down sneaks and D-pad left toggles camera view. On 0-stick or 1-stick handhelds, hold **`L1` + face buttons** (`A/B/X/Y`) to look around — face buttons work normally whenever `L1` isn't held (and in all menus; no sprint). With no sticks, the **D-pad moves** and holding **`Menu` + D-pad** uses D-pad actions (Favorites, Sneak, Camera view, Quick key). `Select + Start` toggles engine stats where PortMaster is not intercepting it as quit.
- **PlayStation layout:** enable **PlayStation Buttons** in *Journal → System → Settings → Gameplay* (`✕` use, `◯` sneak, `△` jump, `□` draw, `Select` menus — Vita layout).
- **Graphics Quality &amp; memory:** settings are saved in `opensk/data/graphics.txt`. On RG34XX SP, maximum quality averages ~35 fps (27–38); minimum quality with 60 fps cap averages ~48 fps. Shadow sharpness applies on next launch. The graphics pool's size follows the RAM (see above), so menus never run out of memory on 1 GB devices.
- **Resolution &amp; tweaks:** `opensk/data/quality.txt` controls render resolution (e.g. `m3 res=480x320` on 3:2 or `m3 res=480x360` on 4:3 for extra speed). `opensk/settings.sh` exposes `KES_UI` (HUD/menu scale, up to 2× Vita size), frame pacing, MSAA, aspect/rotation, and driver workarounds.
- **Dual-installing with fnv-handheld:** [fnv-handheld](https://github.com/Darrel-954/fnv-handheld) also uses `Skyrim.sh`; rename either `.sh` launcher to keep both.
- **The logo film before the title:** already installed, and no film? Copy `Data/Video/BGS_Logo.bik` from your PC into `opensk/`; the next start finds it. A button skips it once the game is loaded. `KES_FILM=0` in `settings.sh`: never.
- **Logs:** check `opensk/log.txt` if anything goes wrong.

</details>

<details>
<summary><strong>Technical details: how the port works</strong></summary>

The upstream OpenSK-Vita engine and renderer are compiled directly against a custom `SceGxm` → OpenGL ES 3.1 layer, with no Vita SDK required:

- `gles/gxm_gles.c`: SceGxm on OpenGL ES 3.1 on a dedicated thread. Uses mapped GL buffers (`GL_EXT_buffer_storage`) with a dirty-page fallback for drivers without it and for Panfrost (`glDrawRangeElements` brought Panfrost from 16 to 60 fps).
- `gles/cg2essl.py`: build-time Cg → GLSL ES translator; adds depth-faded soft fog/smoke and extended terrain texture sharpness.
- `gles/screen.py`, `gles/kes_screen.c`, `gles/kes_creator.c`: adapts Vita's fixed 16:9 layout to 3:2, 4:3, and square screens; enlarges the character creator. It writes changed copies of the engine's files at build time; the engine's own stay as they are.
- `gles/kes_steady.c`: what the limit 60 means: a budget for the graphics chip, the driver and the game, measured all the time; the engine is told how many draws there is time for.
- `gles/kes_order.c`, `gles/kes_behind.c`: meshes' triangles and corners in the order the chip reads them fastest; what stood behind something in the last picture is not drawn in the next.
- The original's glow around bright things (in `gles/gxm_gles.c`, with the original's numbers for each place; `KES_BLOOM=0` turns it off).
- Compared with the 2011 game side by side and brought closer to it: the eye getting used to dark and bright places, dawn and dusk, clouds in rain and storm, snow on rocks, carvings in lamplight and in the shade, the world behind menus, how the player starts and stops, single arrows instead of quivers.
- `gles/kes_film.c`: the logo film before the title, straight from your `BGS_Logo.bik`, while the game loads behind it.
- `gles/kes_hooks.c`: front-to-back distance bucketing for Mali TBDR GPUs (+3–18% in heavy scenes) and missed-frame-aware LOD culling.
- `gles/kes_vsync.c`, `gles/kes_smooth.c`, `gles/kes_quality.c`: 40 fps pacing, dynamic MSAA/resolution scaling, and the in-game Quality / FPS menu.
- `gles/kes_pad.c`, `gles/kes_*.c`, `gles/include/psp2/`: SDL2 input/window/audio, Xbox/PlayStation prompts, glibc 2.17 symbol compatibility (`kes_glibc.h`), and minimal Vita headers.
- `gles/kes_talk.c`, `kes_places.inc.h`, `kes_sides.inc.h`, `kes_rules*.h`, `kes_say.inc.h`, `kes_move.inc.h`, `kes_gaits.inc.h`, `kes_fades.inc.h`, `kes_look.inc.h`, `kes_hits.inc.h`, `kes_parts*.h`, `kes_phys.inc.h`, `kes_hang.inc.h`: gameplay parity with the 2011 game where the engine is not there yet — how people step off, turn, walk and look around (its own clips and speeds), town chatter, chair exit sides &amp; schedules, crime/combat reactions, spell/oil/gas/insect rules, buckets and kettles blocking sight, blinking, water splashes, rock traps, and swinging shop/inn signs.
- `gles/kes_wma.c`, `gles/kes_voices.inc.h`: on-the-fly WMA decoding (FFmpeg 7.1.1, its `wmav2` and Bink decoders only) for music and voices directly out of `Skyrim - Voices.bsa`.
- `gles/kes_install.c`, `tools/install.py`: SDL2 installation UI + parallel resumable task scheduler with automatic temporary swap on 1 GB handhelds.
- `tools/patch_oskc.py`, `tools/osk_etc2.cpp`, `tools/osk_hangs.cpp`, `tools/osk_atsolid.cpp`, `tools/osk_inflate.h`: converter patches for Xbox/HiDPI HUD &amp; menus, physics hulls, eyelids, rock traps, hanging signs, direct ETC2/EAC encoding (with skin normal smoothing and color-accurate fallback), fast inflate, walk-order pak layout, sequential pak I/O, and NEON mesh simplification.
- `build.sh`, `bridge.cmake`, `scene.cpp`, `smoke.py`: legacy headless test harness from the initial v1.0.0 bring-up.

</details>

<details>
<summary><strong>Building from source &amp; PC data conversion</strong></summary>

Requires Linux or WSL with Bash, CMake 3.20+, Ninja, Python 3, and `aarch64-linux-gnu-gcc/g++`. `SYSROOT` needs `include/{EGL,GLES3,KHR,SDL2}` and an ARM64 `lib/libSDL2.so`.

```bash
git clone --depth 1 --branch v1.5.1 https://github.com/j-w-i/OpenSK-Vita.git engine
bash build_gles.sh engine SYSROOT FFMPEG build     # -> build/opensk
```

To build the release zip with static ARM64 converters (`ETCPAK` = checkout of [etcpak](https://github.com/wolfpld/etcpak), `ZLIB` = unpacked [zlib](https://zlib.net) 1.3.1, `FFMPEG` = unpacked [FFmpeg](https://ffmpeg.org) 7.1.1):

```bash
bash tools/build_converters.sh engine ETCPAK converters ZLIB
bash tools/package.sh engine build/opensk converters skyrim.zip
```

### Converting data on a PC instead of a handheld
Converts in a few minutes (read-only on your Skyrim folder). Copy the output to `opensk/data` on your handheld alongside `Skyrim - Voices.bsa` in `opensk/game` or `opensk/data`:

```bash
bash tools/build_converters.sh engine ETCPAK pc
python3 pc/install/install.py convert SKYRIM/Data DATA
```

Pass `--pvs` to also compute walled-city visibility tables (40–90 minutes on PC; in Whiterun 4% less work for the graphics chip and 5% less for the drawing on an RG34XX SP; skipped on handhelds).

</details>

## License

MIT for this repository's code. [OpenSK-Vita](https://github.com/j-w-i/OpenSK-Vita) is MIT licensed by its authors. Prebuilt `opensk` binaries statically link FFmpeg 7.1.1's `wmav2` and Bink decoders (LGPL 2.1 or later; matching source is provided alongside each release). *Skyrim* belongs to Bethesda; you need your own copy of the [2011 release](https://store.steampowered.com/app/72850/The_Elder_Scrolls_V_Skyrim/), and converted data must never be shared.
