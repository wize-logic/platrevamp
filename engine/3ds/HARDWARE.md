# The Old 3DS, as it affects this port

**Grep this file, do not read it.** It is the console's own rules, taken
from Nintendo's documentation in `3ds/additional_resources/` (untracked --
`3ds/RESOURCES.md` says what is there and where). Every entry carries its
source and a status:

* **[doc]** stated in the official documentation, not yet exercised here.
* **[ours]** measured by this port on real hardware; `3ds/MEASURED.md`
  carries the numbers.
* **[emu]** measured on Azahar only, which has misled this project
  repeatedly. An emulator figure is a hypothesis, not a fact.

**NEVER MIRROR THIS FILE.** It paraphrases confidential documentation.
`3ds/additional_resources/` is gitignored and nothing derived from it goes
to the public repository ([[pokeplatinum-recomp-scrub-mandatory]]).

**This is the short reference. The long form is `3ds/study/`**: ten complete
studies of the archive (2026-09-10), each with findings ranked for this
port, a levers table and a reading map. The DS side -- the hardware this
port emulates -- is in `ds-study-hardware-manuals.md` (every engine's limits
and timings), `ds-study-twl-sdk-sources.md` (what the game's library calls
actually do) and `ds-study-conferences-and-old-sdks.md`.

---

## 1. The machine

| | |
|---|---|
| CPU | 268 MHz dual-core ARM11 MPCore, 16 KB L1 I and D per core, 4-way, **no L2**, little-endian, VFP coprocessor [doc: Overview 3.1.2.1] |
| Core 0 | the application's, exclusively [doc] |
| Core 1 | the **system** core; an application may reserve 5 to 30 percent of it [doc: Overview 3.1.2.1, System 9.1.1] |
| GPU | PICA200 by DMP at 268 MHz, framebuffer architecture, no OBJ/BG hardware [doc: Overview 3.1.2.2] |
| VRAM | 6 MB in two 3 MB banks (VRAM-A, VRAM-B), separate access channels [doc] |
| Main memory | 64 MB for the application [doc] |
| DSP | sound only, 24 channels, 32.728 kHz [doc: Overview 3.1.2.4] |

**Only VRAM may be a GPU render target, and the CPU cannot write VRAM
directly** [doc: Overview 3.1.2.3]. Display buffers live in main memory and
are copied out of VRAM. Textures and vertex data may live in either.

## 2. The graphics pipeline

The vertex shader is fully programmable; **fragment processing is a fixed
pipeline** driven by reserved uniforms. The SDK ships reserved geometry
shaders for common jobs, and the Geometry Shader SDK documents writing
your own, which this port does (`rect.g.pica`). [doc: Basic Graphics 5;
Geometry Shader SDK 1.1]

**Vertex arithmetic is 24-bit floating point**: 1 sign, 7 exponent with a
bias of 63, 16 significand bits, value `(-1)^s * 2^(e-63) * (1 + m)`
[doc: Vertex Shader Reference 6.2.2; shader HardwareSpec]. Integers up to
about 131,000 are exact. This port renormalises clip W to sixteen bits, so
its magnitudes are inside that range [ours].

### The 24-bit divide is what broke this port's 3D layer

**A clip-space depth is only as good as the difference between z and w**, and
those two are rounded to sixteen significand bits before the hardware divides
them. Two vertices whose depths differ by less than one unit in the last place
of `w` come out at *the same depth*, and no host and no emulator can see it:
both divide in 32-bit or 64-bit float.

This port sent a W-buffer frame the raw `1/W`. This game's renormalized W runs
to about 1.8 million, so `1/W` is around 5e-7, the whole frame sat a couple of
ten-millionths off the far plane, and `z` came out equal to `-w` to the last
bit. MEASURED on the console's own vertex dump (2026-09-10, B-VDUMP): thirty-six
vertices carrying **thirty-six distinct depths in the emulator's 32-bit float
collapse to two on hardware**, and **thirty-five of the thirty-six land exactly
on the value the buffer was cleared to** [ours].

It has two faces, and both were on the console at once:

* **A closed model cannot be ordered.** Its front no longer hides its own back,
  so it draws as scattered triangles. That is the title screen.
* **A surface that ties with the cleared rear plane is REJECTED.** The frame's
  test is strictly-nearer, so a tie keeps the rear plane and the pixel comes
  out black. Thirty-five of the thirty-six dumped vertices tied.

A flat scene therefore looked *nearly* right, which is exactly why this hid for
five days behind "the model is broken".

**What the collapse did NOT explain, and I first said it did:** the one-pixel
black columns in the overworld. G-SPAN (the fix) cleaned the title model and
left them. The overworld is Z-buffered with a raw depth range of 0.89 to 0.95,
nowhere near the clear, so no tie was ever possible there. They were the
sub-pixel gaps between unshared map edges described under Rasterization,
closed the same evening by the half-pixel expansion.

