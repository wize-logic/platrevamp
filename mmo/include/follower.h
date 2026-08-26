/* follower.h — which picture walks behind a player.
 *
 * A follower Pokemon reaches this game as an appended overworld graphics id out
 * of a filled content package (tools/portfollow.py), and which id a party
 * member gets is HeartGold's own arithmetic rather than a lookup: a species
 * owns a run of consecutive ids, and a form or a female coat picks one out of
 * that run. The three tables the arithmetic reads are generated into
 * src/follower_index.gen.h; this is the arithmetic.
 *
 * There is no engine in here. The fused client seats the follower and the
 * standalone client can answer the same question with no ROM, which is what
 * makes tests/follower_test.c able to check every species without booting
 * anything.
 *
 * origin: engine | mmo_follower_gfx — the rule is HeartGold's
 * FollowMon_GetSpriteID (src/follow_mon.c) and the three LUTs it reads; the
 * graphics-id band and the refusals are ours.
 */
#ifndef PLATREVAMP_FOLLOWER_H
#define PLATREVAMP_FOLLOWER_H

/* The graphics id that draws this species walking, or -1 when nothing should.
 *
 * `form` is the alternate-form id (0 for the ordinary one), `gender` is
 * GENDER_MALE / GENDER_FEMALE as the engine numbers them, and `shiny` picks the
 * second band, which is the same art read through the sequence that selects the
 * shiny palette.
 *
 * WHERE THIS REFUSES AND HEARTGOLD DOES NOT. `FollowMon_GetSpriteID` answers a
 * species it has never heard of with Bulbasaur's sprite, and a form past the
 * species' own count with form 0. The first is not an answer a
 * server-authoritative client can use — a species the package does not carry
 * would walk as a Bulbasaur and nothing would say so — so it is -1 here. The
 * second IS kept, because a form out of range is the engine's own routine
 * clamp and a wrong form is a smaller lie than no follower at all.
 */
int mmo_follower_gfx(int species, int form, int gender, int shiny);

/* The number of species this build's table covers, so a caller can say why it
 * was refused without reading the generated header. */
int mmo_follower_species_max(void);

/* The first graphics id of the follower band, which is what a filled package
 * allocates from. A caller that wants to know whether a graphics id is a
 * follower at all compares against this and the count. */
int mmo_follower_gfx_base(void);
int mmo_follower_gfx_count(void);

#endif /* PLATREVAMP_FOLLOWER_H */
