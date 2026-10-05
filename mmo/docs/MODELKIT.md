# modelkit — Gen 4/5 model and animation viewer, exporter, importer

`modelkit` reads, draws, exports and rebuilds the 3D data of Diamond, Pearl,
Platinum, HeartGold, SoulSilver, Black and White. All of them use NitroSystem's
G3D runtime, so one reader covers:

| File | Block | What it holds |
|---|---|---|
| `.nsbmd` | `MDL0` (+ `TEX0`) | models: nodes, materials, shapes, render bytecode (SBC), envelopes |
| `.nsbtx` | `TEX0` | texture sets: all seven DS texture formats, palettes |
| `.nsbca` | `JNT0` | joint (skeletal) animation |
| `.nsbta` | `SRT0` | texture scale/rotate/translate animation |
| `.nsbtp` | `PAT0` | texture pattern (flipbook) animation |
| `.nsbma` | `MAT0` | material colour and alpha animation |
| `.nsbva` | `VIS0` | node visibility animation |

The decoders follow NitroSystem's own G3D sources (in the Platinum decomp's
`subprojects/NitroSystem-071126.1`) rule for rule: the SBC interpreter, the
envelope (`NODEMIX`) blend, billboards, Maya segment-scale compensation, all
four texture-matrix conventions (Maya, SI3D, 3ds Max, XSI), and every
animation kind's step/interpolation layout.

## Building

    make -C mmo modelkit                  # build/modelkit (window when SDL2 is installed)
    make -C mmo -f Makefile.win modelkit  # build/win/modelkit.exe + SDL2.dll

Without SDL2 the program builds headless; every command except `view` works.

## Sources

Every command takes the same source strings:

    file.nsbmd               a G3D file on disk
    file.narc:12             member 12 of an archive
    game.nds:a/0/8/1         a file inside a cartridge image
    game.nds:a/0/8/1:12      a member of an archive inside a cartridge

LZ10/LZ11-compressed members are expanded, and map blocks (Gen 4 land data,
HeartGold and Black map containers) are unwrapped to the model inside them.

## Commands

    modelkit ls [-g] ROM|ARCHIVE|SOURCE      list files or members (-g: G3D only)
    modelkit info [-v] SOURCE...             nodes, materials, shapes, textures, animations
    modelkit extract [-a] [-o DIR] SOURCE    write members out (G3D only unless -a)
    modelkit textures [-o DIR] SOURCE        every texture as PNG, with its palette
    modelkit render SOURCE [-t TEX] [-a ANIM]... [-f FRAME] [-s WxH] [-y YAW] [-p PITCH]
                    [-w] [--sheet] -o out.png
    modelkit view SOURCE [-t TEX] [-a ANIM|ARCHIVE]...
    modelkit export SOURCE [-t TEX] [-a ANIM]... [--fps N] -o out.gltf|out.glb
    modelkit import in.gltf|in.glb -o out.nsbmd [-t out.nsbtx] [-A ANIMDIR] [--texfmt FMT]
    modelkit roundtrip SOURCE [-t TEX] [-a ANIM]... [--keep DIR]
    modelkit pack FILE.narc INDEX FILE -o out.narc

`-t` takes a texture set for models that carry none (map blocks, many props).
Given an archive instead of one file, it picks the member that names the most
of the model's textures — how a map's area set is found without the game's own
table.

Examples:

    modelkit ls -g roms/pokeheartgold.nds
    modelkit render roms/pokeblack.nds:a/0/0/8:0 -t roms/pokeblack.nds:a/0/1/4 -p 50 -o map.png
    modelkit export giratina.nsbmd -a giratina.nsbca -a giratina.nsbta -o giratina.glb
    modelkit import edited.glb -o giratina.nsbmd -A anims/
    modelkit pack a081.narc 12 giratina.nsbmd -o a081_new.narc

## The viewer

`view` opens an SDL2 window on any source; given an archive, PageUp/PageDown
walk every model in it. `-a` takes animation files or whole archives; Up/Down
cycles the loaded clips (each takes its kind's slot, so a joint clip and a
texture clip play together).

| Input | Action |
|---|---|
| left drag / right drag / wheel | orbit / pan / zoom |
| PageUp, PageDown, M | previous/next model in the archive, next model in the file |
| Up, Down, C | choose animation, clear animations |
| Space, Left, Right, Home, `[` `]` | play/pause, step, first frame, speed |
| W, T, L, B, F1, H | wireframe, textures, lighting, bones, HUD, help |
| E, P | export the model and playing clips as `.glb`, screenshot `.png` |

The picture comes from the same software rasterizer `render` uses, so the
window, the PNG and the export always agree. `--shot out.png` (with
`SDL_VIDEODRIVER=dummy`) runs the window headless for a check.

## glTF mapping

Export writes glTF 2.0 (`.gltf` + `.bin`, or `.glb`), valid under the Khronos
validator:

* **Geometry** is what the SBC draws at the rest pose, including geometry an
  animation reveals later (hidden nodes, alpha-0 materials). Every model is
  exported skinned: each G3D node is a joint, and each vertex's joints and
  weights come from the matrix it was actually drawn with (a node's world, an
  envelope blend, or a billboard).
