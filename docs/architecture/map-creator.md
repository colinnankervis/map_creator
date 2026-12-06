# map_creator

This repository is the utility that writes a store directory. It links protocol and the ruleset. It does not link simulation, and simulation does not link this program. The generator is the ruleset export in `ruleset/docs/architecture/map6.md`. The scaffold bytes are `protocol/docs/architecture/scaffold.md`.

The program is `map_creator.c`. The test is `map_creator_test.c`. The binary is `build/map_creator`.

```text
map_creator <previews> <outdir>
```

Any other arguments print `usage: map_creator previews outdir` and exit 1.

The preview file is the map layout. Editing that text is how a layout changes. The program does not paint, and it does not majority-vote generated cells.

## Input

Lines end in LF.

1. The first line is the seed, a decimal integer, and nothing else.
2. Sixteen grids follow, in leaf-index order. Index `ly * 4 + lx`. Index 0 is leaf `(0,0)`, the southwest corner. y=0 is south.
3. A grid is ten lines of exactly ten characters. The letters are `W`, `C`, `P`, `F`, and `M`.
4. One blank line sits between grids. There is no blank line before the first grid and none after the last.

A dot, a lower-case letter, a short row, or a count other than sixteen is an error. Parse and generate finish before the program creates a directory. A failed run does not write `scaffold`.

## Output

The fixture is four leaves on a side and a branch tile of two. World side is 800. The program writes only that geometry.

`outdir/leaf/<index>.str` is one STR6. The call is `generate` with the file's seed, that leaf index, that grid, and the four facing rows of ten block types. The north row is the neighbor's coarse row 0. The south row is the neighbor's coarse row 9. The east column is the neighbor's coarse column 0. The west column is the neighbor's coarse column 9. Neighbors wrap modulo 4.

Each leaf is written to `leaf/<index>.str.tmp` and renamed onto `leaf/<index>.str`. After all sixteen renames, `scaffold.tmp` is renamed onto `scaffold`. The header is SCF6: magic, version 1, side 200, the seed, `leaves_wide` 4, `branch_tile` 2, and the sixteen grids as terrain ids. Stdout then prints `<outdir>/leaf/<index>.str (lx, ly) branch <id>` for each leaf, then `<outdir>/scaffold`. Branch id is `(ly / 2) * 2 + (lx / 2)`. It is not stored.

## Sample

`examples/fixture.txt` is seed 1.

- Leaves with `lx = 1` are water. That is a north-south channel.
- The west column of `lx = 0` is water. It meets `lx = 3` across the wrap.
- Leaf `(3,3)` holds a mountain block on coarse cells `3..6` in both axes.
- Leaf `(2,0)` holds one coast cell at `(5,5)`.
- Other cells are plains, with forest where `(x + lx)` and `(y + ly)` are both divisible by 4.

The generated STR6 files are not kept in this repository. For a later generation test, copy `scaffold` and the nine files for `lx` in `1..3` and `ly` in `0..2` into the sim directory. The other seven files stay aside. That copy is not part of this program. The daemons do not read the directory yet.

## Out of this pass

Columnar branch data, weather, voxel leaves, and prefetch. Prefetch is the simulation background thread, calling this same export.
