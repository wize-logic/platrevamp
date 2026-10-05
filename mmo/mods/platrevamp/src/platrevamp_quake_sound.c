/*
 * platrevamp_quake_sound.c -- Quake's own sounds for the joke mode, out of the
 * tester's own Quake install (platrevamp_quake_pak.c says where it looks).
 *
 * Nothing of Quake's data is in this tree or in any build. With no install
 * the mode still has sound: each effect falls back to the cartridge's nearest
 * one.
 *
 * WHY NOT THE SPU. All sixteen of the console's channels already belong to the
 * engine's sequence players (platrevamp_mixer.c), and a Quake effect is an 11 kHz
 * sample with no sequence around it. So these are mixed on the host instead,
 * laid over the console's mix as it goes into the ring
 * (pc_audio_set_overlay, pc/src/pc_audio.c), and only while the mode is on.
 *
 * Placement is Quake's SND_Spatialize: ATTN_NORM's falloff over a thousand
 * Quake units, and the left/right split by the dot of the source with the
 * listener's right, fixed at the moment the sound starts.
 *
 * origin: port | id Software Quake (GPLv2 or later), WinQuake/snd_dma.c
 * (SND_Spatialize, S_StartSound), snd_mem.c (GetWavinfo), common.c (the pack
 * format). See mmo/docs/ORIGINS.md.
 */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nitro.h>

#include "pc_spu.h"
#include "sound_playback.h"

#include "../../../include/endpoint.h"
#include "platrevamp_fps.h"
#include "platrevamp_quake_pak.h"
#include "platrevamp_quake_sound.h"

static const char *const PATHS[QS_COUNT] = {
    [QS_AXE_SWING] = "sound/weapons/ax1.wav",
    [QS_AXE_WALL] = "sound/player/axhit2.wav",
    [QS_AXE_FLESH] = "sound/player/axhit1.wav",
    [QS_SHOTGUN] = "sound/weapons/guncock.wav",
    [QS_SUPER_SHOTGUN] = "sound/weapons/shotgn2.wav",
    [QS_NAILGUN] = "sound/weapons/rocket1i.wav",
    [QS_SUPER_NAILGUN] = "sound/weapons/spike2.wav",
    [QS_GRENADE] = "sound/weapons/grenade.wav",
    [QS_BOUNCE] = "sound/weapons/bounce.wav",
    [QS_ROCKET] = "sound/weapons/sgun1.wav",
    [QS_EXPLODE] = "sound/weapons/r_exp3.wav",
    [QS_LSTART] = "sound/weapons/lstart.wav",
    [QS_LHIT] = "sound/weapons/lhit.wav",
    [QS_TINK] = "sound/weapons/tink1.wav",
    [QS_RIC1] = "sound/weapons/ric1.wav",
    [QS_RIC2] = "sound/weapons/ric2.wav",
    [QS_RIC3] = "sound/weapons/ric3.wav",
    [QS_WEAPON_PICKUP] = "sound/weapons/pkup.wav",
    [QS_AMMO_PICKUP] = "sound/weapons/lock4.wav",
    [QS_HEALTH] = "sound/items/health1.wav",
    [QS_MEGAHEALTH] = "sound/items/r_item2.wav",
    [QS_ARMOR] = "sound/items/armor1.wav",
    [QS_RESPAWN] = "sound/items/itembk2.wav",
    [QS_PAIN1] = "sound/player/pain1.wav",
    [QS_PAIN2] = "sound/player/pain2.wav",
    [QS_PAIN3] = "sound/player/pain3.wav",
    [QS_PAIN4] = "sound/player/pain4.wav",
    [QS_PAIN5] = "sound/player/pain5.wav",
    [QS_PAIN6] = "sound/player/pain6.wav",
    [QS_DEATH1] = "sound/player/death1.wav",
    [QS_DEATH2] = "sound/player/death2.wav",
    [QS_DEATH3] = "sound/player/death3.wav",
    [QS_DEATH4] = "sound/player/death4.wav",
    [QS_DEATH5] = "sound/player/death5.wav",
    [QS_UDEATH] = "sound/player/udeath.wav",
    [QS_GIB] = "sound/player/gib.wav",
    [QS_JUMP] = "sound/player/plyrjmp8.wav",
    [QS_LAND] = "sound/player/land.wav",
};

