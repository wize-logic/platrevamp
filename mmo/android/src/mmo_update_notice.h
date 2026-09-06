/*
 * mmo_update_notice.h -- "there is a newer build", on the app's front door.
 *
 * The desktop front door answers an out-of-date install by fetching the
 * channel and rewriting the install file by file. An app cannot: the package
 * installer owns the APK and nothing else may replace it. So the handheld
 * asks the channel one question -- what revision does the operator publish --
 * and if the answer is ahead of this build it says so and offers the one
 * thing that actually updates an app, which is the download page.
 *
 * Four calls, because the front door has a face to draw and no interest in
 * any of this: ask once, then each frame put the panel up if it is up, hand
 * it taps first, and draw it last so it sits over the door.
 *
 * ON THE DOOR'S OWN FACE AND NOWHERE ELSE. A sub-screen with an event loop
 * of its own -- settings, the cartridge picker -- must neither draw this nor
 * offer it taps: a panel drawn over a screen that is not handling it is a row
 * of buttons a player can see and cannot press.
 */

#ifndef PLATREVAMP_UPDATE_NOTICE_H
#define PLATREVAMP_UPDATE_NOTICE_H

#include "SDL.h"

struct view_ui_gpu;

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Ask the channel, on a thread of its own. Returns at once: a fetch waits up
 * to thirty seconds for a server that is not answering, and a login screen
 * that freezes for thirty seconds is a worse bug than a missed update.
 *
 * Safe to call more than once; only the first ask of a run does anything.
 * A build with no channel compiled in, or one that cannot say what revision
 * it is, asks nothing and the panel never appears.
 */
void mmo_update_notice_ask(void);

/* The build's own revision, the commit count the APK's versionCode is, or 0
 * for a tree with no git. The plan library writes it into every session
 * record and export anchor the device makes. */
int mmo_update_notice_revision(void);

/* 1 while the panel should be on the screen: the answer came back, it was
 * ahead of this build, and the player has not answered it yet. */
int mmo_update_notice_up(void);

/* A tap, in the front door's own coordinates. Returns 1 when the panel took
 * it -- which is EVERY tap while it is up, including the ones that land
 * outside it: a modal that lets the door take clicks behind it is a player
 * pressing LOGIN through a panel they cannot see past. */
int mmo_update_notice_tap(int x, int y, int sw, int sh);

/* The panel, over whatever the door has already drawn. */
void mmo_update_notice_draw(SDL_Renderer *ren, struct view_ui_gpu *gpu,
                            int sw, int sh);

/*
 * Hand the player's browser a URL -- the frontend's, because the activity
 * belongs to it and this is an Intent. mmo_android_main.c implements it;
 * anything that links this file without one gets the weak definition below,
 * which reports that it could not. Returns 0 when the intent went out.
 */
int mmo_android_open_url(const char *url);

#ifdef __cplusplus
}
#endif

#endif /* PLATREVAMP_UPDATE_NOTICE_H */
