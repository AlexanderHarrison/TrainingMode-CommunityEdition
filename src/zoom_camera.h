#ifndef TM_ZOOM_CAMERA_H
#define TM_ZOOM_CAMERA_H
/* "Camera" option for offstage events (Side-B and Up-B Sweetspot, Edgeguard Training):
 * Normal, or Zoomed Out to see farther offstage. Edgeguard also has Half
 * Zoomed Out between them. Each including event calls ZoomCamera_Init from
 * Event_Init, then ZoomCamera_Apply when its row changes, and attaches
 * ZoomCamera_Restore as a GObj's userdata cleanup. */
#include "events.h"

#define ZOOM_CAMERA_VALUES "Normal", "Zoomed Out"
/* A row with Half Zoomed Out too. Its value / 2 is the zoom (ZoomCamera_Apply). */
#define ZOOM_CAMERA_HALF_VALUES "Normal", "Half Zoomed Out", "Zoomed Out"
#define ZOOM_CAMERA_HALF_ZOOM(value) ((value) * 0.5f)
/* How far below the bottom blast zone the camera frames, so its line and the
 * start of the Blast Zone Overlay's glow show under the fighters. */
#define ZOOM_CAMERA_BLAST_MARGIN 20.f

// Stage camera settings are outside the practice savestate. Keep the original
// values so toggling modes never compounds the zoom or affects another event.
static struct {
    float left, right, top, bottom;
    float min_distance, max_distance;
} ZoomCamera_Normal;

/* With show_blast_bottom, a camera subject under the fighters, focused only
 * while zoomed out: at the bottom blast zone when Zoomed Out, halfway down to
 * it when Half Zoomed Out. The camera only frames down to the lowest fighter,
 * so without it the blast zone stays off-screen until someone is about to die. */
static CmSubject *ZoomCamera_Bottom;
static float ZoomCamera_Zoom;

static void ZoomCamera_Restore(void *unused) {
    stc_stage->cambound_left = ZoomCamera_Normal.left;
    stc_stage->cambound_right = ZoomCamera_Normal.right;
    stc_stage->cambound_top = ZoomCamera_Normal.top;
    stc_stage->cambound_bottom = ZoomCamera_Normal.bottom;
    stc_stage->x34 = ZoomCamera_Normal.min_distance;
    stc_stage->x38 = ZoomCamera_Normal.max_distance;
}

/* The bottom subject's height. Zoomed Out frames the blast zone and the margin
 * under it; Half Zoomed Out half as far down from the main floor, which is at
 * y = 0 on every legal stage. */
static float ZoomCamera_BottomY(void) {
    return ZoomCamera_Zoom * Stage_GetBlastzoneBottom();
}

/* zoom is how far out the camera goes: 0 is Normal, 1 Zoomed Out, and 0.5 Half
 * Zoomed Out, which widens everything half as much and frames half as far down. */
static void ZoomCamera_Apply(float zoom) {
    ZoomCamera_Restore(0);
    ZoomCamera_Zoom = zoom;
    if (zoom > 0) {
        // Retain normal tracking of both fighters, with more recovery space on
        // either side. Widen the tracking limits too: distance alone still
        // clamps an offstage fighter to the stage's original camera bounds.
        stc_stage->cambound_left -= 80 * zoom;
        stc_stage->cambound_right += 80 * zoom;
        stc_stage->cambound_top += 40 * zoom;
        stc_stage->cambound_bottom -= 40 * zoom;
        stc_stage->x34 *= 1 + 0.5f * zoom;
        stc_stage->x38 *= 1 + 0.5f * zoom;
    }
    if (ZoomCamera_Bottom) {
        float margin = ZOOM_CAMERA_BLAST_MARGIN * zoom;
        ZoomCamera_Bottom->cam_pos.Y = ZoomCamera_BottomY();
        ZoomCamera_Bottom->boundbottom_proj = ZoomCamera_Bottom->boundbottom_curr = -margin;
        ZoomCamera_Bottom->kind = zoom > 0 ? 0 : 1; // 1 = not focused
        // The limits are in the stage's own coordinates, as stc_stage's blast
        // zones are: the stage's camera offset is all that separates them from
        // the world's. Lower them to let the subject's box through.
        float offset = Stage_GetBlastzoneBottom() - stc_stage->blastzoneBottom;
        float below = ZoomCamera_BottomY() - margin - offset;
        if (zoom > 0 && stc_stage->cambound_bottom > below)
            stc_stage->cambound_bottom = below;
    }
    Match_SetNormalCamera();
    Match_CorrectCamera();
}

/* Keep the bottom subject under the fighters, at x, so it only ever stretches
 * the camera down, never sideways. Call every frame. */
static void ZoomCamera_Follow(float x) {
    if (!ZoomCamera_Bottom)
        return;
    ZoomCamera_Bottom->cam_pos.X = x;
    ZoomCamera_Bottom->cam_pos.Y = ZoomCamera_BottomY();
}

/* The match has just built the stage's camera: keep it, then apply the zoom. */
static void ZoomCamera_Init(float zoom, int show_blast_bottom) {
    ZoomCamera_Normal.left = stc_stage->cambound_left;
    ZoomCamera_Normal.right = stc_stage->cambound_right;
    ZoomCamera_Normal.top = stc_stage->cambound_top;
    ZoomCamera_Normal.bottom = stc_stage->cambound_bottom;
    ZoomCamera_Normal.min_distance = stc_stage->x34;
    ZoomCamera_Normal.max_distance = stc_stage->x38;
    // A retried event may keep the last match's pointer; that subject is gone.
    ZoomCamera_Bottom = 0;
    if (show_blast_bottom) {
        CmSubject *cam = CameraSubject_Alloc();
        cam->boundleft_proj = cam->boundleft_curr = 0;
        cam->boundright_proj = cam->boundright_curr = 0;
        cam->boundtop_proj = cam->boundtop_curr = 0;
        ZoomCamera_Bottom = cam;
    }
    ZoomCamera_Zoom = zoom;
    ZoomCamera_Follow(0);
    ZoomCamera_Apply(zoom);
}

#endif
