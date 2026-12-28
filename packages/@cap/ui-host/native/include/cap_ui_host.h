// Origin: Derived from _ref/blood/pkg/ui/{ui_host_abi.h,ui_host_abi_gen.h} (MIT, anomalyco/blood, commit 302a713fa5f2)
// Unified cross-platform C ABI for @cap/ui-host (`libcp_ui_host.so` / `.dylib` / `.dll`).
#ifndef CAP_UI_HOST_H
#define CAP_UI_HOST_H

#include "cap_ui_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CAP_UI_HOST_ABI_VERSION   1u

// Window open kinds & flags (matching Blood UI_WINDOW_*)
#define UI_WINDOW_STANDARD        0u
#define UI_WINDOW_FLOATING_PANEL  1u
#define UI_WINDOW_OVERLAY_HUD     2u
#define UI_WINDOW_KIND_MASK       0x7Fu
#define UI_WINDOW_START_HIDDEN    0x80u
#define UI_WINDOW_HEADLESS_DAEMON 0x100u
#define UI_WINDOW_NO_KEY          0x200u
#define UI_WINDOW_IGNORES_MOUSE   0x400u
#define UI_WINDOW_ACTIVATING      0x800u
#define UI_WINDOW_UNIFIED_TOOLBAR 0x1000u
#define UI_WINDOW_SCALE_1X        0x2000u
#define UI_WINDOW_LIGHT           0x4000u
#define UI_WINDOW_TABBED          0x8000u

#ifndef UI_MAX_WINDOWS
#define UI_MAX_WINDOWS            16u
#endif

// Window stacking levels
#define UI_WINDOW_LEVEL_NORMAL       0u
#define UI_WINDOW_LEVEL_FLOATING     1u
#define UI_WINDOW_LEVEL_STATUS       2u
#define UI_WINDOW_LEVEL_POPUP        3u
#define UI_WINDOW_LEVEL_SCREEN_SAVER 4u

// Pointer cursor shapes
#define UI_CURSOR_DEFAULT   0u
#define UI_CURSOR_POINTER   1u
#define UI_CURSOR_TEXT      2u
#define UI_CURSOR_RESIZE_EW 3u
#define UI_CURSOR_RESIZE_NS 4u

// Present flags
#define UI_PRESENT_OFFSCREEN 0x8u
#define UI_PRESENT_SYNC_TX   0x10u

// Backend kinds returned by cap_ui_backend_kind
#define CAP_UI_BACKEND_HEADLESS 0u
#define CAP_UI_BACKEND_WAYLAND  1u
#define CAP_UI_BACKEND_X11      2u
#define CAP_UI_BACKEND_METAL    3u
#define CAP_UI_BACKEND_D3D12    4u

// HostEvent.kind discriminants (matching Blood shell_core + ui_host_abi.h)
#define UI_EV_TICK        1u
#define UI_EV_RESIZE      2u
#define UI_EV_MOVE        3u
#define UI_EV_DOWN        4u
#define UI_EV_UP          5u
#define UI_EV_SCROLL      6u
#define UI_EV_KEY         7u
#define UI_EV_TEXT        8u
#define UI_EV_QUIT        10u
#define UI_EV_HOTKEY      11u
#define UI_EV_BLUR        12u
#define UI_EV_FOCUS       13u
#define UI_EV_MODS        14u
#define UI_EV_PREEDIT     15u
#define UI_EV_COMMIT      16u
#define UI_EV_A11Y_ACTION 17u
#define UI_EV_KEY_UP      18u
#define UI_EV_REOPEN      19u

#define UI_COMMIT_COMPOSED 1u
#define UI_QUIT_APP        1u