The fix is not a smaller near/far ratio: `1/W` is linear in screen space, so
**any increasing affine map of it interpolates identically and orders
identically**. The renderer measures the frame's own depth range and spreads it
across the buffer (`pica3d_depth_span()`), which is free. Keep the near plane
where `z` is *smallest*: a small `z` keeps all sixteen of its significand bits,
and `z` near `-w` keeps almost none.

**Clipping differs from OpenGL in Z only.** The PICA clips z between 0 and
-Wc, where GL clips -Wc to Wc; X is still clipped -w to w
[doc: Basic Graphics 8.4, 10.2, 15.9]. `pica3d_vertex()` emits
`z = (depth - 1) * w`, which is exactly the PICA's range [ours].

**Clipping accuracy degrades with a large near/far ratio**, because the
conversion is 24-bit float; keep the ratio small or keep polygons off the
far plane [doc: Basic Graphics 10.2].

### Rasterization -- and this contradicts what tasks 11.16 and 11.19 assumed

> The centre of the pixel `(x + 0.5, y + 0.5)` must lie inside the polygon.
> By the **lower-left rule** a fragment is generated if the lower or left
> edge passes through the pixel centre, and not if the upper or right edge
> does. [doc: Basic Graphics 10.5, with a worked example at vertices
> (5.5, 0.5), (5.5, 5.5), (0.5, 5.5)]

11.16 and 11.19 chose this port's sample offset from Azahar's rule, whose
own source says the bias rule is assumed for this chip. **Redo that work
from the paragraph above.** The example is a ready-made unit test.

`GL_SUBPIXEL_BITS` "is always 0" [doc: api/gl/glGetIntegerv]. No document
in the archive states a 12.4 or any other sub-pixel format for vertex or
window coordinates; the emulator's quantisation is unconfirmed.

**Measured against that rule, 2026-09-10 [ours]:**

* With every edge exactly on the pixel centres (`half=0.5`) the console
  dropped the picture's entire top row: 325 black pixels on row 0. That is
  the rule above excluding an upper edge through the centre, seen whole.
* **The DS fills the whole run an edge crosses inside a row; the PICA
  samples the centre.** This game's map has triangles whose edges nearly
  coincide without being shared, and a pixel whose centre falls in the
  sliver between them is drawn by the DS and by nothing on the PICA. On
  the console's own dump pair, plain centre sampling on the host
  reproduces the console's black pixels (49,150 of 49,152 agree;
  `3ds/tests/layer_edges.py`): each is a centre 0.01 to 0.2 px outside two
  edges on the same side. **Half a pixel of expansion per edge closes
  them** (owner: "totally fixed" at the 1/4 offset with `expand`), while no
  sample offset without it did, and August's 15/32 with it still left one
  column. The emulator never drew the columns, which is why 11.16 turned
  the expansion off on its pixel diff; it is on.

### Vertex buffers

* A buffer the GPU reads directly must be in **device memory** -- the part
  of main memory whose addresses peripherals may use [doc: Advanced 3].
* When the CPU updates such a buffer without calling a GL function, the
  application must publish the update itself [doc: Advanced 3.2]. This
  port's `GSPGPU_FlushDataCache` over the written range is that step
  [ours].
* The GPU **burst-reads up to 256 bytes and at least 16 bytes at a time**,
  so it reads past the tail; flush a range rounded up to 16 bytes
  [doc: Basic Graphics 15.7.1].
* Placement rules [doc: Basic Graphics 6.8]: every attribute aligned to
  its own type's size; stride a multiple of the structure's largest type;
  padding, if any, runs to the second-closest 4-byte boundary. This port's
  ten-float, forty-byte vertex satisfies all three [ours].
* Register 0x0200 holds `physical address / 16`, so the low four bits of a
  buffer's address are dropped by the base and must be carried in each
  array's offset [doc: Advanced 8.8.1.9].
* VRAM is faster than main memory for vertex data, and **splitting buffers
  between the two performs like main memory alone** [doc: Basic 15.5].

### The index-array offset erratum (open question for this port)

For a draw issued the way `glDrawArrays` issues one, register 0x0227's
`INDEX_ARRAY_OFFSET` must be **0x20 rather than 0** when

    count >  0x10 : ((count - 0x10) * 2 + physbase) & 0xFFF >= 0xFE0
    count <= 0x10 :                       physbase  & 0xFFF >= 0xFE0

