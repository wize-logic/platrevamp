# engine

The pokeplatinum PC port that the client is fused with: `pc/` (the port and
its hardware models), `own/` (the engine replacing the DS layers) and the tools it
adds under `tools/`. It builds against an unmodified checkout of
[pret/pokeplatinum](https://github.com/pret/pokeplatinum) at the commit in
`mmo/ENGINE_COMMIT`; `mmo/tools/engine_overlay.py` links that checkout's files
into this folder, so the port finds the decompilation exactly where it always
has. The linked files are not tracked here.

`pc/LICENSE` covers the port (GPL-3.0); `pc/hw/` and `pc/diff/` carry
melonDS-derived code with its provenance noted in each file. The
decompilation is pret's.