typedef struct {
    int16_t *pcm;
    uint32_t frames;
    uint32_t rate;
} QSample;

#define VOICES 16

typedef struct {
    const QSample *s;
    uint32_t pos;     /* 16.16 */
    uint32_t step;    /* 16.16, set for the output rate on first mix */
    uint32_t stepRate;
    int lvol, rvol;   /* 0..256 */
} QVoice;

static QSample s_samples[QS_COUNT];
static QVoice s_voices[VOICES];
static int s_loaded;      /* 0 not tried, 1 have sounds, -1 none */
static int s_overlayOn;

/* ---- the samples --------------------------------------------------------- */

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

/* GetWavinfo, cut to what a pak's WAVs are: PCM, mono, 8 or 16 bits. */
static int parse_wav(const uint8_t *b, uint32_t n, QSample *out)
{
    uint32_t off = 12, rate = 0, bits = 0, channels = 0;

    if (n < 12 || memcmp(b, "RIFF", 4) != 0 || memcmp(b + 8, "WAVE", 4) != 0)
        return 0;
    while (off + 8 <= n) {
        uint32_t len = le32(b + off + 4);
        const uint8_t *body = b + off + 8;

        if (off + 8 + len > n)
            len = n - off - 8;
        if (memcmp(b + off, "fmt ", 4) == 0 && len >= 16) {
            if (le16(body) != 1)
                return 0;
            channels = le16(body + 2);
            rate = le32(body + 4);
            bits = le16(body + 14);
        } else if (memcmp(b + off, "data", 4) == 0 && rate != 0) {
            uint32_t width = (bits / 8) * channels, i;

            if (width == 0 || (bits != 8 && bits != 16))
                return 0;
            out->frames = len / width;
            out->rate = rate;
            out->pcm = malloc(out->frames * sizeof(int16_t));
            if (out->pcm == NULL)
                return 0;
            for (i = 0; i < out->frames; i++) {
                const uint8_t *f = body + i * width;

                /* The first channel; Quake's are all mono. 8-bit is unsigned. */
                out->pcm[i] = bits == 8 ? (int16_t)(((int)f[0] - 128) << 8) : (int16_t)le16(f);
            }
            return 1;
        }
        off += 8 + len + (len & 1);
    }
    return 0;
}

static void load_sounds(void)
{
    int k, n = 0;

    if (s_loaded != 0)
        return;
    for (k = 0; k < QS_COUNT; k++) {
        uint32_t len;
        uint8_t *buf = platrevamp_pak_load(PATHS[k], &len);

        if (buf == NULL)
            continue;
        if (parse_wav(buf, len, &s_samples[k]))
            n++;
        free(buf);
    }
    s_loaded = n > 0 ? 1 : -1;
    if (n > 0)
        printf("platrevamp: quake: %d of %d sounds from the pack\n", n, QS_COUNT);
    else
        printf("platrevamp: quake: no Quake sounds; the cartridge's effects stand in\n");
}

/* ---- the soundtrack -------------------------------------------------------- */

/*
 * CDAudio_Play, from the re-release's id1/music/trackNN.ogg (the 1996 CD's
 * audio tracks, which it ships as files). A level names its track in its
 * worldspawn; a Pokemon map has none, so each map header is given one of the
 * ten in turn, and it loops as Quake's does. Decoded a stage at a time on the
 * mixing thread, resampled to the console's output rate, at bgmvolume 1
 * under the effects' 0.7.
 */
