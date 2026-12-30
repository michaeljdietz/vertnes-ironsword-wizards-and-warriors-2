# Scripts

Python, with Pillow (`capstone` for `d65.py`, `py65` for `sim.py`). Run them from the repo's main folder and set `IRONSWORD_ROM` to the original game file.

| Script | What it does |
|---|---|
| `world.py` | reads the room maps; used by the others |
| `wr.py` | draws rooms from the maps (first `make probes` and `./build/chr ROM`, which fills `gfx/`) |
| `adj.py` `blk.py` | which blocks sit below which; how the floors of small rooms were extended |
| `objs.py` | enemies and items per room |
| `d65.py` `find.py` | disassemble a range; find code that uses an address |
| `sheet.py` `ba.py` `ts.py` | picture sheets from `out/` |
| `sim.py` | shows the repeated rows of 1.x; takes a ROM made with 1.x |
