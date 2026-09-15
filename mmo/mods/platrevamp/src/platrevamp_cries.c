/*
 * platrevamp_cries.c -- a ported species' cry, played as the wave it is.
 *
 * Both games shelve a cry at BANK/WAVEARC index = the species number;
 * Platinum's shelf stops at 493 and the engine clamps everything past it
 * to Bulbasaur's (sound_playback.c). Black's shelf runs to 649, and
 * tools/portcries.py decodes those 156 waves to PCM16 and packs them into
 * the imports package as one file, because appending banks to
 * pl_sound_data.sdat would make a third writer on a single-file claim the
 * hgss package and every composed soundtrack already contend for.
 *
 * Playback is the engine's own recorded-Chatot door: Sound_PlayWaveOut
 * takes a raw buffer (src/sound_chatot.c is the template), so the cry
 * rides a channel the DS driver mixes like any other -- pan and volume
 * arrive exactly as Sound_PlayPokemonCryEx was given them. What this does
 * not do: the echo/pinch variants' second channel, and the "cry playing"
 * answer the sequence player would give -- a wave neither starts nor
 * blocks a sequence, which is the recorded Chatot cry's own behaviour.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sound.h"
#include "sound_system.h"
#include "sound_playback.h"
#include "constants/heap.h"

#include "../../../include/endpoint.h"
#include "../../../include/species_port.h"

#define CRIES_MAGIC "OCRY"

struct cry_row {
    unsigned short species;
    unsigned short rate;
    unsigned int samples;
    unsigned int offset;
    unsigned int pad;
};

static FILE *s_file;
static struct cry_row *s_rows;
static int s_nrows = -1; /* -1: not looked yet; 0: looked, nothing there */
/* GUEST-ADDRESSED ON PURPOSE, sized for the largest cry the pack holds
 * (46,968 bytes measured): SOUNDxSAD keeps 27 bits, so a wave the SPU
 * plays must live at a guest address (pc_spu.c, decision 17). A host
 * malloc and this image's own .bss both mixed as SILENCE; the port's
 * guest window is the allocator made for exactly this wall. */
#define CRY_BUFFER_SAMPLES 24576
static short *s_pcm;

static void bind_once(void)
{
    const char *dir = getenv("PC_MODS_DIR");
    char path[1024];
    unsigned char head[8];
    int n;

    if (s_nrows >= 0) {
        return;
    }
    s_nrows = 0;
    if (dir == NULL || dir[0] == '\0') {
        return;
    }
    snprintf(path, sizeof path, "%s/imports/cries.bin", dir);
    s_file = fopen(path, "rb");
    if (s_file == NULL) {
        printf("platrevamp: no ported cries (%s); species past %d keep the "
               "engine's stand-in\n", path, mmo_species_port_max());
        return;
    }
    if (fread(head, 1, sizeof head, s_file) != sizeof head
            || memcmp(head, CRIES_MAGIC, 4) != 0) {
        fclose(s_file);
        s_file = NULL;
        printf("platrevamp: cries.bin is not a cry pack; ignored\n");
        return;
    }
    n = head[4] | (head[5] << 8);
    s_rows = malloc(sizeof *s_rows * (unsigned)n);
    if (s_rows == NULL
            || fread(s_rows, sizeof *s_rows, (size_t)n, s_file) != (size_t)n) {
        free(s_rows);
        s_rows = NULL;
        fclose(s_file);
        s_file = NULL;
        return;
    }
    {
        extern void *pc_guest_window_alloc(unsigned int bytes, const char *what);

        s_pcm = pc_guest_window_alloc(CRY_BUFFER_SAMPLES * 2u, "ported cries");
    }
    if (s_pcm == NULL) {
        s_nrows = 0;
        printf("platrevamp: no guest room for a cry buffer; cries stay the stand-in\n");
        return;
    }
    s_nrows = n;
    printf("platrevamp: %d ported cries bound\n", n);
}

/* The debug door the other prompts have: PLATREVAMP_CRY=<species> plays that
 * cry once the field settles, so a headless run can put a cry on the ring
 * with nobody in a battle. A vanilla species goes through the engine's own
 * sequence path, which is the positive control. */
void platrevamp_cries_debug_tick(int settled)
{
    static int done;
    const char *want = platrevamp_dev_env("PLATREVAMP_CRY");
    int species;

    if (done || !settled || want == NULL || want[0] == '\0')
        return;
    done = 1;
    species = atoi(want);
    printf("platrevamp: debug cry %d\n", species);
    Sound_PlayPokemonCryEx(POKECRY_NORMAL, (u16)species, 0, 127,
                           HEAP_ID_FIELD2, 0);
}

/* Play the fill's cry for a species past the engine's shelf. 1 when the wave
 * is on its way; 0 sends the caller back to its own clamp. */
