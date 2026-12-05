# map_creator

This repository is the utility that writes stores. It links protocol and the ruleset. It does not link simulation, and simulation does not link this program. The generator is the ruleset export in `ruleset/docs/architecture/map6.md`. The scaffold bytes it will write later are `protocol/docs/architecture/scaffold.md`.

The program is `map_creator.c`. The test is `map_creator_test.c`. The binary is `build/map_creator`.

## First pass

One Ruleset 6 leaf, side 200. No scaffold directory yet. No workers, no memfds, no background thread.

The operator paints a 10×10 coarse grid. Each coarse cell is a 20×20 block of the leaf. The command loop is:

- `show` prints the 10×10 grid.
- `paint x y T` sets one coarse cell. `T` is `W`, `C`, `P`, `F`, `M`, or water, coast, plains, forest, or mountain.
- `rect x0 y0 x1 y1 T` sets a block of coarse cells.
- `seed N` sets the detail seed.
- `generate` calls the ruleset export and keeps the STR6 in memory.
- `preview` prints one character per coarse cell, the terrain that fills that block. A plains or forest clump does not change the letter. The coast band inside a water block leaves the letter water.
- `write <path>` writes one STR6.

An unpainted coarse cell is passed as 0. The export chooses water, plains, or forest from the seed. The same seed and the same paint write the same file. `noise` is a separate fill that sprinkles terrain for a regression test. The interactive path does not call it.

`write` uses the ruleset's STR6 bytes. This program does not invent a cell layout.

## Scaffold files

After the one-leaf loop is stable, the same export writes a scaffold the simulation can load. `root_store_location` names a directory. This program writes `scaffold` and `leaf/<index>.str` for each leaf it is asked to bake. The first multi-leaf store is a 2×2, two branches of two leaves, every leaf baked, so the simulation thread and flush tests load files instead of generating them.

A larger store may omit leaf files. Simulation generates a missing leaf on demand. This program does not run that thread. An index it did write is authoritative. The runtime export must not replace that file.

## Out of this pass

Columnar branch data, weather, voxel leaves, a mouse editor, river erosion, and prefetch. Prefetch is the simulation background thread, calling this same export.
