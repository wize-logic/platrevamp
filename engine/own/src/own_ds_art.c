#include "own_ds_art.h"

#include <stdlib.h>
#include <string.h>

#include "own_unpack.h"

/* ---- reading ------------------------------------------------------------- */

/* A file's one useful block. Reads past the end give 0 and are remembered. */
struct block {
    const uint8_t *bytes;
    size_t size;
    bool short_of;
};

static bool has(struct block *b, size_t at, size_t size)
{
    if (at <= b->size && size <= b->size - at) {
        return true;
    }
    b->short_of = true;
    return false;
}

static uint32_t read16(struct block *b, size_t at)
{
    return has(b, at, 2) ? (uint32_t)(b->bytes[at] | b->bytes[at + 1] << 8) : 0;
}

static uint32_t read32(struct block *b, size_t at)
{
    return read16(b, at) | read16(b, at + 2) << 16;
}

static int signed16(uint32_t value)
{
    return (int)(value ^ 0x8000) - 0x8000;
}

#define TOO_SHORT "the file ends early"
#define NO_MEMORY "too much memory"

/* The block called `name` of a file called `kind`, both as their bytes stand. */
static const char *find_block(const void *file, size_t size, const char *kind, const char *name, struct block *out)
{
    struct block whole = { file, size, false };
    size_t at = read16(&whole, 12);
    int blocks = (int)read16(&whole, 14);

    if (size < 16 || memcmp(file, kind, 4) != 0) {
        return "the file is of another kind";
    }
    for (int i = 0; i < blocks && has(&whole, at, 8); i++) {
        size_t length = read32(&whole, at + 4);

        if (memcmp(whole.bytes + at, name, 4) == 0) {
            /* Some files count a block shorter than it is, so what comes after
             * it in the file is its to read. */
            *out = (struct block) { whole.bytes + at + 8, size - at - 8, false };
            return NULL;
        }
        if (length < 8) {
            break;
        }
        at += length;
    }
    return "the file has none of the part it is for";
}

/* ---- tiles and colours --------------------------------------------------- */

const char *own_ds_load_sheet(const void *file, size_t size, struct own_sheet *out, int *bits)
{
    struct block b;
    const char *problem = find_block(file, size, "RGCN", "RAHC", &b);
    uint8_t *pixels;
    size_t from, length;
    int wide, tiles;
    bool deep, as_picture;

    if (problem != NULL) {
        return problem;
    }
    wide = (int)read16(&b, 2);
    deep = read32(&b, 4) == 4;
    /* The low byte: tiles one after another, or rows of pixels right across. */
    as_picture = (read32(&b, 12) & 0xFF) == 1;
    length = read32(&b, 16);
    from = read32(&b, 20);
    tiles = (int)(length / (deep ? 64 : 32));
    if (b.short_of || !has(&b, from, length)) {
        return TOO_SHORT;
    }
    if (tiles == 0 || (as_picture && (wide == 0 || wide == 0xFFFF || tiles % wide != 0))) {
        return "the tiles have no size";
    }
    if ((pixels = malloc((size_t)tiles * OWN_TILE_BYTES)) == NULL) {
        return NO_MEMORY;
    }
    if (as_picture) {
        for (int i = 0; i < tiles * OWN_TILE_BYTES; i++) {
            int x = i % (wide * OWN_TILE_SIZE), y = i / (wide * OWN_TILE_SIZE);
            int tile = y / OWN_TILE_SIZE * wide + x / OWN_TILE_SIZE;
            uint8_t byte = b.bytes[from + (deep ? i : i / 2)];

            pixels[tile * OWN_TILE_BYTES + y % OWN_TILE_SIZE * OWN_TILE_SIZE + x % OWN_TILE_SIZE]
                = deep ? byte : i % 2 ? byte >> 4 : byte & 15;
        }
    } else {
        for (int i = 0; i < tiles; i++) {
            own_unpack_tile(b.bytes + from + (size_t)i * (deep ? 64 : 32), deep, pixels + (size_t)i * OWN_TILE_BYTES);
        }
    }
    *out = (struct own_sheet) { tiles, pixels };
    *bits = deep ? 8 : 4;
    return NULL;
}

const char *own_ds_load_palette(const void *file, size_t size, struct own_palette *out)
{
    struct block b;
    const char *problem = find_block(file, size, "RLCN", "TTLP", &b);
    own_color *colors;
    size_t from, count;

    if (problem != NULL) {
        return problem;
    }
    count = read32(&b, 8) / 2;
    from = read32(&b, 12);
    if (b.short_of || from >= b.size) {
        return TOO_SHORT;
    }
    if (count > (b.size - from) / 2) {
        count = (b.size - from) / 2;
    }
    if (count == 0) {
        return "the palette has no colours";
    }
    if ((colors = malloc(count * sizeof *colors)) == NULL) {
        return NO_MEMORY;
    }
    for (size_t i = 0; i < count; i++) {
        colors[i] = own_unpack_color((uint16_t)read16(&b, from + i * 2));
    }
    *out = (struct own_palette) { (int)count, colors };
    return NULL;
}

