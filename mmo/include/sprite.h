#ifndef PLATREVAMP_SPRITE_H
#define PLATREVAMP_SPRITE_H
/* sprite.h — which picture a species has, and where this client runs out of them.
 *
 * The server names a Pokemon by id. Drawing it means finding two members of a
 * NARC archive — one of tiles, one of a palette — and which two is arithmetic
 * the engine writes out longhand in BuildPokemonSpriteTemplate: a default arm
 * that indexes pl_pokegra six members to the species, and fourteen special cases
 * that send the multi-form species to pl_otherpoke with a base each. That
 * arithmetic is generated into sprite_index.gen.h and answered here.
 *
 * THE INTERESTING HALF IS WHERE IT STOPS. On the cartridge, pl_pokegra holds
 * 494 species, the two egg slots aside, because the game it was built for had
 * 493 of them. A runtime overlay can grow that archive — species 496 is six
 * members at 2976..2981, and the cook fills 2964..2975 so the overlay names no
 * hole — and this client locates an id past BAD_EGG only when that live count
 * actually holds its last member. A server that names a species neither the
 * cartridge nor the overlay serves is naming content that has no picture, and
 * no amount of index arithmetic invents one. Neither does retail: the 31914
 * client reads its Pokemon graphics out of the GBA ROMs a player supplies —
 * it ships offset tables for nine FireRed and Emerald builds and no Pokemon
 * art of its own — so it draws fewer species than this engine does, not more.
 * mmo/docs/ASSETS.md is the register.
 *
 * SO THIS REFUSES, AND THE ENGINE ONLY CLAMPS. Its icon path bounds the species
 * and says nothing: PokeIconSpriteIndex clamps anything past the national dex to
 * SPECIES_NONE, so a Gen 5 species in a party silently draws as the placeholder.
 * Its battle-sprite path used to bound it not at all —
 * BuildPokemonSpriteTemplate(494) computed member 2964 of an archive with 2964
 * members, and the read after it was guarded by one assertion this port had
 * discarded. That was unreachable while both halves stopped at the same species,
 * and stopped being so on 2026-08-30 when the server's table grew to Black's
 * 649, so a patch on src/pokemon.c now asks platrevamp_sprite_undrawable first and
 * clamps to SPECIES_NONE the way the icon path always did. A clamp is still not
 * an answer, which is why this file refuses instead of doing the same; what it
 * is, is not a read off the end. Both were measured in the running port, not
 * read off the names — tests/sprite_oracle_test.sh is the measurement.
 *
 * The trap contract is idmap.h's and display.h's. Every entry point either
 * answers or returns non-zero and, when `why` is non-NULL, points `*why` at a
 * static reason string; on success `*why` is set to NULL. There is no third
 * branch and no substituted placeholder: a client that quietly draws Bulbasaur
 * for a species it does not have is a bug that reaches a player, and one that
 * refuses is a bug that reaches a log. */
#include "mmo.h"

/* The two archives the engine draws Pokemon out of. Their names are the ROM's:
 * poketool/pokegra/pl_pokegra.narc and .../pl_otherpoke.narc. */
enum mmo_sprite_archive {
    MMO_SPRITE_ARCHIVE_POKEGRA = 0,
    MMO_SPRITE_ARCHIVE_OTHERPOKE = 1
};

/* One resolved picture: two members of one archive. */
typedef struct {
    int archive;   /* enum mmo_sprite_archive */
    int character; /* the member holding the tiles */
    int palette;   /* the member holding the palette */
    /* The engine splotches Spinda's front sprite from its personality value.
     * This says the caller must do that; it is not a second archive member. */
    int spinda_spots;
} mmo_sprite_ref;

/* The faces the engine numbers, and it does not number them 0 and 1: the back
 * sprite is 0 and the front is 2, because both arms of the arithmetic use the
 * value itself. Pass one of these, not a boolean. */
#define MMO_SPRITE_FACE_BACK_ID  0
#define MMO_SPRITE_FACE_FRONT_ID 2

/* Genders in the engine's own numbering, which is what the wire's gender byte
 * is mapped onto elsewhere in this client. Only "is it female" reaches the
 * arithmetic — male and genderless share a sprite. */
#define MMO_SPRITE_GENDER_MALE_ID   0
#define MMO_SPRITE_GENDER_FEMALE_ID 1
#define MMO_SPRITE_GENDER_NONE_ID   2

/* The last species this client has a picture for. On the cartridge that is
 * 493 (pl_pokegra) plus the two egg slots after it; an overlay that grew
 * pl_pokegra past 2964 members raises it to the last complete default-arm
 * id the live count holds. A species id past MMO_SPRITE_BAD_EGG_ID is not
 * drawable unless that count covers species*6+5. */
int mmo_sprite_species_max(void);
#define MMO_SPRITE_EGG_ID     494
#define MMO_SPRITE_BAD_EGG_ID 495
/* Cartridge pl_pokegra FAT. The live count starts here and grows with an
 * overlay; it never shrinks below it. */
#define MMO_SPRITE_POKEGRA_ROM_MEMBERS 2964
/* Six of those a species; and height.narc seats each sheet with one byte per
 * (face, gender), four a species over the same 494. sprite.c holds the six
 * to sprite_index.gen.h's stride. */
#define MMO_SPRITE_POKEGRA_PER_SPECIES 6
#define MMO_SPRITE_HEIGHT_PER_SPECIES 4
#define MMO_SPRITE_HEIGHT_ROM_MEMBERS 1976

int mmo_sprite_pokegra_members(void);
void mmo_sprite_set_pokegra_members(int members);

/* How many forms the engine will draw for a species: 1 for almost all of them,
 * 28 for Unown, 18 for Arceus. Traps (returns -1) on a species with no picture,
 * so this is also the cheapest "can this be drawn at all" question. */
int mmo_sprite_form_count(int species, const char **why);

/* The picture, or a refusal. Returns 0 and fills `out` on success; returns -1
 * and sets `*why` otherwise. A form past what the engine draws for that species
 * is a refusal HERE and a silent clamp to form 0 in the engine — see sprite.c,
 * which explains why this client does not reproduce that. */
int mmo_sprite_locate(int species, int form, int gender, int shiny, int face,
                      mmo_sprite_ref *out, const char **why);

#endif /* PLATREVAMP_SPRITE_H */
