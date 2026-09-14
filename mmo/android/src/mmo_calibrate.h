/* mmo_calibrate.h -- what this device held last time, kept between sessions.
 *
 * The rules (mmo_device_rules.h) say what a device should hold from its
 * specs. This is the other half: the engine's own five-second verdicts,
 * counted for the whole of a session and folded into a small file under the
 * config home, so the next session's hd3d default is capped by evidence.
 * The engine is not touched -- its pc-pace lines already pass through the
 * app's log pump on their way to logcat, and that is where they are read. */
#ifndef MMO_CALIBRATE_H
#define MMO_CALIBRATE_H

#include "mmo_device_rules.h"

/* Read the file. Safe to call more than once; the first call reads. */
void mmo_calibrate_load(void);

/* The hd3d cap the file holds, 0 for none. */
int mmo_calibrate_cap(void);

/* The hd3d this session runs at, from wherever it was decided. */
void mmo_calibrate_session_level(int hd3d);

/* One line of the engine's output. Only pc-pace lines are read. Called on
 * the log pump's thread. */
void mmo_calibrate_note_line(const char *line);

/* The app went to the background (1) or came back (0). A backgrounded
 * session keeps running -- it owes the server its side of the conversation
 * -- but Android moves it to the little cores and takes its window, so its
 * verdicts say nothing about what the device holds in play: they are not
 * counted, and neither is the block that straddles the return. */
void mmo_calibrate_pause(int on);

/* What the file says the last measured session asked for and mostly ran
 * at, for the face. 0 when there is no such session. */
int mmo_calibrate_last(int *level, int *ran);

/* Fold what has been counted so far into the file. Idempotent within a
 * session: the fold always starts from the file as it was loaded. Called
 * when the app pauses or ends, and every minute from the pump. */
void mmo_calibrate_flush(void);

#endif