typedef struct stb_vorbis stb_vorbis;
typedef struct {
    int sample_rate, channels;
    unsigned setup_memory_required, setup_temp_memory_required, temp_memory_required;
    int max_frame_size;
} stb_vorbis_info;
extern stb_vorbis *stb_vorbis_open_filename(const char *filename, int *error, const void *alloc);
extern stb_vorbis_info stb_vorbis_get_info(stb_vorbis *f);
extern int stb_vorbis_get_samples_short_interleaved(stb_vorbis *f, int channels, short *buffer, int num_shorts);
extern int stb_vorbis_seek_start(stb_vorbis *f);
extern void stb_vorbis_close(stb_vorbis *f);

#define MUSIC_BUF 4096

static stb_vorbis *s_music;
static int s_musicRate, s_musicTrack;
static int16_t s_musicBuf[MUSIC_BUF * 2];
static int s_musicHave;          /* frames in the buffer */
static uint32_t s_musicPos;      /* 16.16 into it */

extern void platrevamp_mixer_music_override(int on);

static int music_refill(void)
{
    int n;

    n = stb_vorbis_get_samples_short_interleaved(s_music, 2, s_musicBuf, MUSIC_BUF * 2);
    if (n <= 0) {
        stb_vorbis_seek_start(s_music);   /* loop */
        n = stb_vorbis_get_samples_short_interleaved(s_music, 2, s_musicBuf, MUSIC_BUF * 2);
    }
    s_musicHave = n > 0 ? n : 0;
    s_musicPos = 0;
    return s_musicHave;
}

static void music_mix(int16_t *dst, unsigned frames, uint32_t rate)
{
    uint32_t step;
    unsigned i;

    if (s_music == NULL || rate == 0 || s_musicRate <= 0)
        return;
    step = (uint32_t)(((uint64_t)s_musicRate << 16) / rate);
    for (i = 0; i < frames; i++) {
        uint32_t idx = s_musicPos >> 16;
        int l, r;

        if ((int)idx >= s_musicHave) {
            if (!music_refill())
                return;
            idx = 0;
        }
        l = dst[i * 2 + 0] + s_musicBuf[idx * 2 + 0] * 3 / 4;
        r = dst[i * 2 + 1] + s_musicBuf[idx * 2 + 1] * 3 / 4;
        dst[i * 2 + 0] = (int16_t)(l > 32767 ? 32767 : (l < -32768 ? -32768 : l));
        dst[i * 2 + 1] = (int16_t)(r > 32767 ? 32767 : (r < -32768 ? -32768 : r));
        s_musicPos += step;
    }
}

static void music_close(void)
{
    if (s_music != NULL)
        stb_vorbis_close(s_music);
    s_music = NULL;
    s_musicTrack = 0;
    s_musicHave = 0;
}

/* ---- the mix ---------------------------------------------------------------- */

static void overlay(int16_t *dst, unsigned frames, uint32_t rate)
{
    int v;

    if (rate == 0)
        return;
    music_mix(dst, frames, rate);
    for (v = 0; v < VOICES; v++) {
        QVoice *vc = &s_voices[v];
        const QSample *s = vc->s;
        unsigned i;

        if (s == NULL)
            continue;
        if (vc->stepRate != rate) {
            vc->step = (uint32_t)(((uint64_t)s->rate << 16) / rate);
            vc->stepRate = rate;
        }
        for (i = 0; i < frames; i++) {
            uint32_t idx = vc->pos >> 16;
            int smp, l, r;

            if (idx >= s->frames) {
                vc->s = NULL;
                break;
            }
            smp = s->pcm[idx];
            l = dst[i * 2 + 0] + ((smp * vc->lvol) >> 8);
            r = dst[i * 2 + 1] + ((smp * vc->rvol) >> 8);
            dst[i * 2 + 0] = (int16_t)(l > 32767 ? 32767 : (l < -32768 ? -32768 : l));
            dst[i * 2 + 1] = (int16_t)(r > 32767 ? 32767 : (r < -32768 ? -32768 : r));
            vc->pos += vc->step;
        }
    }
}

void platrevamp_qsound_open(void)
{
    load_sounds();
    if (platrevamp_pak_available() && !s_overlayOn) {
        memset(s_voices, 0, sizeof s_voices);
        pc_audio_set_overlay(overlay);
        s_overlayOn = 1;
    }
}

