# Settings of the graphics layer (kes); the engine's own are in data/quality.txt.
# In the game, under Settings, Performance: Graphics Quality, Frame Rate Limit and FPS Counter. A line here goes before what the quality says.
#export KES_SWAP=1        # A and B, X and Y change places: if use is on the button you did not expect (also in the game: Settings, Gameplay)
#export KES_STRETCH=1     # fill the screen even if the size in data/quality.txt has another shape (black bars otherwise)
#export KES_FPS=60        # pictures a second, until a limit is chosen in the game: 30, 40 or 60 (without this line: 40, 60 where there is time with nothing left out, and 30 where the handheld cannot come near 40)
#export KES_AA=0          # no smooth edges; 4: always, also where there is no time for them (without this line: where there is)
#export KES_SIZE=100      # the world's width and height in percent of the picture's, 40 to 200 (without this line: 100 where there is time, and more, up to the screen's own, where there is much)
#export KES_LEAST=50      # the smallest that may become when there is no time (without this line: 64, or what the quality says)
#export KES_UI=150        # the size of menus, compass and subtitles in percent: 100 as on a Vita, up to 250 (without this line: as large as fits)
#export KES_AHEAD=0       # do not build shaders ahead
#export KES_FIRST=0       # build them in the background, not before the first start
#export KES_ROTATE=90     # turn the picture clockwise: 0, 90, 180, 270 (a screen that stands upright gets 90)
#export KES_DISPLAY=1     # the second screen of a handheld with two
#export KES_STICKS=0      # play without sticks (1: with the left one only, 2: with both): D-pad walks, L1 + letters look around
#export KES_TRILINEAR=0   # cheaper texture filter: a visible line between sharp and blurred ground walks along with you
#export KES_LAND=1        # the ground and paving less sharp in the distance, a little faster (3, 4: slower, hardly sharper; without this line: 2)
#export KES_ANISO=1       # the same where the graphics chip has a filter for it: 1 none, 2 to 16 (without this line: 4)
#export KES_SHADOW=2048   # shadows twice as fine: 65 MB more memory and a little slower (512: coarser; without this line: 1024, 512 on handhelds with 512 MB)
#export KES_SOFT=0        # fog and smoke end hard where they touch something, as on a Vita
#export KES_BLOOM=0       # no glow around bright things (1: always; without this line: always but at 60, where only if there is room)
#export KES_FILM=0        # no film with the logo before the title
#export KES_ROOFS=1       # no rain and snow under roofs (without this line they fall through, as in the game of 2011)
#export KES_TALK=0        # people do not talk with each other (1 to 100: how often in percent; without this line: 10, as in the game itself)
#export KES_WINDOW=fbdev  # straight on Mali's framebuffer driver instead of a window of SDL's
#export KES_COPY=1        # copy memory to the graphics driver (0: share it; without this line: what suits the driver)
#export KES_STATS=120     # a line of numbers in log.txt every 120 frames
#export KES_SLOW=45       # a line for every picture that took longer than 45 ms