/* ---- frames -------------------------------------------------------------- */

struct own_part own_ds_part(const uint16_t settings[3], int spacing)
{
    /* In tiles, by shape and then size; the fourth shape is no shape. */
    static const uint8_t WIDE[] = { 1, 2, 4, 8, 2, 4, 4, 8, 1, 1, 2, 4, 1, 1, 1, 1 };
    static const uint8_t HIGH[] = { 1, 2, 4, 8, 1, 1, 2, 4, 2, 4, 4, 8, 1, 1, 1, 1 };
    const int size = settings[0] >> 14 << 2 | settings[1] >> 14, mode = settings[0] >> 10 & 3;
    const bool deep = settings[0] >> 13 & 1, turns = settings[0] >> 8 & 1;

    return (struct own_part) {
        .x = ((settings[1] & 511) ^ 256) - 256, .y = ((settings[0] & 255) ^ 128) - 128,
        .tile = (settings[2] & 1023) * spacing / (deep ? 64 : 32), .cols = WIDE[size], .rows = HIGH[size],
        .palette = settings[2] >> 12, .deep = deep,
        .flip_x = settings[1] >> 12 & 1, .flip_y = settings[1] >> 13 & 1,
        .turns = turns, .roomy = turns && (settings[0] >> 9 & 1),
        .priority = settings[2] >> 10 & 3,
        .mode = mode == 1 ? OWN_SPRITE_MIXES : mode == 2 ? OWN_SPRITE_CLIP : OWN_SPRITE_PLAIN,
        .blocky = settings[0] >> 12 & 1
    };
}

const char *own_ds_load_frames(const void *file, size_t size, struct own_frames *out)
{
    struct block b;
    const char *problem = find_block(file, size, "RECN", "KBEC", &b);
    struct own_frame *frames;
    struct own_part *parts;
    int count, layout, total = 0, used = 0;
    size_t first, stride, settings, moves;

    if (problem != NULL) {
        return problem;
    }
    count = (int)read16(&b, 0);
    stride = read16(&b, 2) & 1 ? 16 : 8; /* with the frame's edges, or without */
    first = read32(&b, 4);
    layout = (int)read32(&b, 8);
    moves = read32(&b, 12);
    settings = first + count * stride;
    if (count == 0) {
        return "the file has no frames";
    }
    if (layout < 0 || layout > 3) {
        return "the frames are for tiles laid out as a picture";
    }
    for (int i = 0; i < count; i++) {
        total += (int)read16(&b, first + i * stride);
    }
    /* A file that claims more parts than it has bytes for must not have us
     * make room for them. */
    if (b.short_of || (size_t)total * 6 > b.size) {
        return TOO_SHORT;
    }
    /* One piece of memory, the parts after the frames. */
    if ((frames = calloc(1, count * sizeof *frames + total * sizeof *parts)) == NULL) {
        return NO_MEMORY;
    }
    parts = (struct own_part *)(frames + count);
    for (int i = 0; i < count; i++) {
        const int n = (int)read16(&b, first + i * stride);
        const size_t from = settings + read32(&b, first + i * stride + 4);
        /* A frame whose tiles were to be copied in as it came up counts from
         * where they are copied from. */
        const size_t base = moves == 0 ? 0 : read32(&b, moves + read32(&b, moves + 4) + (size_t)i * 8);

        frames[i] = (struct own_frame) { n, parts + used };
        for (int p = 0; p < n; p++) {
            uint16_t three[3];
            struct own_part *part = &parts[used++];

            for (int s = 0; s < 3; s++) {
                three[s] = (uint16_t)read16(&b, from + p * 6 + s * 2);
            }
            *part = own_ds_part(three, 32 << layout);
            part->tile += (int)(base / (part->deep ? 64 : 32));
        }
    }
    if (b.short_of) {
        free(frames);
        return TOO_SHORT;
    }
    *out = (struct own_frames) { count, frames };
    return NULL;
}

/* ---- animations ---------------------------------------------------------- */

static int step_ticks(const void *of, int step)
{
    return ((const struct own_anim *)of)->step[step].ticks;
}

struct own_timeline own_anim_timeline(const struct own_anim *anim)
{
    return (struct own_timeline) { anim->mode, anim->steps, anim->again, step_ticks, anim };
}

/* Where the marks of an animation's steps are, or 0. */
static size_t find_marks(struct block *b, size_t extra, int anim)
{
    size_t anims;

    if (extra == 0 || read32(b, extra) != 0x55414154 /* "TAAU" */ || anim >= (int)read16(b, extra + 8)) {
        return 0;
    }
    anims = extra + 8 + read32(b, extra + 12) + (size_t)anim * 12;
    return extra + 8 + read32(b, anims + 8);
}