// Wire key codes
#define UI_KEY_TAB        9
#define UI_KEY_ENTER      13
#define UI_KEY_ESCAPE     27
#define UI_KEY_SPACE      32
#define UI_KEY_BACKSPACE  127
#define UI_KEY_UP         0xF700
#define UI_KEY_DOWN       0xF701
#define UI_KEY_LEFT       0xF702
#define UI_KEY_RIGHT      0xF703
#define UI_KEY_F1         0xF704
#define UI_KEY_F2         0xF705
#define UI_KEY_F3         0xF706
#define UI_KEY_F4         0xF707
#define UI_KEY_F5         0xF708
#define UI_KEY_F6         0xF709
#define UI_KEY_F7         0xF70A
#define UI_KEY_F8         0xF70B
#define UI_KEY_F9         0xF70C
#define UI_KEY_F10        0xF70D
#define UI_KEY_F11        0xF70E
#define UI_KEY_F12        0xF70F
#define UI_KEY_INSERT     0xF727
#define UI_KEY_DELETE     0xF728
#define UI_KEY_HOME       0xF729
#define UI_KEY_END        0xF72B
#define UI_KEY_PAGE_UP    0xF72C
#define UI_KEY_PAGE_DOWN  0xF72D

// Modifiers, buttons & scroll phases
#define UI_MOD_CMD    1u
#define UI_MOD_SHIFT  2u
#define UI_MOD_OPT    4u
#define UI_MOD_CTRL   8u
#define UI_MOD_REPEAT 16u

#define UI_BUTTON_LEFT   0u
#define UI_BUTTON_RIGHT  1u
#define UI_BUTTON_MIDDLE 2u
#define UI_BUTTON_SHIFT  16u
#define UI_BUTTON_MASK   0x00030000u

#define UI_WHEEL_PHASE_NONE       0u
#define UI_WHEEL_PHASE_MAY_BEGIN  1u
#define UI_WHEEL_PHASE_BEGAN      2u
#define UI_WHEEL_PHASE_CHANGED    3u
#define UI_WHEEL_PHASE_STATIONARY 4u
#define UI_WHEEL_PHASE_ENDED      5u
#define UI_WHEEL_PHASE_CANCELLED  6u
#define UI_WHEEL_PHASE_SHIFT      16u
#define UI_WHEEL_MOMENTUM_SHIFT   19u
#define UI_WHEEL_PHASE_MASK       (0x7u << UI_WHEEL_PHASE_SHIFT)
#define UI_WHEEL_MOMENTUM_MASK    (0x7u << UI_WHEEL_MOMENTUM_SHIFT)
#define UI_WHEEL_PRECISE          (1u << 22)

// External texture & pixel order constants
#define UI_IMAGE_EXTERNAL  0x80000000u
#define UI_MAX_EXTERNAL    64u
#define UI_MAX_IMAGES      128u
#define UI_PIXEL_RGBA8     0u
#define UI_PIXEL_BGRA8     1u

// Display flags
#define UI_DISPLAY_HAS_NOTCH       1u
#define UI_DISPLAY_IS_PRIMARY      2u
#define UI_DISPLAY_TOP_LEFT_ORIGIN 4u

// Capabilities bits
#define UI_CAP_TRIS              (1uLL << 0)
#define UI_CAP_ICONS             (1uLL << 1)
#define UI_CAP_GLASS             (1uLL << 2)
#define UI_CAP_HAPTICS           (1uLL << 3)
#define UI_CAP_HOTKEYS           (1uLL << 4)
#define UI_CAP_EXTERNAL_TEX      (1uLL << 5)
#define UI_CAP_SHADER_RELOAD     (1uLL << 6)
#define UI_CAP_UI_SCALE          (1uLL << 7)
#define UI_CAP_PANEL_ORIGIN      (1uLL << 8)
#define UI_CAP_LAYER_OVERLAY     (1uLL << 9)
#define UI_CAP_SCREEN_SHARE_PRIV (1uLL << 10)
#define UI_CAP_DOCK_ICON         (1uLL << 11)
#define UI_CAP_HIDE_TO_APP       (1uLL << 12)
#define UI_CAP_A11Y              (1uLL << 13)
#define UI_CAP_IME               (1uLL << 14)
#define UI_CAP_QUAD_FROST        (1uLL << 18)
#define UI_CAP_HSCROLL           (1uLL << 19)
#define UI_CAP_VULKAN_GPU        (1uLL << 20)

