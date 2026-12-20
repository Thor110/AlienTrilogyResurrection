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

`data/`, `out/` and `web/` hold the game's own level data and textures. They are ignored by git and must stay
out of the repository.

| File | What it does |
|---|---|
| `cat.py` | Loads a level's data and draws its floors from above, from the level's own textures. |
| `slice.py` | The cutting rules: doors, clean cuts, straight runs, nodes, necks. The numbers at the top are the knobs. |
| `analyse.py` | Names the pieces, finds the openings between them, lists what each piece holds and where its triggers reach, and draws the cut level. |
| `gen.py` | The trial assembler: from a seed, joins pieces at matching openings. Pictures only. |
| `all.py`, `assets.py` | Run the above over every level and make the sheets. |

The pictures are mirrored left to right against the game's own map so that signs on the floor read the right way.
