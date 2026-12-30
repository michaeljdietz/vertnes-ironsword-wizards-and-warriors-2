# kit

What every "make this NES game upright" program needs, whatever the game:

| File | What it does |
|---|---|
| `asm6502.c` | assembles the 6502 code a program adds to its game, at run time, straight into the ROM image |
| `romtool.c` | the program around it: finds the game, checks it, writes the new file, talks to the user |
| `sha1.c` | recognizes the right game file |
| `embed.sh` | turns a `.s` file into a C string |
| `release.sh` | builds the downloads for Windows, Mac, Linux and RetroPie |

A game adds a `romtool_t` (name, checksum, sizes, and a `convert` function) and its `.s` files.
`vertnes_ironsword.c` is the example.