static struct own_step read_step(struct block *b, size_t frame, size_t contents, int kind)
{
    const size_t at = contents + read32(b, frame);
    struct own_step s = { .ticks = (int)read16(b, frame + 4), .frame = (int)read16(b, at) };

    s.pose.scale_x = s.pose.scale_y = 4096;
    if (kind == 1) {
        s.pose.turns = true;
        s.pose.turn = (uint16_t)read16(b, at + 2);
        s.pose.scale_x = (int32_t)read32(b, at + 4);
        s.pose.scale_y = (int32_t)read32(b, at + 8);
        s.pose.x = signed16(read16(b, at + 12));
        s.pose.y = signed16(read16(b, at + 14));
    } else if (kind == 2) {
        s.pose.x = signed16(read16(b, at + 4));
        s.pose.y = signed16(read16(b, at + 6));
    }
    return s;
}

const char *own_ds_load_anims(const void *file, size_t size, struct own_anims *out)
{
    struct block b;
    const char *problem = find_block(file, size, "RNAN", "KNBA", &b);
    struct own_anim *anims;
    struct own_step *steps;
    size_t first, frames, contents, extra;
    int count, total = 0, used = 0;

    if (problem != NULL) {
        return problem;
    }
    count = (int)read16(&b, 0);
    first = read32(&b, 4);
    frames = read32(&b, 8);
    contents = read32(&b, 12);
    extra = read32(&b, 20);
    if (count == 0) {
        return "the file has no animations";
    }
    for (int i = 0; i < count; i++) {
        const size_t at = first + (size_t)i * 16;
        const uint32_t mode = read32(&b, at + 8);

        if (!b.short_of && (read16(&b, at) == 0 || mode < 1 || mode > 4 || (read32(&b, at + 4) & 0xFF) > 2)) {
            return "an animation is of no known kind";
        }
        total += (int)read16(&b, at);
    }
    if (b.short_of || (size_t)total * 8 > b.size) {
        return TOO_SHORT;
    }
    if ((anims = calloc(1, count * sizeof *anims + total * sizeof *steps)) == NULL) {
        return NO_MEMORY;
    }
    steps = (struct own_step *)(anims + count);
    for (int i = 0; i < count; i++) {
        const size_t at = first + (size_t)i * 16, from = frames + read32(&b, at + 12);
        const size_t marks = find_marks(&b, extra, i);
        const int n = (int)read16(&b, at);

        anims[i] = (struct own_anim) {
            .mode = (enum own_play_mode)(read32(&b, at + 8) - 1), .steps = n, .again = (int)read16(&b, at + 2),
            .step = steps + used
        };
        for (int s = 0; s < n; s++) {
            steps[used] = read_step(&b, from + (size_t)s * 8, contents, (int)(read32(&b, at + 4) & 0xFF));
            if (marks != 0) {
                steps[used].mark = read32(&b, extra + 8 + read32(&b, marks + (size_t)s * 4));
            }
            used++;
        }
    }
    if (b.short_of) {
        free(anims);
        return TOO_SHORT;
    }
    *out = (struct own_anims) { count, anims };
    return NULL;
}

/* ---- the rest ------------------------------------------------------------ */

void own_ds_free_sheet(struct own_sheet *sheet)
{
    free((void *)sheet->pixels);
    *sheet = (struct own_sheet) { 0, NULL };
}

void own_ds_free_palette(struct own_palette *palette)
{
    free((void *)palette->color);
    *palette = (struct own_palette) { 0, NULL };
}

void own_ds_free_frames(struct own_frames *frames)
{
    free(frames->frame);
    *frames = (struct own_frames) { 0, NULL };
}

void own_ds_free_anims(struct own_anims *anims)
{
    free(anims->anim);
    *anims = (struct own_anims) { 0, NULL };
}

const char *own_art_problem(const struct own_anims *anims, const struct own_frames *frames,
    const struct own_sheet *sheet, const struct own_palette *palette)
{
    for (int i = 0; i < anims->count; i++) {
        for (int s = 0; s < anims->anim[i].steps; s++) {
            if (anims->anim[i].step[s].frame >= frames->count) {
                return "an animation shows a frame that is not there";
            }
        }
    }
    for (int i = 0; i < frames->count; i++) {
        for (int p = 0; p < frames->frame[i].parts; p++) {
            const struct own_part *part = &frames->frame[i].part[p];

            if (sheet != NULL && part->tile + part->cols * part->rows > sheet->tiles) {
                return "a frame names a tile past the end of its sheet";
            }
            if (palette != NULL && part->palette * (part->deep ? 256 : 16) >= palette->colors) {
                return "a frame uses colours its palette does not have";
            }
        }
    }
    return NULL;
}
