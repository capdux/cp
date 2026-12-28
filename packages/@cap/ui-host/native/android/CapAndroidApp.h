// Origin: Ported from _ref/blood/pkg/ui/android/AndroidApp.h (MIT, anomalyco/blood, commit 302a713fa5f2)
// C23 ABI contract between a CP app cdylib and an Android ANativeActivity / CapView host
// driving `@cap/ui/android` (`AndroidSurface<Msg>`, main / UI thread only).
//
// Coordinates are encoded in 1/16 logical density-independent points (dp); timestamps
// are monotonic nanoseconds. `handle` is an opaque, non-zero generational ID (never a
// raw pointer); 0 denotes open failure or an invalid handle.
//
// The native ANativeActivity / ALooper / Vulkan 1.1 C23 host implementation lives
// beside this header under host/.
#ifndef CAP_ANDROID_APP_H
#define CAP_ANDROID_APP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Wire HostEvent.kind constants (matching @cap/ui/src/window/coreEvents.cp & cap_ui_host.h).
#define CAP_ANDROID_EV_TICK        1u
#define CAP_ANDROID_EV_RESIZE      2u
#define CAP_ANDROID_EV_MOVE        3u
#define CAP_ANDROID_EV_DOWN        4u
#define CAP_ANDROID_EV_UP          5u
#define CAP_ANDROID_EV_SCROLL      6u
#define CAP_ANDROID_EV_KEY         7u
#define CAP_ANDROID_EV_TEXT        8u
#define CAP_ANDROID_EV_MENU        9u
#define CAP_ANDROID_EV_QUIT        10u
#define CAP_ANDROID_EV_HOTKEY      11u
#define CAP_ANDROID_EV_BLUR        12u
#define CAP_ANDROID_EV_FOCUS       13u
#define CAP_ANDROID_EV_MODS        14u
#define CAP_ANDROID_EV_PREEDIT     15u
#define CAP_ANDROID_EV_COMMIT      16u
#define CAP_ANDROID_EV_A11Y_ACTION 17u
#define CAP_ANDROID_EV_KEY_UP      18u

// Request bitfield returned by cap_android_event (matching AndroidSurface.requests).
// Bits 8..31 carry the active editor's UTF-8 byte budget (0 closes the IME session).
#define CAP_ANDROID_REQ_WANTS_FRAME    1u
#define CAP_ANDROID_REQ_WANTS_KEYBOARD 2u
#define CAP_ANDROID_REQ_SNAPSHOT       4u
#define CAP_ANDROID_REQ_HANDLED        8u
#define CAP_ANDROID_REQ_DRAGGING       16u
#define CAP_ANDROID_REQ_BACK           32u
#define CAP_ANDROID_REQ_CAPTURE        64u
#define CAP_ANDROID_REQ_STOP_FLING     CAP_ANDROID_REQ_CAPTURE
#define CAP_ANDROID_REQ_BACK_PREVIEW   128u
#define CAP_ANDROID_EDITOR_BYTES_SHIFT 8u
#define CAP_ANDROID_MAX_EDITOR_BYTES   0x00FFFFFFu