[doc: Advanced 8.8.19.1, whose "more precisely" note says the offset field
itself enters the expression, so any offset that takes it below 0xFE0
serves, not only 0x20]. Nintendo's own GL had this wrong twice; a changelog
entry reads "models were not being displayed correctly ... when drawing
using the glDrawArrays function while using the vertex buffer".
**citro3d writes 0x80000000 unconditionally**, so the field is always zero,
and an emulator that does not model the index generator draws the same
command list correctly. **Measured 2026-09-10: zero hits on the owner's
console over four builds, and the corrected build drew the same picture --
not this port's fault.**

This port counts the condition (`p3d-idx draws N hits M fix F base ADDR`)
and `p3d.txt = idxfix` issues the affected draws with the field set. On the
emulator: 116,824 draws, **0 hits**, base `207D6700` [emu]. The condition
depends on the physical address, which differs on hardware, so **the
console's own `p3d-idx` line is what settles it.**

### Documented hardware faults

| fault | effect | status |
|---|---|---|
| Small polygon with its right edge near window x = 0 | its x wraps to 1023 and pixels are generated from 0 to 1023 **regardless of the render region's width**, corrupting memory past the buffer. A scissor prevents the corruption at no GPU cost; a four-instruction vertex-shader snap prevents the lines [doc: Basic 15.9] | `p3d.txt = scissor` exists; unverified on hardware |
| Viewport wider than 1023 | whole polygons are dropped [doc: Basic 10.3.1.1] | ours are 400x240 and 256x256 [ours] |
| Viewport taller than 1016 | **the GPU stops responding**; a scissor does not help [doc: Basic 10.3.1.1, api/gl/glViewport] | not applicable |
| Viewport origin not a multiple of 4 | performance halves (even) or thirds (odd) [doc: api/gl/glViewport] | ours is 0,0 [ours] |
| Early depth test with a viewport offset | the offset is not applied to the read, and a failing pixel discards its whole 8x8 block [doc: Advanced 2.1.5] | early depth unused |
| Framebuffer over 262,128 pixels | block-address 0x3FFF noise after a cache-tag clear [doc: Basic 15.8] | ours are smaller [ours] |
| Padding elements in a vertex load array | **the GPU hangs** [doc: SDK changelog 138-10] | ours has no padding [ours] |
| Unused load-array elements not zeroed | GPU hang, hardware state 0x00000100 [doc: Basic 15.12.1] | citro3d's responsibility |
| CPU writing a vertex buffer while the GPU reads it | hang, state 0x00011303 and others [doc: Basic 15.12.1] | the frame-open rule (11.10) exists for this [ours] |
| A clip-space depth whose z and w agree to sixteen significand bits | every such vertex lands on one depth; a closed model draws its own back over its own front | fixed by the frame depth span, above [ours] |
| Two triangle edges that nearly coincide without a shared vertex | a pixel centre in the sliver between them is drawn by neither; the DS's run fill hid it | half a pixel of expansion per edge, on by default [ours] |

`GL_POINTS` and the line primitives do not exist; points and lines must
come from a geometry shader [doc: Basic 15.2].

### A pairing that hangs this port's GPU -- now explained by the manual

Drawing letterbox text as plain triangles on a frame where the compositor
has used the geometry program hangs the console at the second game frame
(`where blit`), while the emulator runs thousands of frames of the same
binary [ours, 2026-09-10]. The manual names it twice:

* **Hang state `0x00007300`** in the hang table [doc: Basic 15.12.1, Table
  15-7]: "register 0x0289 set to use the geometry shader, but a vertex
  shader that does not use the geometry shader was executed." That is
  exactly the sequence: bind the rectangle program (geometry shader on),
  then bind a plain program and draw.
* **Switching the geometry stage needs dummy commands** [doc: Advanced
  8.8.20.12]: before changing register 0x0229 bits [1:0], ten dummy writes
  to 0x0251 and thirty to 0x0200; thirty more to 0x0200 after. libctru's
  `shaderProgramConfigure()` emits a bare masked write and the port
  crosses that boundary twice a frame. An emulator has no pipeline to
  drain, so it never hangs.

Fix candidates, untested: force the geometry-stage registers on every
switch back, or emit the dummy writes around the toggle (seventy free
commands), or never mix the two programs in one frame. Until one is proven
on the console, never draw text over a composed frame.

