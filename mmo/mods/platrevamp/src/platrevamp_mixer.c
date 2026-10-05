/* platrevamp_mixer.c — music and sfx volumes on the engine's sequence players.
 *
 * The SPU mixes sixteen channels to stereo. Eight NNS players share them:
 * PLAYER_PV (cries) is channels 14 and 15; FIELD / BGM / ME take up to
 * eleven (0x7FF); SE_1..4 share 11, 12, 14, 15. A sequence already
 * carries volume 0-127 and pan 0-127. This file does not add a second
 * synthesizer, a 3D panner, or a host-side scale of the mixed ring.
 *
 * PLATREVAMP_MUSIC and PLATREVAMP_SFX are 0-100 (unset is 100) and become the
 * player-volume scale 0-127. Cartridge ducking also writes player
 * volume, so the scale composes rather than replacing the request.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pc_spu.h"   /* pc_spu_set_output: the mixer's own output mode */

#include "sound.h"
#include "constants/sound_volume.h"

#define MIX_PCT_MAX 100

static int sMusic = -1; /* 0..SOUND_VOLUME_MAX, -1 unread */
static int sMusicOff;   /* a development mod's own music is playing */
static int sSfx   = -1;

static int pct_from_env(const char *e)
{
    char *end;
    long n;

    if (e == NULL || e[0] == '\0')
        return MIX_PCT_MAX;
    n = strtol(e, &end, 10);
    if (end == e || *end != '\0')
        return MIX_PCT_MAX;
    if (n < 0)
        n = 0;
    if (n > MIX_PCT_MAX)
        n = MIX_PCT_MAX;
    return (int)n;
}

static int pct_to_volume(int pct)
{
    return (pct * SOUND_VOLUME_MAX) / MIX_PCT_MAX;
}

static void mix_load(void)
{
    if (sMusic >= 0)
        return;
    sMusic = pct_to_volume(pct_from_env(getenv("PLATREVAMP_MUSIC")));
    sSfx   = pct_to_volume(pct_from_env(getenv("PLATREVAMP_SFX")));
}

static int mix_is_music(int playerID)
{
    return playerID == PLAYER_FIELD
        || playerID == PLAYER_BGM
        || playerID == PLAYER_ME;
}

void platrevamp_mix_player_volume(int playerID, int volume)
{
    int scale;

    mix_load();
    if (volume < SOUND_VOLUME_MIN)
        volume = SOUND_VOLUME_MIN;
    if (volume > SOUND_VOLUME_MAX)
        volume = SOUND_VOLUME_MAX;
    scale = mix_is_music(playerID) ? (sMusicOff ? 0 : sMusic) : sSfx;
    NNS_SndPlayerSetPlayerVolume(playerID,
        (volume * scale) / SOUND_VOLUME_MAX);
}

/* The cartridge's music off while a development mod plays its own (the Quake
 * mode's soundtrack, platrevamp_quake_sound.c), and back after. Through the
 * same scale every music volume passes, so a scene's own volume change
 * cannot bring it back early; the players playing now are set at once. */
void platrevamp_mixer_music_override(int on)
{
    static const int players[] = { PLAYER_FIELD, PLAYER_BGM, PLAYER_ME };
    unsigned i;

    mix_load();
    if (sMusicOff == (on ? 1 : 0))
        return;
    sMusicOff = on ? 1 : 0;
    for (i = 0; i < sizeof players / sizeof players[0]; i++)
        NNS_SndPlayerSetPlayerVolume(players[i], on ? 0 : sMusic);
}

/* Every player to zero, for the ended-session notice: the field keeps ticking
 * behind it (the Android park never leaves the process), and town music under
 * CONNECTION LOST reads like the app has not noticed. Through NNS directly
 * rather than the scaled path above, and called every parked frame, because a
 * scene change on the still-running field would set its volumes back. */
void platrevamp_mixer_hush(void)
{
    static const int players[] = {
        PLAYER_PV, PLAYER_FIELD, PLAYER_ME, PLAYER_SE_1,
        PLAYER_SE_2, PLAYER_SE_3, PLAYER_SE_4, PLAYER_BGM,
    };
    unsigned i;

    for (i = 0; i < sizeof players / sizeof players[0]; i++)
        NNS_SndPlayerSetPlayerVolume(players[i], 0);
}