int platrevamp_cry_play(int species, int pan, int volume)
{
    const struct cry_row *row = NULL;
    WaveOutParam param;
    u8 *primary;
    /* The engine asks with its own id -- Victini and Snivy live at 650 and
     * 651 past the egg slots -- and the pack is keyed by the wire's, which
     * is also Black's own shelf order. One map exists for exactly this. */
    int wire = mmo_species_port_wire_id(species);
    int i;

    bind_once();
    for (i = 0; i < s_nrows; i++) {
        if (s_rows[i].species == wire) {
            row = &s_rows[i];
            break;
        }
    }
    if (row == NULL || s_file == NULL) {
        if (s_nrows > 0)
            printf("platrevamp: no ported cry for species %d (wire %d)\n", species, wire);
        return 0;
    }
    if (row->samples > (unsigned)CRY_BUFFER_SAMPLES) {
        printf("platrevamp: cry %d is %u samples, past the %u this buffer holds\n",
               species, row->samples, (unsigned)CRY_BUFFER_SAMPLES);
        return 0;
    }
    if (fseek(s_file, (long)row->offset, SEEK_SET) != 0
            || fread(s_pcm, 2, row->samples, s_file) != row->samples) {
        return 0;
    }

    /* The channel the recorded Chatot cry uses, taken the way
     * Sound_PlayPokemonCryEx takes it: stop and free whatever holds it. */
    primary = SoundSystem_GetParam(SOUND_SYSTEM_PARAM_WAVE_OUT_PRIMARY_ALLOCATED);
    if (*primary == TRUE) {
        Sound_StopWaveOut(WAVE_OUT_CHANNEL_PRIMARY);
        Sound_FreeWaveOutChannel(WAVE_OUT_CHANNEL_PRIMARY);
    }
    if (Sound_AllocateWaveOutChannel(WAVE_OUT_CHANNEL_PRIMARY) == FALSE) {
        printf("platrevamp: cry %d refused a wave-out channel\n", species);
        return 0;
    }

    param.handle = Sound_GetWaveOutHandle(WAVE_OUT_CHANNEL_PRIMARY);
    param.format = NNS_SND_WAVE_FORMAT_PCM16;
    param.data = s_pcm;
    param.loop = FALSE;
    param.loopStartSample = 0;
    param.samples = (int)row->samples;
    param.sampleRate = row->rate;
    param.volume = volume;
    param.speed = WAVE_OUT_SPEED(1.0);
    param.pan = WAVE_OUT_PAN_CENTER + (pan / 2);

    if (Sound_PlayWaveOut(&param, WAVE_OUT_CHANNEL_PRIMARY) == FALSE) {
        printf("platrevamp: cry %d would not start\n", species);
        return 0;
    }
    Sound_SetWaveOutVolume(WAVE_OUT_CHANNEL_PRIMARY, volume);
    printf("platrevamp: cry %d as a wave, %u samples at %u Hz (pan %d vol %d)\n",
           species, row->samples, row->rate, pan, volume);
    return 1;
}


/* ------------------------------------------------- the Pokedex's own graph
 *
 * The dex's cry page draws a bar graph of the wave and animates it as the cry
 * plays, out of a SNDWaveData it gets from Sound_LoadPokedexDataForSpecies.
 * That function is the engine's, it clamps anything past its own last species
 * to Bulbasaur's, and unlike the two PLAYBACK functions beside it, it was never
 * patched: a ported species made its own sound and drew Bulbasaur's picture of
 * it. This is the missing half.
 *
 * The header is built to say what a native one says, read out of the running
 * game rather than assumed: species 1 answers format 0 (PCM8), rate 10512,
 * looplen 2046. 2046 at 10512 Hz would be a fifth of a second and a cry is not;
 * 2046 THIRTY-TWO BIT WORDS is 8184 samples, which is four fifths of a second
 * and is one. So looplen is in words, the DS's own convention, and the graph
 * reads the first quarter of the wave. Saying the same thing here makes a
 * ported cry's graph behave exactly like a native one instead of merely being
 * in bounds.
 *
 * The samples are PCM8, which the amplitude walk reads as signed: it counts
 * sign changes in a window. The pack holds PCM16, so it is shifted down by
 * eight on the way into this buffer. Nothing plays from here: the cry itself
 * still goes out through platrevamp_cry_play as the wave it is. */
#define CRY_TIMER_CLOCK 16756991u

static SNDWaveData *s_wave;

const void *platrevamp_cry_wave_data(int species)
{
    const struct cry_row *row = NULL;
    int wire = mmo_species_port_wire_id(species);
    unsigned i, take;
    s8 *out;

    bind_once();
    for (i = 0; i < (unsigned)s_nrows; i++) {
        if (s_rows[i].species == wire) {
            row = &s_rows[i];
            break;
        }
    }
    if (row == NULL || s_file == NULL || row->samples == 0)
        return NULL;
    take = row->samples;
    if (take > (unsigned)CRY_BUFFER_SAMPLES)
        take = (unsigned)CRY_BUFFER_SAMPLES;

    if (s_wave == NULL) {
        s_wave = malloc(sizeof *s_wave + (size_t)CRY_BUFFER_SAMPLES);
        if (s_wave == NULL)
            return NULL;
    }
    /* Read in chunks through a buffer of this function's own rather than
     * through s_pcm: that one is handed to the mixer as the LIVE buffer a cry
     * is playing out of, and the dex asks for wave data on a page where a cry
     * may already be sounding. Borrowing it would have overwritten the audio
     * mid-note for the sake of a picture. */
    if (fseek(s_file, (long)row->offset, SEEK_SET) != 0)
        return NULL;
    out = (s8 *)s_wave->samples;
    for (i = 0; i < take; ) {
        short chunk[512];
        unsigned want = take - i;
        unsigned got, k;

        if (want > (unsigned)(sizeof chunk / sizeof chunk[0]))
            want = (unsigned)(sizeof chunk / sizeof chunk[0]);
        got = (unsigned)fread(chunk, 2, want, s_file);
        if (got != want)
            return NULL;
        for (k = 0; k < got; k++)
            out[i + k] = (s8)(chunk[k] >> 8);
        i += got;
    }

    s_wave->param.format = 0;                 /* PCM8, as every cry here is */
    s_wave->param.loopflag = 0;
    s_wave->param.rate = row->rate;
    s_wave->param.timer = (u16)(CRY_TIMER_CLOCK / (row->rate ? row->rate : 1));
    s_wave->param.loopstart = 0;
    s_wave->param.looplen = take / 4;         /* words, the way a native says it */
    return s_wave;
}