void platrevamp_qsound_close(void)
{
    if (s_overlayOn) {
        pc_audio_set_overlay(NULL);
        s_overlayOn = 0;
    }
    music_close();
    platrevamp_mixer_music_override(0);
    memset(s_voices, 0, sizeof s_voices);
}

/* The level's track, 2 to 11 by the map header; the cartridge's music goes
 * quiet while one plays and comes back when the mode ends. A run with no
 * soundtrack beside its pack keeps the cartridge's. */
void platrevamp_qmusic_map(int mapHeader)
{
    int track = 2 + (int)((unsigned)mapHeader * 2654435761u >> 16) % 10;
    char path[600];
    int err = 0;

    if (!s_overlayOn || track == s_musicTrack)
        return;
    snprintf(path, sizeof path, "%s/id1/music/track%02d.ogg", platrevamp_pak_install_dir(), track);
    {
        stb_vorbis *v = stb_vorbis_open_filename(path, &err, NULL);
        stb_vorbis *old;

        if (v == NULL) {
            static int said;

            if (!said++)
                printf("platrevamp: quake: no soundtrack at %s; the cartridge's music plays\n", path);
            return;
        }
        /* Swapped under the mixer with the overlay off for the moment. */
        pc_audio_set_overlay(NULL);
        old = s_music;
        s_music = v;
        s_musicRate = stb_vorbis_get_info(v).sample_rate;
        s_musicTrack = track;
        s_musicHave = 0;
        s_musicPos = 0;
        pc_audio_set_overlay(overlay);
        if (old != NULL)
            stb_vorbis_close(old);
    }
    platrevamp_mixer_music_override(1);
    printf("platrevamp: quake: playing track %02d\n", track);
}

/* S_StartSound: at `origin` (NULL is the player's own, full and centred),
 * ATTN_NORM, master volume 0.7. A sound the pak has no copy of plays the
 * cartridge's `fallback` instead. */
void platrevamp_qsound(int id, const fvec3 *origin, u16 fallback)
{
    PlatrevampMover *m = platrevamp_fps_mover();
    const QSample *s;
    float lvol = 0.7f, rvol = 0.7f;
    int v, pick = -1;
    uint32_t oldest = 0;

    if (id < 0 || id >= QS_COUNT)
        return;
    s = s_overlayOn ? &s_samples[id] : NULL;
    if (s == NULL || s->pcm == NULL) {
        if (fallback != 0)
            Sound_PlayEffect(fallback);
        return;
    }

    if (origin != NULL) {
        float dx = origin->x - m->x, dy = origin->y - (m->y + 18.4f), dz = origin->z - m->z;
        float d = sqrtf(dx * dx + dy * dy + dz * dz);
        float dot = 0.0f, dist;

        if (d > 0.01f)
            dot = (dx * cosf(m->yaw) + dz * sinf(m->yaw)) / d;
        dist = (d / PLATREVAMP_Q) / 1000.0f;   /* ATTN_NORM over sound_nominal_clip_dist */
        rvol = 0.7f * (1.0f - dist) * (1.0f + dot);
        lvol = 0.7f * (1.0f - dist) * (1.0f - dot);
        if (rvol < 0)
            rvol = 0;
        if (lvol < 0)
            lvol = 0;
        if (lvol == 0 && rvol == 0)
            return;
    }

    /* A free voice, or the one furthest through its sound. */
    for (v = 0; v < VOICES; v++) {
        if (s_voices[v].s == NULL) {
            pick = v;
            break;
        }
        if (s_voices[v].pos >= oldest) {
            oldest = s_voices[v].pos;
            pick = v;
        }
    }
    s_voices[pick].s = NULL;
    s_voices[pick].pos = 0;
    s_voices[pick].stepRate = 0;
    s_voices[pick].lvol = (int)(lvol * 256.0f);
    s_voices[pick].rvol = (int)(rvol * 256.0f);
    s_voices[pick].s = s;
}