The GPU's hardware state is readable as one 32-bit word whose every bit is
documented (which stage is busy, FIFO underruns per screen, the geometry
stage's enable) [doc: Basic 4.1.10, `NN_GX_CMDLIST_HW_STATE`]; it is the
diagnostic the hang table keys on and a sampling profiler for the PICA.
libctru has no call for it; `GSPGPU_ReadHWRegs` may reach the register.

## 3. The second core

* Reserve 5 to 30 percent with the CPU-time-limit call **before** creating
  a thread on core 1; the limit cannot be returned to zero afterwards
  [doc: System 9.1.1, System Programming Guide 5.6].
* Time is granted **from the start of every 2 ms interval**, so 30 percent
  is 0.6 ms per 2 ms, roughly 10 ms per 33 ms frame [doc].
* **The system loses the slice whether the application uses it or not**,
  and wireless and other system work slows accordingly [doc].
* Suitable work is regular and completely CPU-bound; **generating GPU
  commands is named explicitly**. Command requests for a *running* command
  list must still be issued from core 0 [doc: Performance Tips 8].
* **Core 0 is never time-sliced**: scheduling is by priority only, so a
  same-priority helper on core 0 runs only when the frame thread blocks
  [doc: System Programming Guide 5.3]. Core 1's grant is **the first
  (A/100) x 2 ms of every 2 ms**, unsynchronised with frames, and the
  high-priority GPU and DSP service threads interrupt it and extend it
  [doc: SPG 5.6.4] -- which is why 80% doubled the PICA's span here.
* Verified here: this console refused 89 percent and granted 80, which is
  beyond the documented ceiling; at 80 the PICA's own span doubled and the
  CPU began waiting on it, because the GPU's service thread lives on that
  core [ours]. The port now asks for 30 at most and starts no thread unless
  `core1.txt` asks.

## 4. Performance, as documented

The archive gives almost no absolute timings. What it gives is a ranking.

* **Main-memory contention is the CPU's problem.** Data the GPU reads
  directly should go in VRAM so the CPU's own memory work is not starved
  [doc: Performance Tips 4.4.1]. **The arbiter's default already favours
  the CPU** (mode 1, boot value `0x205`), and mode 2 (`0x203`) raises that
  further [doc: api/nn/gx/CTR/SetMemAccessPrioMode; Basic 3.5.2 Table 3-17;
  the SDK's `gx_Misc.h`] -- an earlier version of this line said the GPU
  wins by default, which the studies corrected. libctru has no binding;
  the SDK sends **GSP IPC header `0x00100040` with the mode word** --
  command 0x10, read out of the SDK's own `gxlow_GpuClient.o` (r1 = 0x10,
  r2 = 1, r3 = 0 into the header builder) and consistent with libctru,
  whose perf-log call is 0x11. Mode 2's one documented hazard is LCD line
  noise when the display buffer is in main memory. **Since 2026-09-11
  `3ds_sys.c` asks `gfxInit()` for VRAM framebuffers and sends mode 2 only
  when it got them** (`linearfb` and `noprio` in sys.txt are the old
  state); until then `gfxInitDefault()` had put them in main memory. Both
  are unpriced on the console [ours].
* **The PICA's memory-access counters are readable**: eighteen free-running
  counters at register offset `0x400078` through `GSPGPU_ReadHWRegs`,
  split by VRAM bank, texture, vertex, depth, colour and each LCD's
  display-buffer read [doc: api/nn_gx/nngxGetProfilingResult; the SDK's
  `libgles2`]. Not to be read mid-command-list.
* **Rebuilding commands every frame is the named CPU cost.** Command
  caches and command-buffer jumps let the GPU re-read a buffer with no CPU
  work at all [doc: Performance Tips 4.2.3 to 4.2.5]. This port rebuilds
  about 5,000 vertices a frame at 13 to 18 ms on hardware [ours]; static
  backgrounds are the obvious candidate.
* **`glClear` costs two command requests and a large CPU load**; drawing a
  background model instead is the documented alternative [doc: 4.6.1].
* Batch buffer updates into one call a frame; the per-call overhead is
  fixed and two small calls cost about what one whole-region call does
  [doc: 4.4.11].
* The GPU's internal bus is about twice the main bus; the main bus is the
  limit whenever data crosses [doc: 9.3.5].
* Vertex cache: 32 entries, LRU, flushed on every indexed draw [doc:
  4.4.2]. Texture cache: 256 B L1 per unit, 8 KB L2 shared [doc: 4.4.6].
* Nintendo's CPU-bound decision tree reduces **state changes and draws**,
  not vertices; vertex count sits on the GPU branch [doc: Figure 9-1].

## 5. What this port has measured on the console

Numbers live in `3ds/MEASURED.md`. The shape, as of 2026-09-10: the title
runs at 33 to 36 ms and Twinleaf at 118 to 162, the frame is CPU-bound, and
the PICA takes 4 to 11 ms and is never waited on.

The 3D layer's shards were the depth collapse above, found 2026-09-10 by a
six-build card: one hardcoded triangle drew **pixel-identical to the
emulator**, so the port drives the PICA correctly; the reference build's own
layer dump showed the **overworld drawn correctly** while the title's model
sharded; and the vertex dump gave the numbers that made the collapse
reproducible on a build machine.
