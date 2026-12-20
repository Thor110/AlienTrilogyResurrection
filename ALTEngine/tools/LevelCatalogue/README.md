# Level catalogue: the slicing trials

These scripts are the working-out behind `Notes/procedural-levels.md`: they cut every level into pieces, draw
the cuts, and try joining pieces into new layouts. They are trials, kept so the pictures can be made again and
the rules changed. The rules move into the engine once Edward has settled them.

They need Python 3 with numpy and Pillow, and an installed game for the level files.

1. From `ALTEngine/`, write the levels out as plain data (about 100 MB):
   `ALTLevelCatalogue <install>/CD --out tools/LevelCatalogue/data`
2. From this folder: `python3 all.py` cuts all 45 levels and draws each one to `out/lev/`.
3. `python3 assets.py` makes the sample sheets of each kind of piece and four assembled layouts, in `web/`.
   `python3 gen.py` alone tries four seeds on the first colony levels.
4. `python3 figures.py`, then `python3 page.py ../../../docs`, write the figures and the website in `docs/`.

5. `python3 join.py <disc>/CD 111 2 8 joined.MAP` writes a real level file from pieces of level 1.1.1 (seed 2,
   size 8) and a plan picture beside it. Put it in place of `SECT11/L111LEV.MAP` in a test install to play it.
   For the page, save the plan pictures as `web/img/join_111_<seed>.jpg` (seeds 3, 6 and 8 at size 10).
   It reads the disc's untrimmed levels, not an install's. `python3 check.py joined.MAP` says whether the exit
   can be walked to. Keep the level files it writes out of the repository.

`data/`, `out/` and `web/` hold the game's own level data and textures. They are ignored by git and must stay
out of the repository. Only the finished pictures in `docs/img` go in.

| File | What it does |
|---|---|
| `cat.py` | Loads a level's data and draws its floors from above, from the level's own textures. |
| `slice.py` | The cutting rules: doors, clean cuts, straight runs, nodes, necks. The numbers at the top are the knobs. |
| `analyse.py` | Names the pieces, finds the openings between them, lists what each piece holds and where its triggers reach, and draws the cut level. |
| `gen.py` | The trial assembler: from a seed, joins pieces at matching openings, and records the plan. |
| `rawmap.py` | Reads a level file into its tables and writes it back, byte for byte. |
| `join.py` | Writes a new level file from the assembler's plan: pieces of one level, turned by quarter turns (add `noturn` to keep them as they faced). |
| `check.py` | Flood fill from the start to the exit trigger. Lifts are not modelled. |
| `all.py`, `assets.py` | Run the above over every level and make the sheets. |
| `figures.py` | The totals: pieces, openings, lifts, creatures, door frames. |
| `page.py`, `page.tpl` | Write the catalogue page. `python3 page.py ../../../docs` writes the website in `docs/` with its pictures. |

The pictures are mirrored left to right against the game's own map so that signs on the floor read the right way.
