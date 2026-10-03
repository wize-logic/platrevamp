/*
 * inproc.h -- the front door, the window and the game as one process.
 *
 * A desktop release is ONE program. The binary a player starts is the fused
 * game itself with the front door and the window linked into it: started under
 * its release name it is the front door, and Play runs the game and the window
 * on threads of this same process, meeting in the same named pages they always
 * met in. Started as `pokeplatinum` -- the name the build tree gives it and
 * every check and script runs it under -- it is the bare game, exactly as it
 * was before any of this existed.
 *
 * This half lives in the client library because the game's own code asks it
 * two things: whether to put off the work its constructor does until there is
 * a session to do it for, and whether the front door has asked the game to
 * stand still. The threads themselves are launcher/onebin.c's, which only the
 * one-program link carries.
 */
#ifndef PLATREVAMP_INPROC_H
#define PLATREVAMP_INPROC_H

/*
 * Whether this fused binary was started as the front door rather than as the
 * bare game: its file is named anything but pokeplatinum*. Never on Android,
 * where the process is the app's and its name says nothing about this.
 * Meaningful only in the fused binary; nothing else asks.
 */
int mmo_inproc_front_door(void);

/*
 * Ask the game to stand still at the start of its next frame, and whether it
 * has. The front door asks once a session is over and before it reads what
 * the session left on disk; the game answers from platrevamp_mod_frame, before
 * that frame has done anything, and never runs again in this process.
 */
void mmo_inproc_park_request(void);
int mmo_inproc_parked(void);

/* The game's side: called first thing in every frame. Returns at once unless
 * a park was asked for, and then never returns. */
void mmo_inproc_checkpoint(void);

/*
 * Whether the game has started its first frame. The front door does not start
 * the window before it has, because until then the game is still writing its
 * own environment (the plan's rows it fills in, NitroMain's field sizes), and
 * glibc's setenv can move the whole environment while another thread's getenv
 * is walking it -- SDL and the sound libraries read it as the window opens.
 * Measured: a crash in getenv, one session in three, until this gate.
 */
int mmo_inproc_game_framed(void);

/*
 * THE THREADS, launcher/onebin.c's and only in the one-program link: the front
 * door's way to start what it used to spawn. Each takes the command line the
 * plan built for the program it replaces (argv[0] first, NULL-terminated) and
 * may be started once per process; the environment is the process's own, so
 * the plan's variables are set before the game is started. A state is IDLE
 * before the start, RUNNING until the thread's main returns or it calls exit(),
 * and DONE after, with the status that main returned or exit() was given.
 */
enum { MMO_INPROC_IDLE = 0, MMO_INPROC_RUNNING = 1, MMO_INPROC_DONE = 2 };

int mmo_inproc_game_start(char *const argv[]);
int mmo_inproc_game_state(int *code);
int mmo_inproc_view_start(char *const argv[]);
int mmo_inproc_view_state(int *code);

#endif
