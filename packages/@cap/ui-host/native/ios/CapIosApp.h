// Origin: Adapted from _ref/blood/pkg/ui/ios/BloodViewController.m and surface.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// C ABI contract shared between the iOS UIKit + Metal host (`CapViewController.m`) and a
// compiled CP `@cap/ui/ios` application archive. Main thread only.
#ifndef CAP_IOS_APP_H
#define CAP_IOS_APP_H

#include <stddef.h>
#include <stdint.h>
#include "../include/cap_ui_host.h"

#ifdef __cplusplus
extern "C" {
#endif

// HostEvent wire kinds matching `@cap/ui/src/ios/surface.cp` and `cap_ui_host.h`.
#define CAP_IOS_EV_TICK        UI_EV_TICK
#define CAP_IOS_EV_RESIZE      UI_EV_RESIZE
#define CAP_IOS_EV_MOVE        UI_EV_MOVE
#define CAP_IOS_EV_DOWN        UI_EV_DOWN
#define CAP_IOS_EV_UP          UI_EV_UP
#define CAP_IOS_EV_SCROLL      UI_EV_SCROLL
#define CAP_IOS_EV_KEY         UI_EV_KEY
#define CAP_IOS_EV_BLUR        UI_EV_BLUR
#define CAP_IOS_EV_PREEDIT     UI_EV_PREEDIT
#define CAP_IOS_EV_COMMIT      UI_EV_COMMIT
#define CAP_IOS_EV_A11Y_ACTION UI_EV_A11Y_ACTION
#define CAP_IOS_EV_SELECT      256u

// Request flags returned by `cap_ios_event` (bit 3 / 8 reserved for host key-handled replies).
#define CAP_IOS_REQ_WANTS_FRAME    1u
#define CAP_IOS_REQ_WANTS_KEYBOARD 2u
#define CAP_IOS_REQ_SNAPSHOT       4u
#define CAP_IOS_REQ_DRAGGING       16u

// Accessibility roles & flags matching `@cap/ui/src/a11y.cp` (`UI_A11Y_*`).
#define CAP_IOS_A11Y_ROLE_BUTTON     7u
#define CAP_IOS_A11Y_ROLE_TEXT_FIELD 8u
#define CAP_IOS_A11Y_ROLE_SWITCH     9u

#define CAP_IOS_A11Y_FLAG_CHECKED    1u
#define CAP_IOS_A11Y_FLAG_SELECTED   4u
#define CAP_IOS_A11Y_FLAG_DISABLED   8u

#define CAP_IOS_A11Y_ACT_PRESS       1u
#define CAP_IOS_A11Y_ACT_FOCUS       2u
#define CAP_IOS_A11Y_ACT_VOICE       3u

// --- App-side lifecycle & event entry points exported by the CP iOS archive ---

/// Opens a new CP iOS surface handle, optionally restoring from `snapshot_ptr[0..snapshot_len]`.
uint64_t cap_ios_open(const uint8_t *snapshot_ptr, uint64_t snapshot_len);

/// Closes and releases a CP iOS surface handle opened by `cap_ios_open`.
void cap_ios_close(uint64_t handle);

/// Dispatches one wire event (points in 1/16 pt, monotonic ns) and returns `CAP_IOS_REQ_*`
/// plus `(editor_bytes << 8)` in the upper 24 bits.
uint32_t cap_ios_event(
    uint64_t handle,
    uint32_t kind,
    uint32_t mods,
    int32_t a,
    int32_t b,
    uint64_t time_ns,
    uint32_t reduce_motion,
    const uint8_t *text_ptr,
    uint64_t text_len
);

/// Writes the serialized state snapshot into `out_ptr[0..out_cap]`; returns required byte length.
uint64_t cap_ios_snapshot(uint64_t handle, uint8_t *out_ptr, uint64_t out_cap);

/// Last runtime trap/error status for diagnostics when `cap_ios_open` or `cap_ios_event` fails.
uint32_t    cap_ios_last_error_code(void);
const char *cap_ios_last_error_msg(void);

// --- Host-side callbacks implemented by `CapViewController.m` (borrowed only during frame) ---

float cap_ios_ui_measure_text(
    uint64_t handle,
    const uint8_t *text_ptr, uint64_t text_len,
    float size_pt, uint64_t weight,
    const uint8_t *family_ptr, uint64_t family_len
);

uint64_t cap_ios_ui_font_metrics(
    uint64_t handle, float size_pt, uint64_t face, float *out4, uint64_t out_cap
);

uint64_t cap_ios_ui_toggle_fullscreen(uint64_t handle);

uint64_t cap_ios_ui_present_frame(
    uint64_t handle,
    const CapQuadInst *quads, uint64_t quad_count,
    const CapTriInst *tris, uint64_t tri_count,
    const CapIconRun *icons, uint64_t icon_count,
    const CapTextRun *runs, uint64_t run_count,
    const uint8_t *text_bytes, uint64_t text_len,
    const CapStrokeInst *strokes, uint64_t stroke_count,
    const CapImageInst *images, uint64_t image_count,
    const CapClipRect *clips, uint64_t clip_count,
    uint64_t flags,
    uint64_t sidebar_w_milli
);

uint64_t cap_ios_ui_a11y_update(
    uint64_t handle,
    const CapA11yNode *nodes, uint64_t count,
    const uint64_t *removed, uint64_t removed_count,
    const uint8_t *text_bytes, uint64_t text_len,
    uint64_t focus_id,
    uint64_t focus_changed
);

uint64_t cap_ios_ui_a11y_announce(
    uint64_t handle, const uint8_t *text_bytes, uint64_t text_len, uint64_t polite
);

uint64_t cap_ios_ui_set_ime_cursor(
    uint64_t handle, const CapImeCursor *cursor, uint64_t count
);

#ifdef __cplusplus
}
#endif

#endif /* CAP_IOS_APP_H */