// Quad, Image, Stroke, Tri, TextRun encoding bits (parity with @cap/ui/src/gpu/abi.cp)
#define UI_QUAD_RECT           0u
#define UI_QUAD_VIBRANCY       1u
#define UI_QUAD_GLASS          2u
#define UI_QUAD_GLASS_PILL     3u
#define UI_QUAD_GLOW           4u
#define UI_QUAD_GRADIENT       5u
#define UI_QUAD_SQUIRCLE       1u
#define UI_QUAD_OVERLAY        4u
#define UI_QUAD_FROST          16u
#define UI_QUAD_CLIP_INDEX     32u
#define UI_IMAGE_CLIP_INDEX    32u
#define UI_DRAW_BAND_SHIFT     8u
#define UI_DRAW_BAND_MASK      0xFF00u
#define UI_RUN_BANDED          8u
#define UI_RUN_CLIP_INDEX      64u
#define UI_RUN_OVERLAY         128u
#define UI_STROKE_LINE         0u
#define UI_STROKE_BEZIER       1u
#define UI_STROKE_ARC          2u
#define UI_STROKE_OVERLAY      4u
#define UI_NO_CLIP             0xFFFFFFFFu

// Exported C ABI functions
uint32_t cap_ui_abi_version(void);
uint64_t cap_ui_capabilities(void);
uint64_t cap_ui_now_ns(void);

uint64_t cap_ui_open(uint64_t w, uint64_t h, const uint8_t *title_ptr, uint64_t title_len, uint64_t kind);
uint64_t cap_ui_close(uint64_t host);
uint64_t cap_ui_set_visible(uint64_t host, uint64_t visible);
uint64_t cap_ui_set_title(uint64_t host, const uint8_t *title_ptr, uint64_t title_len);
uint64_t cap_ui_set_theme(uint64_t host, uint64_t light);
uint64_t cap_ui_set_window_level(uint64_t host, uint64_t level);
void     cap_ui_set_logical_size(uint64_t host, uint32_t w_pt, uint32_t h_pt);
uint64_t cap_ui_set_min_size(uint64_t host, float min_w_pt, float min_h_pt);
uint64_t cap_ui_set_cursor(uint64_t host, uint32_t kind);
uint64_t cap_ui_set_ui_scale(uint64_t host, uint64_t scale_milli);
float    cap_ui_ui_scale(uint64_t host);
uint64_t cap_ui_set_glass(uint64_t host, const CapGlassKnobs *knobs_ptr, uint64_t knobs_len);
uint64_t cap_ui_toggle_fullscreen(uint64_t host);
uint32_t cap_ui_backend_kind(uint64_t host);
uint64_t cap_ui_display_metrics(uint64_t host, CapDisplayMetrics *out_ptr);
uint64_t cap_ui_window_size(uint64_t host, uint32_t *out_w, uint32_t *out_h);

uint64_t cap_ui_post_event(uint64_t host, uint64_t kind, uint64_t mods, int64_t a, int64_t b);
uint64_t cap_ui_poll(uint64_t host, uint64_t wait_ms, CapHostEvent *ev_ptr, uint64_t ev_cap);
uint64_t cap_ui_push_scroll_event(uint64_t host, float dx_pt, float dy_pt, uint32_t mods, uint32_t precise);

