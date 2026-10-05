# X/Y battle models

A battler can be drawn as its Pokemon X/Y 3D model instead of its sprite. The
models come out of the player's own decrypted X or Y cartridge image (`.3ds`,
`.cci` or `.cxi`) and are converted to the budgets a DS battle spends on one 3D
Pokemon. Nothing of the cartridge's is shipped: the conversion runs on the
player's machine, in C, the way the launcher's other composers do.

## The pieces

| Piece | Where | What |
|---|---|---|
| reader | `mmo/xymodel/xy_rom.c`, `xy_archive.c` | the image's RomFS, the model GARC (`a/0/0/7`), LZ11, Game Freak packs |
| model | `xy_bch.c`, `xy_scene.c` | BCH models, materials, textures, BCH visibility/UV clips |
| motions | `xy_motion.c` | Game Freak motion packs, the battle and Amie clip slots |
| converter | `xy_convert.c` | one species to Gen 4 budgets, through modelkit's importer |
| compose | `xy_compose.c` | every species of a cartridge into one package, with a stamp |
| launcher | `mmo/launcher/battle3dcompose.c` | the compose at Play, behind the launcher's option |
| client | `mmo/mods/platrevamp/src/platrevamp_battle3d.c` | drawing, motions, fit, outline |

The reading half reproduces what pokex's `tools/pkmodel.py export` holds
(checked array for array, texel for texel and track for track against it over
a sweep of 159 species). `xy_convert.c` began as `mmo/tools/portxymodel.py`
step for step and is now the converter that ships: past the prototype it caps
a skeleton at NitroSystem's 64 nodes by folding the lightest leaf joints into
their parents, rounds blend weights to three joints in sixteenths and orders
triangles by joint so a model stays inside 64 shapes, lets the simplifier
collapse along open borders and through double-sided and hard-edged surfaces,
gives X's combiner flames a brightness alpha and a flame's colours, and leaves
out the white dummy-texture glow overlays. All 649 species convert from an X
image in under a minute; `tests/xymodel_test.sh` holds the hardest of them.

## By hand

    make -C mmo xyport
    mmo/build/xyport rom/pokex.3ds -o mods/xymodels                 # species 1-649
    mmo/build/xyport rom/pokex.3ds -o mods/xymodels --species 25,399,143-145
    PC_MODS=xymodels ...                                             # play with them

Or from a pokex glTF export, for checks against the Python tool:

    python3 tools/pkmodel.py export 25 -o 25.glb                    # in pokex
    mmo/build/xyport --glb 25.glb --species 25 -o out/
    mmo/tools/portxymodel.py 25.glb -o py/ --species 25

## The package

    <pkg>/mod.toml, .cooked/digest           an empty package's scaffold
    <pkg>/battle3d/<dex>.nsbmd               the model, its TEX0 inside, its box the idle pose's
    <pkg>/battle3d/<dex>.fit                 the idle pose's picture from either side
    <pkg>/battle3d/<dex>.nsbca               the idle; <dex>.idle.2.nsbca ... its other loops
    <pkg>/battle3d/<dex>.<role>[.N].nsbca    land, physical, special, hit, faint, and variants
    <pkg>/battle3d/<dex>-<form>.*            the same for every other form the client draws
    <pkg>/battle3d/stamp                     the cartridge, range, budgets and pipeline version

Budgets: 900 triangles (Platinum's title-screen Giratina has 876), 32768
texels of 256-colour palettes, NitroSystem's 64 joints, materials and shapes.

## In battle

- Each X battle clip plays on its battle event: the landing when a battler
  appears, a physical or special attack (by the move's class) when its move
  animation starts, the hit when it flickers from damage, the faint (held,
  then faded through the engine's slide). An attack or landing picks one of
  its variants at random; the idle loops its first clip and now and then
  another.
- A model is fitted to its species' own battle sprite (the opaque box of the
  art against the model's on-screen picture), so sizes keep the cartridge's
  proportions.
- Models are outlined with the DS's edge marking and have no sprite shadow.
- A move animation's copies of a model battler show nothing, whether OAM
  sprites or a background layer; the model's own motion stands in, and a
  battler hidden behind its copy is drawn all the same. A partial draw (the
  faint's slide, Dig, Sketch) fades the model by the share still drawn. A
  model battler never shows its sprite.
- Forms: every species the client draws in more than one form (Unown,
  Castform, Deoxys, Burmy, Wormadam, Cherrim, Shellos, Gastrodon, Rotom,
  Giratina, Shaymin, Arceus -- 64 forms past the first) has its X form, by the
  client's numbering; X numbers Arceus without ??? (form 9, drawn as Normal).

Limits: a species past 649 has no battle sprite to replace; face expressions
stay at rest; X's flames take a generic flame colour.
