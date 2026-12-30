# Changes

**2.2.1** Messages ("You have found ...", the kings): the text stands farther from the picture, which suits the tall view better. New game file: CRC f85d13e8.

**2.2.0** The spell screen uses the tall view, for up to six spells. The status bar no longer jumps up on screens that aren't a level. The picture no longer switches to the small view for a moment after a pause, and GAME OVER no longer cuts off the level. New game file: CRC b88ebcdf.

**2.1.1** Same game file as 2.1.0, cleaner code. The added game code is now readable assembly (`runtime.s`, `spawns.s`) instead of C calls that wrote it byte by byte; what other games can reuse is in `kit/`; both tests are rewritten and end in PASS or FAIL.

**2.1.0** Enemies and items no longer pop into view. The game creates them just outside its own, smaller picture; now they start outside the tall one. In the test, 34 of 87 enemies used to be created in view, now 0 of 87, and just as many reach the player, about half a second later. New game file: CRC e7408d2c.

**2.0.2** The upright game is byte for byte the same as with 2.0.1 (CRC d9428d1a). The program finds the game in its own folder, says plainly what is wrong when it can't use a file, and comes ready-made for Windows, Mac, Linux and RetroPie.

**2.0.1** Fixes two serious bugs in 2.0.0 and 1.4.0: added code overwrote sound data ($068A-$0699), which could crash the game, and inventory bytes ($0454-$0456), which are also saved in passwords. Playthrough test added.

**2.0.0** Added lines come from the room maps in the ROM instead of video memory: no more repeated ledges, smears and seams. *Don't use: see 2.0.1.*

**1.4.0** Written with Gemini. *Don't use: see 2.0.1.*