uint64_t cap_ui_set_ime_cursor(uint64_t host, const CapImeCursor *cursor_ptr);
uint64_t cap_ui_ime_inject_preedit(uint64_t host, const uint8_t *text_ptr, uint64_t text_len, int32_t cursor_begin, int32_t cursor_end);
uint64_t cap_ui_ime_inject_commit(uint64_t host, const uint8_t *text_ptr, uint64_t text_len, uint32_t composed);
uint64_t cap_ui_ime_preedit(uint64_t host, uint8_t *out_ptr, uint64_t out_cap);
uint64_t cap_ui_ime_commit(uint64_t host, uint8_t *out_ptr, uint64_t out_cap);

uint64_t cap_ui_present_frame(
    uint64_t host,
    const CapQuadInst *quads_ptr, uint64_t quads_len,
    const CapTriInst *tris_ptr, uint64_t tris_len,
    const CapIconRun *icons_ptr, uint64_t icons_len,
    const CapTextRun *runs_ptr, uint64_t runs_len,
    const uint8_t *text_bytes_ptr, uint64_t text_bytes_len,
    const CapStrokeInst *strokes_ptr, uint64_t strokes_len,
    const CapImageInst *images_ptr, uint64_t images_len,
    const CapClipRect *clips_ptr, uint64_t clips_len,
    uint64_t flags,
    uint64_t sidebar_w_milli
);
uint64_t cap_ui_gpu_fence(uint64_t host, uint64_t token);
uint64_t cap_ui_readback_rgba(uint64_t host, uint8_t *dst_ptr, uint64_t dst_cap, uint32_t *out_w, uint32_t *out_h);
uint32_t cap_ui_is_vulkan_active(uint64_t host);
uint32_t cap_ui_gpu_device_name(uint64_t host, char *dst, uint32_t cap);

uint64_t cap_ui_upload_image(uint64_t host, uint64_t id, const uint8_t *rgba_ptr, uint64_t rgba_len, uint64_t w, uint64_t h);
uint64_t cap_ui_release_image(uint64_t host, uint64_t id);
uint64_t cap_ui_set_external_surface(uint64_t host, uint64_t slot, const uint8_t *rgba_ptr, uint32_t w, uint32_t h, uint32_t stride, uint32_t order);
uint64_t cap_ui_clear_external_surface(uint64_t host, uint64_t slot);
uint64_t cap_ui_external_surface_info(uint64_t host, uint64_t slot, uint32_t *out_w, uint32_t *out_h, uint64_t *out_gen);

uint64_t cap_ui_register_font(uint64_t host, uint64_t face, const uint8_t *spec_ptr, uint64_t spec_len, uint64_t weight);
uint64_t cap_ui_measure_text(
    uint64_t host,
    const uint8_t *text_ptr, uint64_t text_len,
    float size_pt, uint64_t weight,
    const uint8_t *family_ptr, uint64_t family_len,
    float *out_w, float *out_ascent, float *out_descent, uint32_t *out_glyph_count
);
uint64_t cap_ui_font_metrics(uint64_t host, float size_pt, uint64_t face, float out4[4]);
uint64_t cap_ui_shape_run(uint64_t host, const uint8_t *text_ptr, uint64_t text_len, float size_pt, uint64_t face, CapShapedGlyph *out_glyphs, uint64_t out_cap);
uint64_t cap_ui_rasterize_glyph(
    uint64_t host, uint32_t gid, float size_pt, uint64_t face,
    uint8_t *dst_alpha, uint64_t dst_cap,
    uint32_t *out_w, uint32_t *out_h, int32_t *out_bx, int32_t *out_by
);

uint64_t cap_ui_clipboard_write(uint64_t host, const uint8_t *text_ptr, uint64_t text_len);
uint64_t cap_ui_clipboard_read(uint64_t host, uint8_t *out_ptr, uint64_t out_cap);
uint64_t cap_ui_a11y_update(uint64_t host, const CapA11yNode *nodes_ptr, uint64_t nodes_len, uint64_t focus_id);

#ifdef __cplusplus
}
#endif

#endif /* CAP_UI_HOST_H */
