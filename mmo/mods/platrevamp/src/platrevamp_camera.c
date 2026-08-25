/*
 * platrevamp_camera.c -- how far back the host holds the field camera.
 *
 * Retail tunes the overworld camera per map: seventeen distance/angle/fov
 * rows in overlay005/field_camera.c, chosen by the map header. On a DS that
 * table is the whole answer, because the screen never grows. This client's
 * window does grow -- the viewport already follows its shape sideways
 * (PC_ASPECT, out to 32:9) -- but the DS's 192 rows are fixed, so the only
 * way to put MORE WORLD on screen top-to-bottom is to stand the camera
 * farther from its target.
 *
 * PLATREVAMP_CAMERA_DISTANCE is that stance, as a percent of retail's own
 * per-map distance: 100 is retail and 130 is the ceiling, a third farther
 * out. The launcher writes it from its `camera-distance` setting; the
 * patched FieldCamera_Create scales every row's distance (and slides the far
 * plane by the same span) at map load. Nothing else moves: the angles, fovs
 * and near planes stay retail's, and a cutscene's own absolute
 * Camera_SetDistance still lands exactly where it was authored.
 *
 * The range is 100..130 rather than open-ended in both directions: below 100
 * shows less world than the game was drawn for, and past 130 the camera
 * starts to outrun the map blocks the field has actually loaded, which reads
 * as the world ending in black at the corners. 130 is where the measurement
 * says it still does not (ENGINE_LIMITS.md: 93 dark pixels of 65,280 against
 * retail's own 109, with 4 at the edges; 200 was 851, with 659 at the edges).
 * A value outside the range is refused loudly and the game keeps retail's
 * camera, the same posture as PLATREVAMP_BUTTON_MODE.
 */

#include <stdio.h>
#include <stdlib.h>

#define PLATREVAMP_CAMERA_MIN 100
#define PLATREVAMP_CAMERA_MAX 130

int platrevamp_camera_distance_percent(void)
{
    static int percent = -1;
    const char *v;
    char *end;
    long n;

    if (percent >= 0) {
        return percent;
    }

    percent = 100;
    v = getenv("PLATREVAMP_CAMERA_DISTANCE");
    if (v == NULL || v[0] == '\0') {
        return percent;
    }

    n = strtol(v, &end, 10);
    if (end == v || *end != '\0' || n < PLATREVAMP_CAMERA_MIN || n > PLATREVAMP_CAMERA_MAX) {
        fprintf(stderr,
                "platrevamp: PLATREVAMP_CAMERA_DISTANCE=%s is not a percent in "
                "%d..%d; keeping retail's camera\n",
                v, PLATREVAMP_CAMERA_MIN, PLATREVAMP_CAMERA_MAX);
        return percent;
    }

    percent = (int)n;
    return percent;
}