// Upstream Blood ABI macro aliases for native_activity.c / view_jni.inc compatibility.
#define BLOOD_ANDROID_EV_TICK          CAP_ANDROID_EV_TICK
#define BLOOD_ANDROID_EV_RESIZE        CAP_ANDROID_EV_RESIZE
#define BLOOD_ANDROID_EV_MOVE          CAP_ANDROID_EV_MOVE
#define BLOOD_ANDROID_EV_DOWN          CAP_ANDROID_EV_DOWN
#define BLOOD_ANDROID_EV_UP            CAP_ANDROID_EV_UP
#define BLOOD_ANDROID_EV_SCROLL        CAP_ANDROID_EV_SCROLL
#define BLOOD_ANDROID_EV_KEY           CAP_ANDROID_EV_KEY
#define BLOOD_ANDROID_EV_TEXT          CAP_ANDROID_EV_TEXT
#define BLOOD_ANDROID_EV_MENU          CAP_ANDROID_EV_MENU
#define BLOOD_ANDROID_EV_QUIT          CAP_ANDROID_EV_QUIT
#define BLOOD_ANDROID_EV_HOTKEY        CAP_ANDROID_EV_HOTKEY
#define BLOOD_ANDROID_EV_BLUR          CAP_ANDROID_EV_BLUR
#define BLOOD_ANDROID_EV_FOCUS         CAP_ANDROID_EV_FOCUS
#define BLOOD_ANDROID_EV_MODS          CAP_ANDROID_EV_MODS
#define BLOOD_ANDROID_EV_PREEDIT       CAP_ANDROID_EV_PREEDIT
#define BLOOD_ANDROID_EV_COMMIT        CAP_ANDROID_EV_COMMIT
#define BLOOD_ANDROID_EV_A11Y_ACTION   CAP_ANDROID_EV_A11Y_ACTION
#define BLOOD_ANDROID_EV_KEY_UP        CAP_ANDROID_EV_KEY_UP
#define BLOOD_ANDROID_REQ_WANTS_FRAME    CAP_ANDROID_REQ_WANTS_FRAME
#define BLOOD_ANDROID_REQ_WANTS_KEYBOARD CAP_ANDROID_REQ_WANTS_KEYBOARD
#define BLOOD_ANDROID_REQ_SNAPSHOT       CAP_ANDROID_REQ_SNAPSHOT
#define BLOOD_ANDROID_REQ_HANDLED        CAP_ANDROID_REQ_HANDLED
#define BLOOD_ANDROID_REQ_DRAGGING       CAP_ANDROID_REQ_DRAGGING
#define BLOOD_ANDROID_REQ_BACK           CAP_ANDROID_REQ_BACK
#define BLOOD_ANDROID_REQ_CAPTURE        CAP_ANDROID_REQ_CAPTURE
#define BLOOD_ANDROID_REQ_STOP_FLING     CAP_ANDROID_REQ_STOP_FLING
#define BLOOD_ANDROID_REQ_BACK_PREVIEW   CAP_ANDROID_REQ_BACK_PREVIEW
#define BLOOD_ANDROID_EDITOR_BYTES_SHIFT CAP_ANDROID_EDITOR_BYTES_SHIFT
#define BLOOD_ANDROID_MAX_EDITOR_BYTES   CAP_ANDROID_MAX_EDITOR_BYTES

// Open a surface instance, optionally restoring from `snapshot[0..snapshot_len]`.
// Returns an opaque non-zero generational handle, or 0 on failure.
uint64_t cap_android_open(const uint8_t *snapshot, size_t snapshot_len);
uint64_t blood_android_open(const uint8_t *snapshot, size_t snapshot_len);

// Close and release the surface identified by `handle`. Returns true if it was active.
bool cap_android_close(uint64_t handle);
bool blood_android_close(uint64_t handle);

// Deliver one wire HostEvent to `handle`. Returns packed CAP_ANDROID_REQ_* bits with
// the editor UTF-8 byte budget shifted left by CAP_ANDROID_EDITOR_BYTES_SHIFT.
uint32_t cap_android_event(
    uint64_t handle,
    uint32_t kind,
    uint32_t mods,
    int32_t a,
    int32_t b,
    uint64_t now_ns,
    bool reduce_motion,
    const uint8_t *text,
    size_t text_len);

uint32_t blood_android_event(
    uint64_t handle,
    uint32_t kind,
    uint32_t mods,
    int32_t a,
    int32_t b,
    uint64_t now_ns,
    bool reduce_motion,
    const uint8_t *text,
    size_t text_len);

// Write a serialized state snapshot for `handle` into `out[0..cap]`. Pass `(NULL, 0)` to
// query the required byte length. Returns required byte length, or 0 on error.
uint64_t cap_android_snapshot(uint64_t handle, uint8_t *out, size_t cap);
uint64_t blood_android_snapshot(uint64_t handle, uint8_t *out, size_t cap);

// Thread-local trap record helpers (1-based trap kind, or 0 for none).
int32_t cap_last_trap_code(void);
const char *cap_last_trap_msg(void);
int32_t blood_last_trap_code(void);
const char *blood_last_trap_msg(void);

#ifdef __cplusplus
}
#endif
#endif /* CAP_ANDROID_APP_H */
