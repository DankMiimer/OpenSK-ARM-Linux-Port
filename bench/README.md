# The test bench

One way to measure and one way to check, for every handheld. Nothing here is part of what players get, and the installed game is never
touched: the bench has a folder of its own on the handheld (`opensk-test`, with its own programs, data and results; without data of its own it reads the installed game's) and plays in `/tmp`.

Needed on the PC: Python 3 with numpy, and `devices.json` next to this file (see `devices.example.json`). Two kinds of handhelds:

- `ssh`: the bench logs in, and puts the menu aside and back with a script of yours (`front`).
- `share`: only the card can be reached over the network. The jobs are put there, and somebody starts "Skyrim Bench" in Ports on the
  handheld once. It then waits for more, with the screen saying so, until a button ends it.

## Speed

```
python bench/bench.py setup DEVICE
python bench/bench.py put DEVICE old=PROGRAM new=PROGRAM
python bench/bench.py run DEVICE -p old,new
```

plays the engine's routes (`bench/routes_perf60` in OpenSK-Vita's source, 17 places) with both programs in turn and says what each took,
with how far the runs of one program lay apart. Settings can be compared as well: `-p new,new+KES_AA=0,new+gfx_governor.txt=0`.

There are two kinds of runs:

- `-m cost` (the usual one): the same work for all. A fixed step of time, a fixed size of the picture, nothing that adapts, fixed clocks
  (the processor's highest, the graphics chip's second highest, which it also keeps when it is warm), a pause while the handheld is too
  hot, and the finished pictures go into memory instead of to the screen, which would hold them up. What comes out are milliseconds of a
  picture: **frame** (from one to the next: this is what counts), and what each part was busy with it: **game** (the game's thread),
  **draw** (the thread that talks to the graphics driver), **chip** (the graphics chip). They work side by side, so the slowest of the
  three decides: 16.7 for 60 pictures a second, 25 for 40.
- `-m play`: as a player has it, in real time, with the screen, everything adapting. Pictures a second, and how low they fall. Below it a
  second table says for every route how many pictures came late and why: the game's thread, the drawing, the chip, or none of them (then it
  is the order in which they wait for each other). It comes from a timeline of every picture (`KES_TRACE=FILE`, written when the game ends);
  `python bench/late.py FOLDER_OF_A_JOB [-v]` shows it for one job, `-v` with every late picture.

Warnings, all learned the hard way. With the screen in the way the chip looks busy when it only waits for it. A chip that has little to
do runs at a lower clock and takes as long as before. A hot one slows down, and the next program would pay for it. So differences are to
be measured with `cost`, each program more than once (`-k`), and with `play` only whether the result is good. Give `--seconds` with room:
what takes longer is ended and has no numbers.

A route begins two seconds after the start, where a player has looked at the title for a while and the programs have been fetched from the
card meanwhile. So the bench has them fetched first (`KES_READY=1`); without it each costs a late picture in play, most of all with Mesa.
What a setting leaves out is in `bench_*_frames.csv` (`gov_culled_draws`, `gov_cull_px`): look there before believing a difference of a
millisecond, which is no more than the noise of a single run.

If the PC goes to sleep or the network is lost, the handheld works on by itself: `bench.py collect DEVICE NAME` fetches the rest.
Rounds started while another one runs wait for their turn, so several can be given at once.

What a picture is made of: `KES_WITHOUT` leaves parts out (1: every pixel plain, 2: no pixels, 4: no shadows, 8: nothing see-through,
16: no world, 32: nothing with holes), `KES_PLAIN=terrain,lit` makes only these programs' pixels plain, `KES_USES=1` counts what each
program drew. `bench.py micro DEVICE -p new` measures what a draw costs the processor with that driver, by what changes before it.
`KES_EDIT=@DATA@/FILE` (with `-f FILE=@...`) changes the text of the chip's programs before they are built, a line `NAME|old|new` for all
whose name begins so (no name: all of them): what would it cost otherwise? `KES_LAYERS=1` counts how often a pixel is painted (with `KES_AA=0`).
For a steady 60: `KES_TURNS` is how pictures get to the screen (0: by a clock of 16.667 ms, as up to 1.5.1; 1, the usual one: held back
until their refresh; 2: handed over at once), `KES_QUEUE` how many may be under way (3), `KES_PRIO` whether the drawing goes before the other
threads (0: no, 1: a nicer number, 2, the usual one: before everything), `KES_TIGHT=0` lets new textures come as at the other limits,
`KES_CASTER=200` is how large, in percent, a thing must be to cast a shadow, `KES_SLOW=20` tells of each picture that took longer than so many ms what it had to do, `KES_GIVE=0..100` holds what is given up at that many percent,
`KES_DRAWS=1` has the engine leave out as much as it ever does (with `--steady`, which puts the rules of the limit 60 into `-m cost`),
`KES_MARKS=0` goes back to fences to learn when the chip is done, `KES_KINDS=1` counts how many draws of a picture are alike,
`KES_HARD=0|1` is mist with soft edges (0) or without (1), `KES_CHIP=1` keeps the graphics chip at its highest clock while the job runs (`runner.sh`).
How it looks: `KES_LIT=0..100` is how many things lamps light in every pixel (in percent), `KES_RELIEF=N` from how many pixels on a thing's
carving shows in the shade too, `KES_DEPTHS=0|1` tries a chip that does not give the depth away (0) or only with plain edges (1).
`--prof` takes samples of all threads, and `prof.py PROGRAM results/.../prof.txt` says where the time went (the program with its
symbols, not the stripped one).

## Pictures

`run --shots 120,420` writes those frames of each route. As `cost` has a fixed step, frame 120 is the same moment each time.
`script DEVICE -p new FILE` plays a script of the engine's (`docs/VITA_AUTOMATION.md` there); each `shot NAME` in it is a picture.
`walk DEVICE -p new bench/walks/title.txt` comes first on every kind of handheld: is there a picture at all with a normal start? (`BLACK:` is said
when a picture is; a route can be right while the title is not.) Then `KES_PROBE=150` tells where it gets lost.

`walk DEVICE -p new bench/walks/menus.txt --saves 4` starts the game as a player does, with the film and the title, presses buttons and takes
pictures of the screen: for the menus, and for whatever only happens with a hand on the handheld. `shot NAME` in such a file is the game's own picture,
`grab NAME` what the display chip shows (`grab.py`: KMS, as root).

Beside the original: stand in the same place in both (`script` with the engine's commands here, the console there), with the same weather, hour and
way of looking, and compare how bright the darkest 5%, the middle and the brightest 5% of the picture are. The eye gets used to either one.

## The game itself

```
python3 bench/scenarios.py --engine SRC --host BUILD --data DATA --out DIR
```

plays the engine's 57 in-game scenarios on the PC (Linux), with the port's files and with the plain engine, several times with other
dice, and says where the port misses more often. One miss says nothing: fights are thrown with dice, and the plain engine misses too.
Play what looks suspicious again with `--only N --dice 40`. To follow somebody through it, copy the engine's folder, write what you want to
know into the copy, and give that as `--engine`: the port's changes are put into it as usual.