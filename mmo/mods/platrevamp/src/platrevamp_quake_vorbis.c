/*
 * platrevamp_quake_vorbis.c -- the Ogg Vorbis decoder the Quake mode's music
 * plays through: Sean Barrett's stb_vorbis, vendored whole in
 * mmo/third_party/stb_vorbis.c (public domain, or MIT at the user's choice;
 * its notice is at the foot of that file). One translation unit of its own,
 * so its internals stay out of every other file here; platrevamp_quake_sound.c
 * uses only the pull API declared at the top of it.
 */
#define STB_VORBIS_NO_PUSHDATA_API
#include "../../../third_party/stb_vorbis.c"