/*
 * THE OUTPUT RATE, BEFORE ANYBODY CAN READ THE WRONG ONE.
 *
 * The port applies PC_AUDIO_RATE / PC_AUDIO_INTERP lazily, on its first
 * `pc_audio_advance` -- which is the first frame the guest actually makes a
 * sound on. The view page publishes `pc_spu_rate()` every frame from the
 * start, and the WINDOW reads that number ONCE, when it opens its audio
 * device, and never again. So there is a window in which the page still says
 * the console's own 32,728 Hz while the game is about to mix at 48,000, and a
 * window opened inside it plays 48,000 material through a 32,728 device for
 * the rest of the session: low pitched and glitchy, which is exactly what the
 * owner heard offline on 2026-09-08 (`platrevamp-view: audio at 32728 Hz` in
 * their offline log against 48000 in the online one, same build, same
 * machine).
 *
 * ONLINE HID IT because the join takes seconds and the guest is long past its
 * first sound by the time the window attaches; offline the game reaches its
 * title at once, and the front door starts the window as soon as the page
 * exists. So this is not an offline bug, it is a race offline always won.
 *
 * Applying it here closes the window rather than narrowing it: NitroMain calls
 * this before the first frame is ever published, so the page's rate is the
 * final one from its first publish. The port's own lazy call then finds the
 * same two values and changes nothing. The parse is the port's, variable for
 * variable, because a second opinion about what PC_AUDIO_RATE means is the one
 * thing this must not introduce.
 */
static void mixer_output_mode(void)
{
    static const char *const names[] = { "none", "linear", "cosine", "cubic" };
    const char *rate = getenv("PC_AUDIO_RATE");
    const char *interp = getenv("PC_AUDIO_INTERP");
    uint32_t hz = 0;
    enum pc_spu_interp mode = PC_SPU_INTERP_NONE;
    unsigned i;

    if ((rate == NULL || rate[0] == '\0')
        && (interp == NULL || interp[0] == '\0'))
        return;                 /* nothing asked for: the port's own default */

    if (rate != NULL && rate[0] != '\0')
        hz = (uint32_t)strtoul(rate, NULL, 10);
    if (interp != NULL && interp[0] != '\0') {
        for (i = 0; i < sizeof names / sizeof names[0]; i++) {
            if (strcmp(interp, names[i]) == 0) {
                mode = (enum pc_spu_interp)i;
                break;
            }
        }
    }
    if (pc_spu_set_output(hz, mode) != 0) {
        /* Out of range. Left to the port to report and to clamp on its own
         * first advance, which is where that message already lives. */
        return;
    }
    printf("platrevamp: mixer output %u Hz, %s\n", (unsigned)pc_spu_rate(),
           names[(unsigned)pc_spu_interp() % 4]);
}

void platrevamp_mixer_apply(void)
{
    mixer_output_mode();
    mix_load();
    platrevamp_mix_player_volume(PLAYER_PV,    SOUND_VOLUME_MAX);
    platrevamp_mix_player_volume(PLAYER_FIELD, SOUND_VOLUME_MAX);
    platrevamp_mix_player_volume(PLAYER_ME,    SOUND_VOLUME_MAX);
    platrevamp_mix_player_volume(PLAYER_SE_1,  SOUND_VOLUME_MAX);
    platrevamp_mix_player_volume(PLAYER_SE_2,  SOUND_VOLUME_MAX);
    platrevamp_mix_player_volume(PLAYER_SE_3,  SOUND_VOLUME_MAX);
    platrevamp_mix_player_volume(PLAYER_SE_4,  SOUND_VOLUME_MAX);
    platrevamp_mix_player_volume(PLAYER_BGM,   SOUND_VOLUME_MAX);
}

/* THE CHANNELS A CARRIED TRACK PLAYS ON.
 *
 * This game gives its BGM player eleven channels (0x7FF, sound.c) and every
 * Sinnoh field track was written for that. HeartGold gives its BGM player
 * twelve -- 1..10, 13 and 15 (its SDAT's PLAYER record) -- and its gym theme
 * allocates fourteen tracks, so here three of them fought for nothing every
 * bar and the quieter parts fell silent: the owner's "instruments are just
 * silenced in the gym" (2026-09-03), which HD sound never was. Channel 13 is
 * nobody's in this game's layout, and 15 HeartGold already shared with its
 * cries and effects the way this game's PV and SE players do; so a carried
 * track gets HeartGold's set plus channel 0, on whichever player its own
 * record names, and Sinnoh keeps retail's eleven. */
#include <nnsys/snd.h>

#define PLATREVAMP_PORTED_SEQ_FIRST  2133      /* this game's SDAT holds 2133 sequences */
#define PLATREVAMP_PORTED_BGM_CHANNELS 0xA7FFu /* HeartGold's 0xA7FE, and channel 0 */

void platrevamp_bgm_channels_widen(int seqID)
{
    const NNSSndArcSeqInfo *info;

    if (seqID < PLATREVAMP_PORTED_SEQ_FIRST)
        return;
    info = NNS_SndArcGetSeqInfo(seqID);
    if (info == NULL)
        return;
    NNS_SndPlayerSetAllocatableChannel(info->param.playerNo,
                                       PLATREVAMP_PORTED_BGM_CHANNELS);
    {
        static int last = -1;

        if (last != seqID) {
            last = seqID;
            printf("platrevamp: track %d plays on HeartGold's channels (player %d)\n",
                   seqID, (int)info->param.playerNo);
        }
    }
}
