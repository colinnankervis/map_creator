# map_creator

For making map trees and maps. The unbuilt utility is `docs/architecture/map-creator.md`.

Lanes:

- `main` is the integration branch.
- `code` is the only working branch and the source of truth. Stay on it. Do not check out `main` or `docs`.
- `docs` is the branch the Grok.com web UI pushes. A session may add markdown under `docs/architecture` there. `merge-to-main.sh docs` merges that branch into `main`. `merge-to-main.sh code` merges `code` into `main`. Then `sync-lanes.sh` brings `main` back into `code` and `docs`.
