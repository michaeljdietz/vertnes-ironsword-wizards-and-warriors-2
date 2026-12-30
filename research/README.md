# Probes

One-off programs from working the game out, kept as they were. Short, dense and without comforts. They run the core with the game inside and print what they see. Most take the ROM first, then room numbers in hex.

    make probes CORE=path/to/core
    ./build/ram "Ironsword (U).nes" 14 20

| Files | What they look at |
|---|---|
| `at` `atd` `atd2` | attribute (color) data: who writes it, how it changes |
| `ram` `ramw` `life` | the game's memory: camera and room values, unused bytes, life |
| `cam` `camlog` `edge` | camera and scroll, map edges |
| `tr` `rdpc` `bk` | which code writes the tile map, reads a ROM range, touches memory |
| `oam` `spr2` | sprites, and a model of the game's layout tables |
| `lock` `lock2` `lock3` `poison` | same run in two versions: does added code change the game's memory |
| `exact` `ex2` `own` `dbg` `dbg2` `dbg3` | wrong or stale tiles, frame by frame |
| `gl` `hud` `sp` `sp2` | score display, split line, time taken |
| `crash` `who` | the jumps before a crash; which room is really live |
| `sel` `sel2` | what Select does |
| `chr` `cap` `nat` `play` `tb` `sm` | pictures and tile data into `out/` and `gfx/` |
