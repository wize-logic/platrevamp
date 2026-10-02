#ifndef PC_FIELD_TEX_H
#define PC_FIELD_TEX_H

/*
 * The field's overworld texture pool, sized by the host.
 *
 * The console builds the field with 32 texture slots, two VRAM banks for
 * every 3D texture on the map (A and B, 256 KB), and one player. A host
 * that draws several players in several looks wants more of both, and the
 * engine as shipped could give it neither: the pool's id table is a
 * 32-entry array inside the billboard manager, cleared to a literal 32
 * whatever count went to TextureResourceManager_New, so a bigger pool
 * searched past its end; and a sheet the banks had no room for passed in
 * silence, because TexRes_AllocVRam never looked at the keys it got back.
 *
 * PC_FIELD_TEX_SLOTS  the pool's size, 4..128 (default 32, the console's).
 * PC_FIELD_TEX_BANKS  2 for A and B, 3 for A, B and D (default 2). D is
 *                     unassigned by the field's bank plan -- its captures
 *                     go into C -- so three banks is the hardware's own
 *                     option, 384 KB, taken up only when asked.
 * PC_TRACE_TEX        a line per field texture load, with what the
 *                     allocator has left after it.
 *
 * Defaults are the console's; every pinned digest and the oracle see the
 * engine unchanged.
 */

int pc_field_tex_slots(void);
int pc_field_tex_banks(void);

/* The id table behind the pool, as long as pc_field_tex_slots() allows.
 * bind() is called where the engine built its own array (ov5_021ED7D0) and
 * fills the table with the engine's empty mark; table() is every other
 * access. Bound to the manager by pointer. */
int *pc_field_tex_table_bind(const void *owner);
int *pc_field_tex_table(const void *owner);

/* Easy3D_Init sizes its texture manager for 256 KB whoever calls it. The
 * field arms this before its call; easy3d.c takes the answer once and hands
 * back the 384 KB size when the field has three banks, the engine's own
 * size otherwise. */
void pc_field_tex_arm_easy3d(void);
int pc_field_tex_easy3d_size(int size_256k, int size_384k);

/* A field texture load, and whether its VRAM allocations succeeded. A short
 * one is reported once per graphics id in every build; PC_TRACE_TEX reports
 * them all. */
void pc_field_tex_report(int id, unsigned tex_size, unsigned pltt_size,
                         int tex_ok, int pltt_ok);

#endif /* PC_FIELD_TEX_H */
