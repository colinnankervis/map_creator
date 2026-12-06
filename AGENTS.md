## Project instructions

- Map creator utility only. A same-named type in protocol/ is the definition; this tree is an implementation.
- The program is `map_creator.c`. The test is `map_creator_test.c`. The binary is `build/map_creator`. `make test` builds and runs the test. `make` builds the utility.
- `docs/architecture/map-creator.md` is this program. It reads one preview file and writes `scaffold` and `leaf/<index>.str`. It calls the ruleset `generate` export. It does not link simulation.

## Branch rules

- Work on `code` only. Stay on that branch. It is the source of truth for the programs and the notes. Update markdown there. Do not check out `main` or `docs`.
- `docs` is the branch the Grok.com web UI pushes. A session may add markdown under `docs/architecture` there. `merge-to-main.sh docs` merges that branch into `main`. `merge-to-main.sh code` merges `code` into `main`. Then `sync-lanes.sh` brings `main` back into `code` and `docs`.

## Architecture notes

Each decision has one owner. Another repository keeps a note only when that process does something the owner does not already say.

| Decision | Owner |
|---|---|
| Frame layouts, action ids, result codes | protocol |
| Movement, harvest, affordances, the store, the entity set | ruleset |
| Tick, queue, save thread, which export runs | simulation |
| What is extracted and sent on a session | communication |
| Drawing and keys | client |
| Readout and the script worker | agent |
| Tables and grants | historian |
| Process spawn and game.conf | master |
| Shared maps and desires, once those exist | message |
| Utility to create map-trees and stores | map_creator |

This repository owns map_creator. Do not restate another owner's decision. Do not move or delete architecture notes unless this session was asked to sort documents. An unbuilt phase stays.