* **Materials**: diffuse/emission/alpha to PBR base colour and emissive,
  unlit materials as `KHR_materials_unlit`, the static texture matrix as
  `KHR_texture_transform`, wrap/mirror/clamp to samplers, nearest filtering.
  Every Nitro material field rides in `extras.nitro`.
* **Textures** are decoded to PNG; `extras.nitro` keeps the format, palette
  name and colour-0 transparency.
* **Maya segment scale**: a compensated joint (`T · S_parent⁻¹ · R · S`) is
  exported as a `_ssc` node holding `T · S_parent⁻¹` above the joint holding
  `R · S`, so uneven parent scales stay exact.
* **DS state glTF cannot name** rides along: zero normals (lit black on the
  DS) as the `_ZERONORMAL` vertex attribute, `COLOR` sent after `NORMAL` as
  `extras.nitro.colorAfterNormal`, billboards and inherited billboards on
  nodes.
* **Animations**: clips that share a name (a model's joint and material
  clips usually do) are one glTF animation. Joint clips are node TRS
  channels; texture SRT and material colour also go through
  `KHR_animation_pointer`, visibility through `KHR_node_visibility`, and the
  exact Nitro values in `extras.nitro`. Because many tools keep none of
  those, every non-joint clip also rides on a small **carrier joint** in the
  skin (`<target>_<kind>`, its extras naming what it drives), stepped per
  frame: visibility as scale, texture SRT as translation/rotation/scale,
  material colours and texture-pattern indices as raw numbers. Each clip's
  kinds, frame counts and flags are also kept on the model root joint.

Import accepts any glTF 2.0 with triangles (strips and fans are converted),
up to four joints per vertex, PNG textures, and LINEAR/STEP/CUBICSPLINE
samplers. It writes:

* single-joint geometry inline after its joint, the way NitroSystem's
  converter does, and blended vertices through `NODEMIX` envelopes whose
  inverse binds are the skin's;
* skeletons with more bound joints than the DS's 31 matrix slots in batches:
  each batch re-evaluates only the joints it needs, from the root's world
  kept in slot 30 (the runtime recomputes a joint at every `NODEDESC`);
* segment-scale compensation nodes folded back into Maya-rule joints, so the
  joint count is the original's;
* a position scale chosen so every vertex fits the 1.3.12 `VTX_16` range;
* triangle strips wherever neighbouring triangles share an edge with the
  winding a strip gives them (vertices equal in every attribute are one
  vertex), the rest as a triangle list -- about half the vertices and display
  list of sending every triangle alone;
* textures in the format the extras name, else the smallest that holds the
  image exactly (A5I3/A3I5 for soft alpha; 4/16/256-colour palettes; 4×4
  compression past 256 colours), median-cut quantized when it must be;
* one file per animation kind found (`.nsbca/.nsbta/.nsbtp/.nsbma/.nsbva`),
  read from the animation's own data, else its carriers.

A file exported by modelkit and imported back draws the same as the original:
`roundtrip` checks exactly that. Measured over every model file in Platinum
(the decomp's 619), HeartGold and Black (4023 in all, map blocks included)
and every animation paired with its model by name (857 pairs, all five
kinds): all draw the same after the round trip, within 0.01% of the model's
size, with identical UVs, colours, textures and bound texture per triangle.
`mmo/tests/modelkit_test.sh` holds the check on Platinum assets, and on the
hardest HeartGold/Black cases when the cartridges are in `roms/`.

## Blender

`mmo/modelkit/blender/nitro_billboards.py` is a Blender add-on (Edit >
Preferences > Add-ons > Install). Its menu, Object > Nitro billboards:

* **Import glTF from modelkit** -- at the clips' 30 fps, so stepped clips keep
  their frames.
* **Apply** -- billboard joints face the scene camera the way the DS draws
  them: `BB` copies the camera's rotation (exact), `BBY` also keeps the
  joint's up axis upright on screen (exact for Y billboards that do not
  rotate themselves), children that do not inherit the facing keep their own.
  Checked against modelkit's own billboard result at several cameras.
* **Remove**, and **Export glTF for modelkit** -- takes the camera constraints
  off, writes node extras, the current pose (Blender bones hold no rest
  scale) and the original keys, then puts them back.

An edit made this way comes back exactly: every clip kind, billboards,
segment-scale rigs and hidden geometry, checked by importing the result and
comparing what it draws with the original's.

Headless: `blender -b --python nitro_billboards.py -- roundtrip in.glb out.glb`.

## Limits

* G3D names are 16 bytes; longer glTF names are cut.
* Other glTF tools see billboards as ordinary joints; the add-on above gives
  Blender the real behaviour.
* Lighting uses one white light from over the viewer's shoulder; games set
  their own per scene.
* A skeleton deeper than the stack can walk at once (31 nested branch points)
  is refused; batching covers any number of bound joints.
* No retail Gen 4/5 file uses 4x4-compressed textures (none in Diamond, Pearl,
  HeartGold, SoulSilver or Black). The codec is held instead to a decoder
  written from the hardware description, bit for bit, and on photo-like art
  it beats a 256-colour palette by 4-6 dB.
