// Origin: Derived from _ref/blood/pkg/ui/linux/{shell_linux.c,wayland_linux.c,x11_linux.c,text_linux.c}
// (MIT, anomalyco/blood, commit 302a713fa5f2)
// Native Linux Window, 2-Layer 6-Band GPU Compositor, FreeType2+HarfBuzz+Fontconfig Text Engine,
// Wayland text-input-v3 CJK IME, and Wayland/X11 Horizontal+Vertical Scroll implementation.
#define _POSIX_C_SOURCE 200809L

#include "cap_ui_host.h"
#include "cap_ui_host_table.h"
#include "vulkan_linux.h"

#include <errno.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include <wayland-client.h>
#include <xcb/xcb.h>
#include <xkbcommon/xkbcommon.h>
#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_TRUETYPE_TABLES_H
#include <hb.h>
#include <hb-ft.h>

#ifdef CAP_UI_HAS_WGPU
// Optional hardware wgpu-native hook (see _ref/blood/pkg/ui/linux/wgpu_linux.c & shaders.wgsl.inc)
#include <webgpu/webgpu.h>
#endif

#define CAP_INBOX_CAP      256u
#define CAP_FACE_SLOTS     32u
#define CAP_PATH_CAP       512u
#define CAP_IME_BUF_CAP    4096u
#define CAP_CLIP_BUF_CAP   65536u
#define CAP_MAX_DIM        8192u

// ============================================================================
// Minimal Wayland zwp_text_input_v3 protocol wire descriptors (MIT, freedesktop)
// Allows real compositor binding without requiring wayland-protocols XML on host
// ============================================================================

struct zwp_text_input_manager_v3;
struct zwp_text_input_v3;

static const struct wl_interface *cap_ti_types_get[] = {
    NULL, // zwp_text_input_v3 (patched at init)
    &wl_seat_interface,
};
static const struct wl_interface *cap_ti_types_enter[] = {
    &wl_surface_interface,
};
static const struct wl_message cap_ti_v3_requests[] = {
    { "destroy", "", NULL },
    { "enable", "", NULL },
    { "disable", "", NULL },
    { "set_surrounding_text", "sii", NULL },
    { "set_text_change_cause", "u", NULL },
    { "set_content_type", "uu", NULL },
    { "set_cursor_rectangle", "iiii", NULL },
    { "commit", "", NULL },
};
static const struct wl_message cap_ti_v3_events[] = {
    { "enter", "o", cap_ti_types_enter },
    { "leave", "o", cap_ti_types_enter },
    { "preedit_string", "?sii", NULL },
    { "commit_string", "?s", NULL },
    { "delete_surrounding_text", "uu", NULL },
    { "done", "u", NULL },
};
static const struct wl_interface cap_zwp_text_input_v3_interface = {
    "zwp_text_input_v3", 1,
    8, cap_ti_v3_requests,
    6, cap_ti_v3_events,
};
static const struct wl_message cap_ti_mgr_requests[] = {
    { "destroy", "", NULL },
    { "get_text_input", "no", cap_ti_types_get },
};
static const struct wl_interface cap_zwp_text_input_manager_v3_interface = {
    "zwp_text_input_manager_v3", 1,
    2, cap_ti_mgr_requests,
    0, NULL,
};

struct cap_zwp_text_input_v3_listener {
    void (*enter)(void *data, struct zwp_text_input_v3 *ti, struct wl_surface *surface);
    void (*leave)(void *data, struct zwp_text_input_v3 *ti, struct wl_surface *surface);
    void (*preedit_string)(void *data, struct zwp_text_input_v3 *ti, const char *text, int32_t cursor_begin, int32_t cursor_end);
    void (*commit_string)(void *data, struct zwp_text_input_v3 *ti, const char *text);
    void (*delete_surrounding_text)(void *data, struct zwp_text_input_v3 *ti, uint32_t before_length, uint32_t after_length);
    void (*done)(void *data, struct zwp_text_input_v3 *ti, uint32_t serial);
};

static inline void cap_ti_v3_enable(struct zwp_text_input_v3 *ti) {
    wl_proxy_marshal_flags((struct wl_proxy *)ti, 1, NULL, wl_proxy_get_version((struct wl_proxy *)ti), 0);
}
static inline void cap_ti_v3_disable(struct zwp_text_input_v3 *ti) {
    wl_proxy_marshal_flags((struct wl_proxy *)ti, 2, NULL, wl_proxy_get_version((struct wl_proxy *)ti), 0);
}
static inline void cap_ti_v3_set_cursor_rectangle(struct zwp_text_input_v3 *ti, int32_t x, int32_t y, int32_t w, int32_t h) {
    wl_proxy_marshal_flags((struct wl_proxy *)ti, 6, NULL, wl_proxy_get_version((struct wl_proxy *)ti), 0, x, y, w, h);
}
static inline void cap_ti_v3_commit(struct zwp_text_input_v3 *ti) {
    wl_proxy_marshal_flags((struct wl_proxy *)ti, 7, NULL, wl_proxy_get_version((struct wl_proxy *)ti), 0);
}
static inline void cap_ti_v3_destroy(struct zwp_text_input_v3 *ti) {
    wl_proxy_marshal_flags((struct wl_proxy *)ti, 0, NULL, wl_proxy_get_version((struct wl_proxy *)ti), WL_MARSHAL_FLAG_DESTROY);
}
static inline void cap_ti_mgr_destroy(struct zwp_text_input_manager_v3 *mgr) {
    wl_proxy_marshal_flags((struct wl_proxy *)mgr, 0, NULL, wl_proxy_get_version((struct wl_proxy *)mgr), WL_MARSHAL_FLAG_DESTROY);
}
static inline struct zwp_text_input_v3 *cap_ti_mgr_get(struct zwp_text_input_manager_v3 *mgr, struct wl_seat *seat) {
    cap_ti_types_get[0] = &cap_zwp_text_input_v3_interface;
    return (struct zwp_text_input_v3 *)wl_proxy_marshal_flags(
        (struct wl_proxy *)mgr, 1, &cap_zwp_text_input_v3_interface,
        wl_proxy_get_version((struct wl_proxy *)mgr), 0, NULL, seat
    );
}

// ============================================================================
// Math, IEEE-754 f16, sRGB & UTF-8 helpers
// ============================================================================

static uint64_t cap_mono_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0uLL;
    return (uint64_t)ts.tv_sec * 1000000000uLL + (uint64_t)ts.tv_nsec;
}

static inline float cap_clampf(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline int32_t cap_clamp_fp16(double pt) {
    double scaled = pt * 16.0;
    if (scaled > 2147483647.0) return INT32_MAX;
    if (scaled < -2147483648.0) return INT32_MIN;
    return (int32_t)llround(scaled);
}

static inline float cap_f16_to_f32(uint16_t h) {
    uint32_t sign = ((uint32_t)(h & 0x8000u)) << 16;
    uint32_t exp  = (h >> 10) & 0x1Fu;
    uint32_t mant = h & 0x03FFu;
    uint32_t bits = 0u;
    if (exp == 0u) {
        if (mant == 0u) {
            bits = sign;
        } else {
            exp = 127u - 14u;
            while ((mant & 0x0400u) == 0u) {
                mant <<= 1;
                exp--;
            }
            mant &= 0x03FFu;
            bits = sign | (exp << 23) | (mant << 13);
        }
    } else if (exp == 31u) {
        bits = sign | 0x7F800000u | (mant << 13);
    } else {
        bits = sign | ((exp + (127u - 15u)) << 23) | (mant << 13);
    }
    float out = 0.0f;
    memcpy(&out, &bits, sizeof(out));
    return out;
}

static inline float cap_srgb_u8_to_lin(uint8_t c) {
    if (c == 0u) return 0.0f;
    if (c == 255u) return 1.0f;
    float s = (float)c / 255.0f;
    return s <= 0.04045f ? (s / 12.92f) : powf((s + 0.055f) / 1.055f, 2.4f);
}

static inline uint8_t cap_lin_to_srgb_u8(float lin) {
    if (!(lin > 0.0f)) return 0u;
    if (lin >= 1.0f) return 255u;
    float s = lin <= 0.0031308f ? (lin * 12.92f) : (1.055f * powf(lin, 1.0f / 2.4f) - 0.055f);
    int v = (int)lroundf(cap_clampf(s, 0.0f, 1.0f) * 255.0f);
    return (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v));
}

// Blends premultiplied linear RGBA onto an RGBA8888 sRGB destination pixel
static inline void cap_blend_premul_lin(uint8_t *dst, float sr, float sg, float sb, float sa) {
    if (!(sa > 0.0f)) return;
    if (sa >= 0.9995f) {
        dst[0] = cap_lin_to_srgb_u8(sr);
        dst[1] = cap_lin_to_srgb_u8(sg);
        dst[2] = cap_lin_to_srgb_u8(sb);
        dst[3] = 255u;
        return;
    }
    float inv = 1.0f - sa;
    float da = (float)dst[3] / 255.0f;
    float dr = cap_srgb_u8_to_lin(dst[0]) * da;
    float dg = cap_srgb_u8_to_lin(dst[1]) * da;
    float db = cap_srgb_u8_to_lin(dst[2]) * da;
    float oa = sa + da * inv;
    float or_p = sr + dr * inv;
    float og_p = sg + dg * inv;
    float ob_p = sb + db * inv;
    if (oa > 1e-5f) {
        dst[0] = cap_lin_to_srgb_u8(or_p / oa);
        dst[1] = cap_lin_to_srgb_u8(og_p / oa);
        dst[2] = cap_lin_to_srgb_u8(ob_p / oa);
        int a8 = (int)lroundf(cap_clampf(oa, 0.0f, 1.0f) * 255.0f);
        dst[3] = (uint8_t)(a8 < 0 ? 0 : (a8 > 255 ? 255 : a8));
    }
}

static size_t cap_utf8_clamp(const uint8_t *s, size_t len, size_t off) {
    if (off >= len) return len;
    while (off > 0u && (s[off] & 0xC0u) == 0x80u) off--;
    return off;
}

// ============================================================================
// Surface, Image, Font, IME & Window State
// ============================================================================

typedef struct CapTextureSlot {
    uint8_t *pixels;
    uint32_t w;
    uint32_t h;
    uint32_t stride;
    uint32_t order;
    uint64_t gen;
    bool     used;
} CapTextureSlot;

typedef struct CapFaceSlot {
    char       path[CAP_PATH_CAP];
    int        index;
    bool       resolved;
    FT_Face    ft_face;
    hb_font_t *hb_font;
    float      loaded_px;
} CapFaceSlot;

typedef struct CapImeState {
    CapImeCursor cursor;
    uint8_t      preedit[CAP_IME_BUF_CAP];
    uint32_t     preedit_len;
    uint8_t      commit[CAP_IME_BUF_CAP];
    uint32_t     commit_len;
    // Double-buffered pending state matching Wayland text-input-v3 done commit
    uint8_t      pend_preedit[CAP_IME_BUF_CAP];
    uint32_t     pend_preedit_len;
    int32_t      pend_cb;
    int32_t      pend_ce;
    bool         has_pend_preedit;
    uint8_t      pend_commit[CAP_IME_BUF_CAP];
    uint32_t     pend_commit_len;
    bool         has_pend_commit;
    bool         pend_composed;
} CapImeState;

typedef struct CapHostWindow {
    pthread_mutex_t mu;
    uint32_t        backend;
    uint32_t        kind;
    uint32_t        w_pt;
    uint32_t        h_pt;
    uint32_t        fb_w;
    uint32_t        fb_h;
    float           scale;
    float           ui_scale;
    float           min_w_pt;
    float           min_h_pt;
    bool            visible;
    bool            light_theme;
    bool            fullscreen;
    uint32_t        window_level;
    uint32_t        cursor_kind;
    CapGlassKnobs   glass;
    char            title[256];

    // Offscreen RGBA8888 framebuffer (also used for readback & software compositor)
    uint8_t        *fb_rgba;
    size_t          fb_cap;
    uint64_t        fence_counter;
    CapVkRenderer  *vk;

    // External textures (1..64) and uploaded images (1..128)
    CapTextureSlot  ext_slots[UI_MAX_EXTERNAL];
    CapTextureSlot  images[UI_MAX_IMAGES];

    // Event ring buffer
    CapHostEvent    inbox[CAP_INBOX_CAP];
    uint32_t        inbox_head;
    uint32_t        inbox_tail;

    // IME state (shared by Wayland zwp_text_input_v3 + programmatic injection)
    CapImeState     ime;

    // Clipboard & A11y summary
    uint8_t        *clipboard;
    size_t          clipboard_len;
    uint64_t        a11y_node_count;
    uint64_t        a11y_focus_id;

    // FreeType2 + HarfBuzz + Fontconfig
    FT_Library      ft_lib;
    hb_buffer_t    *hb_buf;
    CapFaceSlot     faces[CAP_FACE_SLOTS];

    // Optional live Wayland display handles (non-NULL when WAYLAND_DISPLAY connected)
    struct wl_display                *wl_dpy;
    struct wl_registry               *wl_reg;
    struct wl_compositor             *wl_comp;
    struct wl_surface                *wl_surf;
    struct wl_seat                   *wl_seat;
    struct wl_pointer                *wl_ptr;
    struct wl_keyboard               *wl_kbd;
    struct zwp_text_input_manager_v3 *wl_ti_mgr;
    struct zwp_text_input_v3         *wl_ti;
    bool                              wl_axis_fine;
    double                            ptr_x;
    double                            ptr_y;
    struct xkb_context               *xkb_ctx;
    struct xkb_keymap                *xkb_keymap;
    struct xkb_state                 *xkb_state;

    // Optional live X11/XCB connection handles (non-NULL when DISPLAY connected)
    xcb_connection_t *xcb_conn;
    xcb_window_t      xcb_win;
} CapHostWindow;

static CapHostTable g_host_table = CAP_HOST_TABLE_INIT;

static bool cap_inbox_push_locked(CapHostWindow *w, CapHostEvent ev) {
    uint32_t next = (w->inbox_tail + 1u) % CAP_INBOX_CAP;
    if (next == w->inbox_head) {
        // Drop oldest event on overflow to avoid stalling input
        w->inbox_head = (w->inbox_head + 1u) % CAP_INBOX_CAP;
    }
    w->inbox[w->inbox_tail] = ev;
    w->inbox_tail = next;
    return true;
}

static bool cap_inbox_pop_locked(CapHostWindow *w, CapHostEvent *out) {
    if (w->inbox_head == w->inbox_tail) return false;
    *out = w->inbox[w->inbox_head];
    w->inbox_head = (w->inbox_head + 1u) % CAP_INBOX_CAP;
    return true;
}

// ============================================================================
// Unified Wayland text-input-v3 IME state machine (double-buffered commit/done)
// ============================================================================

static void cap_ime_set_pending_preedit_locked(CapHostWindow *w, const uint8_t *text, size_t len, int32_t cb, int32_t ce) {
    if (!text || len == 0u) {
        w->ime.pend_preedit_len = 0u;
        w->ime.pend_cb = 0;
        w->ime.pend_ce = 0;
        w->ime.has_pend_preedit = true;
        return;
    }
    if (len >= CAP_IME_BUF_CAP) len = CAP_IME_BUF_CAP - 1u;
    memcpy(w->ime.pend_preedit, text, len);
    w->ime.pend_preedit[len] = 0u;
    w->ime.pend_preedit_len = (uint32_t)len;
    w->ime.pend_cb = cb < 0 ? 0 : cb;
    w->ime.pend_ce = ce < 0 ? w->ime.pend_cb : ce;
    w->ime.has_pend_preedit = true;
}

static void cap_ime_set_pending_commit_locked(CapHostWindow *w, const uint8_t *text, size_t len, bool composed) {
    if (!text || len == 0u) {
        w->ime.pend_commit_len = 0u;
        w->ime.has_pend_commit = false;
        w->ime.pend_composed = false;
        return;
    }
    if (len >= CAP_IME_BUF_CAP) len = CAP_IME_BUF_CAP - 1u;
    memcpy(w->ime.pend_commit, text, len);
    w->ime.pend_commit[len] = 0u;
    w->ime.pend_commit_len = (uint32_t)len;
    w->ime.has_pend_commit = true;
    w->ime.pend_composed = composed;
}

static void cap_ime_apply_done_locked(CapHostWindow *w) {
    uint64_t ts = cap_mono_ns();
    if (w->ime.has_pend_commit && w->ime.pend_commit_len > 0u) {
        bool was_composed = w->ime.pend_composed || (w->ime.preedit_len > 0u);
        memcpy(w->ime.commit, w->ime.pend_commit, w->ime.pend_commit_len + 1u);
        w->ime.commit_len = w->ime.pend_commit_len;
        CapHostEvent cev = {
            .kind = UI_EV_COMMIT,
            .mods = was_composed ? UI_COMMIT_COMPOSED : 0u,
            .a = (int32_t)w->ime.commit_len,
            .b = 0,
            .t_ns = ts,
        };
        cap_inbox_push_locked(w, cev);
        if (!w->ime.has_pend_preedit && w->ime.preedit_len > 0u) {
            w->ime.preedit_len = 0u;
            w->ime.preedit[0] = 0u;
            CapHostEvent pev = { .kind = UI_EV_PREEDIT, .mods = 0u, .a = 0, .b = 0, .t_ns = ts };
            cap_inbox_push_locked(w, pev);
        }
    }
    if (w->ime.has_pend_preedit) {
        memcpy(w->ime.preedit, w->ime.pend_preedit, w->ime.pend_preedit_len + 1u);
        w->ime.preedit_len = w->ime.pend_preedit_len;
        size_t cb = cap_utf8_clamp(w->ime.preedit, w->ime.preedit_len, (size_t)(w->ime.pend_cb > 0 ? w->ime.pend_cb : 0));
        size_t ce = cap_utf8_clamp(w->ime.preedit, w->ime.preedit_len, (size_t)(w->ime.pend_ce > 0 ? w->ime.pend_ce : 0));
        if (cb > ce) { size_t t = cb; cb = ce; ce = t; }
        CapHostEvent pev = {
            .kind = UI_EV_PREEDIT,
            .mods = w->ime.preedit_len,
            .a = (int32_t)cb,
            .b = (int32_t)ce,
            .t_ns = ts,
        };
        cap_inbox_push_locked(w, pev);
    }
    w->ime.has_pend_preedit = false;
    w->ime.has_pend_commit = false;
    w->ime.pend_preedit_len = 0u;
    w->ime.pend_commit_len = 0u;
}

// ============================================================================
// Live Wayland listeners (Horizontal+Vertical Scroll + zwp_text_input_v3 IME)
// ============================================================================

static void wl_ptr_enter(void *data, struct wl_pointer *p, uint32_t serial, struct wl_surface *surf, wl_fixed_t sx, wl_fixed_t sy) {
    (void)p; (void)serial; (void)surf;
    CapHostWindow *w = (CapHostWindow *)data;
    pthread_mutex_lock(&w->mu);
    w->ptr_x = wl_fixed_to_double(sx);
    w->ptr_y = wl_fixed_to_double(sy);
    cap_inbox_push_locked(w, (CapHostEvent){
        .kind = UI_EV_MOVE, .mods = 0u,
        .a = cap_clamp_fp16(w->ptr_x), .b = cap_clamp_fp16(w->ptr_y), .t_ns = cap_mono_ns(),
    });
    pthread_mutex_unlock(&w->mu);
}

static void wl_ptr_leave(void *data, struct wl_pointer *p, uint32_t serial, struct wl_surface *surf) {
    (void)data; (void)p; (void)serial; (void)surf;
}

static void wl_ptr_motion(void *data, struct wl_pointer *p, uint32_t time_ms, wl_fixed_t sx, wl_fixed_t sy) {
    (void)p; (void)time_ms;
    CapHostWindow *w = (CapHostWindow *)data;
    pthread_mutex_lock(&w->mu);
    w->ptr_x = wl_fixed_to_double(sx);
    w->ptr_y = wl_fixed_to_double(sy);
    cap_inbox_push_locked(w, (CapHostEvent){
        .kind = UI_EV_MOVE, .mods = 0u,
        .a = cap_clamp_fp16(w->ptr_x), .b = cap_clamp_fp16(w->ptr_y), .t_ns = cap_mono_ns(),
    });
    pthread_mutex_unlock(&w->mu);
}

static void wl_ptr_button(void *data, struct wl_pointer *p, uint32_t serial, uint32_t time_ms, uint32_t button, uint32_t state) {
    (void)p; (void)serial; (void)time_ms;
    CapHostWindow *w = (CapHostWindow *)data;
    uint32_t btn = UI_BUTTON_LEFT;
    if (button == 0x111u) btn = UI_BUTTON_RIGHT;
    else if (button == 0x112u) btn = UI_BUTTON_MIDDLE;
    pthread_mutex_lock(&w->mu);
    cap_inbox_push_locked(w, (CapHostEvent){
        .kind = (state == WL_POINTER_BUTTON_STATE_PRESSED) ? UI_EV_DOWN : UI_EV_UP,
        .mods = btn << UI_BUTTON_SHIFT,
        .a = cap_clamp_fp16(w->ptr_x),
        .b = cap_clamp_fp16(w->ptr_y),
        .t_ns = cap_mono_ns(),
    });
    pthread_mutex_unlock(&w->mu);
}

// FIX for Blood Linux gap #2: handles BOTH vertical AND horizontal Wayland scroll axes!
static void wl_ptr_axis(void *data, struct wl_pointer *p, uint32_t time_ms, uint32_t axis, wl_fixed_t value) {
    (void)p; (void)time_ms;
    CapHostWindow *w = (CapHostWindow *)data;
    double scale = w->wl_axis_fine ? 1.0 : 2.4;
    double delta = -wl_fixed_to_double(value) * scale;
    uint32_t mods = w->wl_axis_fine ? UI_WHEEL_PRECISE : 0u;
    int32_t a = 0;
    int32_t b = 0;
    if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL) {
        a = cap_clamp_fp16(delta);
    } else if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL) {
        b = cap_clamp_fp16(delta);
    } else {
        return;
    }
    pthread_mutex_lock(&w->mu);
    cap_inbox_push_locked(w, (CapHostEvent){
        .kind = UI_EV_SCROLL,
        .mods = mods,
        .a = a,
        .b = b,
        .t_ns = cap_mono_ns(),
    });
    pthread_mutex_unlock(&w->mu);
}

static void wl_ptr_frame(void *data, struct wl_pointer *p) { (void)data; (void)p; }
static void wl_ptr_axis_source(void *data, struct wl_pointer *p, uint32_t source) {
    (void)p;
    CapHostWindow *w = (CapHostWindow *)data;
    w->wl_axis_fine = (source == WL_POINTER_AXIS_SOURCE_FINGER || source == WL_POINTER_AXIS_SOURCE_CONTINUOUS);
}
static void wl_ptr_axis_stop(void *data, struct wl_pointer *p, uint32_t t, uint32_t axis) { (void)data; (void)p; (void)t; (void)axis; }
static void wl_ptr_axis_discrete(void *data, struct wl_pointer *p, uint32_t axis, int32_t v) { (void)data; (void)p; (void)axis; (void)v; }

static const struct wl_pointer_listener g_wl_ptr_listener = {
    .enter = wl_ptr_enter,
    .leave = wl_ptr_leave,
    .motion = wl_ptr_motion,
    .button = wl_ptr_button,
    .axis = wl_ptr_axis,
    .frame = wl_ptr_frame,
    .axis_source = wl_ptr_axis_source,
    .axis_stop = wl_ptr_axis_stop,
    .axis_discrete = wl_ptr_axis_discrete,
};

// FIX for Blood Linux gap #1: live Wayland zwp_text_input_v3 CJK IME listener!
static void wl_ti_enter(void *data, struct zwp_text_input_v3 *ti, struct wl_surface *surf) {
    (void)surf;
    CapHostWindow *w = (CapHostWindow *)data;
    pthread_mutex_lock(&w->mu);
    if (w->ime.cursor.active) {
        cap_ti_v3_enable(ti);
        cap_ti_v3_set_cursor_rectangle(
            ti,
            (int32_t)lroundf(w->ime.cursor.x),
            (int32_t)lroundf(w->ime.cursor.y),
            (int32_t)lroundf(w->ime.cursor.w > 1.0f ? w->ime.cursor.w : 1.0f),
            (int32_t)lroundf(w->ime.cursor.h > 1.0f ? w->ime.cursor.h : 16.0f)
        );
        cap_ti_v3_commit(ti);
    }
    pthread_mutex_unlock(&w->mu);
}

static void wl_ti_leave(void *data, struct zwp_text_input_v3 *ti, struct wl_surface *surf) {
    (void)ti; (void)surf;
    CapHostWindow *w = (CapHostWindow *)data;
    pthread_mutex_lock(&w->mu);
    if (w->ime.preedit_len > 0u) {
        w->ime.preedit_len = 0u;
        w->ime.preedit[0] = 0u;
        cap_inbox_push_locked(w, (CapHostEvent){ .kind = UI_EV_PREEDIT, .mods = 0u, .a = 0, .b = 0, .t_ns = cap_mono_ns() });
    }
    w->ime.has_pend_preedit = false;
    w->ime.has_pend_commit = false;
    pthread_mutex_unlock(&w->mu);
}

static void wl_ti_preedit(void *data, struct zwp_text_input_v3 *ti, const char *text, int32_t cb, int32_t ce) {
    (void)ti;
    CapHostWindow *w = (CapHostWindow *)data;
    pthread_mutex_lock(&w->mu);
    cap_ime_set_pending_preedit_locked(w, (const uint8_t *)text, text ? strlen(text) : 0u, cb, ce);
    pthread_mutex_unlock(&w->mu);
}

static void wl_ti_commit(void *data, struct zwp_text_input_v3 *ti, const char *text) {
    (void)ti;
    CapHostWindow *w = (CapHostWindow *)data;
    pthread_mutex_lock(&w->mu);
    cap_ime_set_pending_commit_locked(w, (const uint8_t *)text, text ? strlen(text) : 0u, true);
    pthread_mutex_unlock(&w->mu);
}

static void wl_ti_delete_surrounding(void *data, struct zwp_text_input_v3 *ti, uint32_t before, uint32_t after) {
    (void)data; (void)ti; (void)before; (void)after;
}

static void wl_ti_done(void *data, struct zwp_text_input_v3 *ti, uint32_t serial) {
    (void)ti; (void)serial;
    CapHostWindow *w = (CapHostWindow *)data;
    pthread_mutex_lock(&w->mu);
    cap_ime_apply_done_locked(w);
    pthread_mutex_unlock(&w->mu);
}

static const struct cap_zwp_text_input_v3_listener g_wl_ti_listener = {
    .enter = wl_ti_enter,
    .leave = wl_ti_leave,
    .preedit_string = wl_ti_preedit,
    .commit_string = wl_ti_commit,
    .delete_surrounding_text = wl_ti_delete_surrounding,
    .done = wl_ti_done,
};

static void wl_seat_caps(void *data, struct wl_seat *seat, uint32_t caps) {
    CapHostWindow *w = (CapHostWindow *)data;
    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !w->wl_ptr) {
        w->wl_ptr = wl_seat_get_pointer(seat);
        if (w->wl_ptr) wl_pointer_add_listener(w->wl_ptr, &g_wl_ptr_listener, w);
    }
    if (w->wl_ti_mgr && !w->wl_ti) {
        w->wl_ti = cap_ti_mgr_get(w->wl_ti_mgr, seat);
        if (w->wl_ti) {
            wl_proxy_add_listener((struct wl_proxy *)w->wl_ti, (void (**)(void))&g_wl_ti_listener, w);
        }
    }
}
static void wl_seat_name(void *data, struct wl_seat *seat, const char *name) { (void)data; (void)seat; (void)name; }
static const struct wl_seat_listener g_wl_seat_listener = {
    .capabilities = wl_seat_caps,
    .name = wl_seat_name,
};

static void wl_reg_global(void *data, struct wl_registry *reg, uint32_t name, const char *iface, uint32_t ver) {
    CapHostWindow *w = (CapHostWindow *)data;
    if (strcmp(iface, wl_compositor_interface.name) == 0 && !w->wl_comp) {
        uint32_t v = ver < 4u ? ver : 4u;
        w->wl_comp = (struct wl_compositor *)wl_registry_bind(reg, name, &wl_compositor_interface, v);
    } else if (strcmp(iface, wl_seat_interface.name) == 0 && !w->wl_seat) {
        uint32_t v = ver < 5u ? ver : 5u;
        w->wl_seat = (struct wl_seat *)wl_registry_bind(reg, name, &wl_seat_interface, v);
        if (w->wl_seat) wl_seat_add_listener(w->wl_seat, &g_wl_seat_listener, w);
    } else if (strcmp(iface, "zwp_text_input_manager_v3") == 0 && !w->wl_ti_mgr) {
        w->wl_ti_mgr = (struct zwp_text_input_manager_v3 *)wl_registry_bind(
            reg, name, &cap_zwp_text_input_manager_v3_interface, 1u
        );
    }
}
static void wl_reg_remove(void *data, struct wl_registry *reg, uint32_t name) { (void)data; (void)reg; (void)name; }
static const struct wl_registry_listener g_wl_reg_listener = {
    .global = wl_reg_global,
    .global_remove = wl_reg_remove,
};

// ============================================================================
// FreeType2 + HarfBuzz + Fontconfig Real Text Subsystem
// ============================================================================

static int cap_fc_weight_from_ui(uint64_t weight) {
    if (weight == 0u) return FC_WEIGHT_REGULAR;
    if (weight == 1u) return FC_WEIGHT_MEDIUM;
    if (weight == 2u) return FC_WEIGHT_SEMIBOLD;
    return FC_WEIGHT_BOLD;
}

static bool cap_fc_find_font(const char *family, int weight, char *path_out, size_t path_cap, int *idx_out) {
    const char *fam = (family && family[0]) ? family : "sans-serif";
    FcPattern *pat = FcPatternBuild(
        NULL,
        FC_FAMILY, FcTypeString, (const FcChar8 *)fam,
        FC_WEIGHT, FcTypeInteger, weight,
        (char *)NULL
    );
    if (!pat) return false;
    FcConfigSubstitute(NULL, pat, FcMatchPattern);
    FcDefaultSubstitute(pat);
    FcResult res = FcResultNoMatch;
    FcPattern *m = FcFontMatch(NULL, pat, &res);
    bool ok = false;
    if (res == FcResultMatch && m) {
        FcChar8 *file = NULL;
        int face_ix = 0;
        if (FcPatternGetString(m, FC_FILE, 0, &file) == FcResultMatch && file) {
            if (FcPatternGetInteger(m, FC_INDEX, 0, &face_ix) != FcResultMatch) face_ix = 0;
            if (face_ix >= 0) {
                int n = snprintf(path_out, path_cap, "%s", (const char *)file);
                if (n > 0 && (size_t)n < path_cap) {
                    if (idx_out) *idx_out = face_ix;
                    ok = true;
                }
            }
        }
    }
    if (m) FcPatternDestroy(m);
    FcPatternDestroy(pat);
    return ok;
}

static CapFaceSlot *cap_ensure_face_locked(CapHostWindow *w, uint32_t face_slot, float size_pt) {
    if (face_slot >= CAP_FACE_SLOTS) face_slot = 0u;
    if (size_pt < 4.0f) size_pt = 14.0f;
    if (size_pt > 256.0f) size_pt = 256.0f;
    CapFaceSlot *slot = &w->faces[face_slot];
    if (!w->ft_lib) return NULL;
    if (!slot->resolved) {
        const char *fam = (face_slot == 4u || face_slot == 6u) ? "monospace" : "sans-serif";
        int weight = FC_WEIGHT_REGULAR;
        if (face_slot == 1u) weight = FC_WEIGHT_MEDIUM;
        else if (face_slot == 2u) weight = FC_WEIGHT_SEMIBOLD;
        else if (face_slot == 3u) weight = FC_WEIGHT_BOLD;
        else if (face_slot == 5u) weight = FC_WEIGHT_LIGHT;
        if (!cap_fc_find_font(fam, weight, slot->path, sizeof(slot->path), &slot->index)) {
            cap_fc_find_font("DejaVu Sans", weight, slot->path, sizeof(slot->path), &slot->index);
        }
        slot->resolved = slot->path[0] != '\0';
    }
    if (!slot->resolved) return NULL;
    if (!slot->ft_face) {
        if (FT_New_Face(w->ft_lib, slot->path, slot->index, &slot->ft_face) != 0) {
            slot->ft_face = NULL;
            return NULL;
        }
        slot->hb_font = hb_ft_font_create_referenced(slot->ft_face);
        slot->loaded_px = 0.0f;
    }
    float px = size_pt * (w->scale > 0.0f ? w->scale : 1.0f);
    if (fabsf(slot->loaded_px - px) > 0.05f) {
        FT_F26Dot6 sz = (FT_F26Dot6)lroundf(px * 64.0f);
        if (sz < 64) sz = 64;
        FT_Set_Char_Size(slot->ft_face, 0, sz, 72, 72);
        if (slot->hb_font) hb_ft_font_changed(slot->hb_font);
        slot->loaded_px = px;
    }
    return slot;
}

// ============================================================================
// 2-Layer (Base + Overlay) 6-Band Software GPU Frame Compositor
// ============================================================================

static bool cap_ensure_fb_locked(CapHostWindow *w) {
    uint32_t fw = (uint32_t)lroundf((float)w->w_pt * w->scale);
    uint32_t fh = (uint32_t)lroundf((float)w->h_pt * w->scale);
    if (fw < 1u) fw = 1u;
    if (fh < 1u) fh = 1u;
    if (fw > CAP_MAX_DIM) fw = CAP_MAX_DIM;
    if (fh > CAP_MAX_DIM) fh = CAP_MAX_DIM;
    size_t need = (size_t)fw * (size_t)fh * 4u;
    if (need > w->fb_cap || !w->fb_rgba) {
        uint8_t *buf = (uint8_t *)realloc(w->fb_rgba, need);
        if (!buf) return false;
        w->fb_rgba = buf;
        w->fb_cap = need;
    }
    w->fb_w = fw;
    w->fb_h = fh;
    return true;
}

// Signed distance to a rounded box (or squircle when squircle=true) centered at origin
static inline float cap_rbox_sdf(float px, float py, float bx, float by, float r, bool squircle) {
    if (r < 0.0f) r = 0.0f;
    float max_r = bx < by ? bx : by;
    if (r > max_r) r = max_r;
    float qx = fabsf(px) - (bx - r);
    float qy = fabsf(py) - (by - r);
    float mx = qx > 0.0f ? qx : 0.0f;
    float my = qy > 0.0f ? qy : 0.0f;
    float out_d;
    if (squircle && r > 0.5f && mx > 0.0f && my > 0.0f) {
        // Smooth L4 superellipse approximation for Apple-style squircle corners
        float nx = mx / r;
        float ny = my / r;
        float n4 = powf(nx * nx * nx * nx + ny * ny * ny * ny, 0.25f);
        out_d = n4 * r;
    } else {
        out_d = sqrtf(mx * mx + my * my);
    }
    float in_d = qx > qy ? qx : qy;
    if (in_d > 0.0f) in_d = 0.0f;
    return out_d + in_d - r;
}

static inline float cap_clip_coverage(float x, float y, const CapClipRect *clip) {
    if (!clip) return 1.0f;
    float cx = clip->rect[0];
    float cy = clip->rect[1];
    float cw = clip->rect[2];
    float ch = clip->rect[3];
    // All-zero rect means no clip
    if (cx == 0.0f && cy == 0.0f && cw == 0.0f && ch == 0.0f) return 1.0f;
    if (cw <= 0.0f || ch <= 0.0f) return 0.0f;
    if (x < cx || x >= cx + cw || y < cy || y >= cy + ch) return 0.0f;
    float max_r = clip->radii[0];
    for (int i = 1; i < 4; i++) if (clip->radii[i] > max_r) max_r = clip->radii[i];
    if (max_r <= 0.01f) return 1.0f;
    float hx = cw * 0.5f;
    float hy = ch * 0.5f;
    float lx = x - (cx + hx);
    float ly = y - (cy + hy);
    float r = (lx < 0.0f) ? (ly < 0.0f ? clip->radii[0] : clip->radii[3])
                          : (ly < 0.0f ? clip->radii[1] : clip->radii[2]);
    float d = cap_rbox_sdf(lx, ly, hx, hy, r, false);
    return cap_clampf(0.5f - d, 0.0f, 1.0f);
}

static inline void cap_resolve_clip(
    const float inline_clip[4],
    bool use_index,
    uint32_t clip_ix,
    const CapClipRect *clips,
    uint64_t clip_count,
    CapClipRect *out
) {
    if (use_index && clip_ix < clip_count && clips) {
        *out = clips[clip_ix];
    } else {
        memcpy(out->rect, inline_clip, sizeof(float) * 4u);
        out->radii[0] = out->radii[1] = out->radii[2] = out->radii[3] = 0.0f;
    }
}

static void cap_draw_quad_locked(CapHostWindow *w, const CapQuadInst *q, const CapClipRect *clips, uint64_t clip_count) {
    float rx = q->rect[0] * w->scale;
    float ry = q->rect[1] * w->scale;
    float rw = q->rect[2] * w->scale;
    float rh = q->rect[3] * w->scale;
    if (!(rw > 0.0f && rh > 0.0f)) return;

    int x0 = (int)floorf(rx);
    int y0 = (int)floorf(ry);
    int x1 = (int)ceilf(rx + rw);
    int y1 = (int)ceilf(ry + rh);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > (int)w->fb_w) x1 = (int)w->fb_w;
    if (y1 > (int)w->fb_h) y1 = (int)w->fb_h;
    if (x0 >= x1 || y0 >= y1) return;

    CapClipRect clip;
    bool use_ix = (q->flags & UI_QUAD_CLIP_INDEX) != 0u;
    uint32_t cix = q->flags >> 16;
    cap_resolve_clip(q->clip, use_ix, cix, clips, clip_count, &clip);
    for (int i = 0; i < 4; i++) {
        clip.rect[i] *= w->scale;
        clip.radii[i] *= w->scale;
    }

    float rad[4] = {
        cap_f16_to_f32(q->radii[0]) * w->scale,
        cap_f16_to_f32(q->radii[1]) * w->scale,
        cap_f16_to_f32(q->radii[2]) * w->scale,
        cap_f16_to_f32(q->radii[3]) * w->scale,
    };
    float border_w = cap_f16_to_f32(q->border[0]) * w->scale;
    float fill[4] = {
        cap_f16_to_f32(q->fill[0]), cap_f16_to_f32(q->fill[1]),
        cap_f16_to_f32(q->fill[2]), cap_f16_to_f32(q->fill[3]),
    };
    float ink2[4] = {
        cap_f16_to_f32(q->second_ink[0]), cap_f16_to_f32(q->second_ink[1]),
        cap_f16_to_f32(q->second_ink[2]), cap_f16_to_f32(q->second_ink[3]),
    };
    float shad0 = cap_f16_to_f32(q->shadow[0]);
    bool squircle = (q->flags & UI_QUAD_SQUIRCLE) != 0u;
    bool is_glass = (q->kind == UI_QUAD_GLASS || q->kind == UI_QUAD_GLASS_PILL ||
                     q->kind == UI_QUAD_VIBRANCY || (q->flags & UI_QUAD_FROST) != 0u);

    // For glass/frost quads, snapshot the backdrop region before blurring so samples don't bleed
    uint8_t *backdrop = NULL;
    int bw = x1 - x0;
    int bh = y1 - y0;
    if (is_glass) {
        backdrop = (uint8_t *)malloc((size_t)bw * (size_t)bh * 4u);
        if (backdrop) {
            for (int y = y0; y < y1; y++) {
                memcpy(backdrop + ((size_t)(y - y0) * (size_t)bw) * 4u,
                       w->fb_rgba + ((size_t)y * (size_t)w->fb_w + (size_t)x0) * 4u,
                       (size_t)bw * 4u);
            }
        }
    }

    float hx = rw * 0.5f;
    float hy = rh * 0.5f;
    float cx = rx + hx;
    float cy = ry + hy;

    for (int y = y0; y < y1; y++) {
        float py = (float)y + 0.5f;
        float ly = py - cy;
        for (int x = x0; x < x1; x++) {
            float px = (float)x + 0.5f;
            float clip_cov = cap_clip_coverage(px, py, &clip);
            if (!(clip_cov > 0.0f)) continue;

            float lx = px - cx;
            float r = (lx < 0.0f) ? (ly < 0.0f ? rad[0] : rad[3])
                                  : (ly < 0.0f ? rad[1] : rad[2]);
            float dist = cap_rbox_sdf(lx, ly, hx, hy, r, squircle);
            float cov = cap_clampf(0.5f - dist, 0.0f, 1.0f) * clip_cov;
            if (!(cov > 0.0f)) continue;

            uint8_t *dst = w->fb_rgba + ((size_t)y * (size_t)w->fb_w + (size_t)x) * 4u;

            if (q->kind == UI_QUAD_GRADIENT) {
                float t = (shad0 >= 0.5f) ? ((py - ry) / rh) : ((px - rx) / rw);
                t = cap_clampf(t, 0.0f, 1.0f);
                float sr = (fill[0] * (1.0f - t) + ink2[0] * t) * cov;
                float sg = (fill[1] * (1.0f - t) + ink2[1] * t) * cov;
                float sb = (fill[2] * (1.0f - t) + ink2[2] * t) * cov;
                float sa = (fill[3] * (1.0f - t) + ink2[3] * t) * cov;
                cap_blend_premul_lin(dst, sr, sg, sb, sa);
            } else if (q->kind == UI_QUAD_GLOW) {
                float nx = lx / (hx > 1e-4f ? hx : 1.0f);
                float ny = ly / (hy > 1e-4f ? hy : 1.0f);
                float g = expf(-2.5f * (nx * nx + ny * ny)) * cov;
                cap_blend_premul_lin(dst, fill[0] * g, fill[1] * g, fill[2] * g, fill[3] * g);
            } else if (is_glass && backdrop) {
                // 5x5 backdrop blur + glass tint + rim highlight
                float acc_r = 0.0f, acc_g = 0.0f, acc_b = 0.0f;
                int count = 0;
                for (int ky = -2; ky <= 2; ky++) {
                    int sy = (y - y0) + ky;
                    if (sy < 0) sy = 0;
                    if (sy >= bh) sy = bh - 1;
                    for (int kx = -2; kx <= 2; kx++) {
                        int sx = (x - x0) + kx;
                        if (sx < 0) sx = 0;
                        if (sx >= bw) sx = bw - 1;
                        const uint8_t *bp = backdrop + ((size_t)sy * (size_t)bw + (size_t)sx) * 4u;
                        acc_r += cap_srgb_u8_to_lin(bp[0]);
                        acc_g += cap_srgb_u8_to_lin(bp[1]);
                        acc_b += cap_srgb_u8_to_lin(bp[2]);
                        count++;
                    }
                }
                float inv_c = 1.0f / (float)count;
                float br = acc_r * inv_c;
                float bg = acc_g * inv_c;
                float bb = acc_b * inv_c;
                float fa = cap_clampf(fill[3], 0.0f, 1.0f);
                float out_r = br * (1.0f - fa) + fill[0];
                float out_g = bg * (1.0f - fa) + fill[1];
                float out_b = bb * (1.0f - fa) + fill[2];
                // Subtle specular rim near border
                if (border_w > 0.0f && dist > -border_w && ink2[3] > 0.0f) {
                    float rim_a = cap_clampf(ink2[3], 0.0f, 1.0f);
                    out_r = out_r * (1.0f - rim_a) + ink2[0];
                    out_g = out_g * (1.0f - rim_a) + ink2[1];
                    out_b = out_b * (1.0f - rim_a) + ink2[2];
                }
                cap_blend_premul_lin(dst, out_r * cov, out_g * cov, out_b * cov, cov);
            } else {
                // Standard solid rounded/squircle quad + optional border ring
                if (border_w > 0.0f && dist > -border_w && ink2[3] > 0.0f) {
                    float inner_cov = cap_clampf(-dist - border_w + 0.5f, 0.0f, 1.0f);
                    if (inner_cov > 0.0f) {
                        cap_blend_premul_lin(dst, fill[0] * cov * inner_cov, fill[1] * cov * inner_cov,
                                             fill[2] * cov * inner_cov, fill[3] * cov * inner_cov);
                    }
                    float ring_cov = cov * (1.0f - inner_cov);
                    if (ring_cov > 0.0f) {
                        cap_blend_premul_lin(dst, ink2[0] * ring_cov, ink2[1] * ring_cov,
                                             ink2[2] * ring_cov, ink2[3] * ring_cov);
                    }
                } else {
                    cap_blend_premul_lin(dst, fill[0] * cov, fill[1] * cov, fill[2] * cov, fill[3] * cov);
                }
            }
        }
    }
    free(backdrop);
}

static inline float cap_edge_fn(float ax, float ay, float bx, float by, float px, float py) {
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

static void cap_draw_tri_locked(CapHostWindow *w, const CapTriInst *t, const CapClipRect *clips, uint64_t clip_count) {
    float ax = t->a[0] * w->scale, ay = t->a[1] * w->scale;
    float bx = t->b[0] * w->scale, by = t->b[1] * w->scale;
    float cx = t->c[0] * w->scale, cy = t->c[1] * w->scale;
    float area = cap_edge_fn(ax, ay, bx, by, cx, cy);
    if (fabsf(area) < 1e-4f) return;

    float min_x = ax < bx ? (ax < cx ? ax : cx) : (bx < cx ? bx : cx);
    float max_x = ax > bx ? (ax > cx ? ax : cx) : (bx > cx ? bx : cx);
    float min_y = ay < by ? (ay < cy ? ay : cy) : (by < cy ? by : cy);
    float max_y = ay > by ? (ay > cy ? ay : cy) : (by > cy ? by : cy);
    int x0 = (int)floorf(min_x);
    int y0 = (int)floorf(min_y);
    int x1 = (int)ceilf(max_x);
    int y1 = (int)ceilf(max_y);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > (int)w->fb_w) x1 = (int)w->fb_w;
    if (y1 > (int)w->fb_h) y1 = (int)w->fb_h;

    CapClipRect clip = {{0,0,0,0}, {0,0,0,0}};
    bool has_clip = (t->meta[0] != UI_NO_CLIP && t->meta[0] < clip_count && clips);
    if (has_clip) {
        clip = clips[t->meta[0]];
        for (int i = 0; i < 4; i++) { clip.rect[i] *= w->scale; clip.radii[i] *= w->scale; }
    }

    float ia[4], ib[4], ic[4];
    for (int i = 0; i < 4; i++) {
        ia[i] = cap_f16_to_f32(t->ink_a[i]);
        ib[i] = cap_f16_to_f32(t->ink_b[i]);
        ic[i] = cap_f16_to_f32(t->ink_c[i]);
    }
    float inv_area = 1.0f / area;

    for (int y = y0; y < y1; y++) {
        float py = (float)y + 0.5f;
        for (int x = x0; x < x1; x++) {
            float px = (float)x + 0.5f;
            float w0 = cap_edge_fn(bx, by, cx, cy, px, py) * inv_area;
            float w1 = cap_edge_fn(cx, cy, ax, ay, px, py) * inv_area;
            float w2 = 1.0f - w0 - w1;
            if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;
            float cov = has_clip ? cap_clip_coverage(px, py, &clip) : 1.0f;
            if (!(cov > 0.0f)) continue;
            float sr = (ia[0] * w0 + ib[0] * w1 + ic[0] * w2) * cov;
            float sg = (ia[1] * w0 + ib[1] * w1 + ic[1] * w2) * cov;
            float sb = (ia[2] * w0 + ib[2] * w1 + ic[2] * w2) * cov;
            float sa = (ia[3] * w0 + ib[3] * w1 + ic[3] * w2) * cov;
            uint8_t *dst = w->fb_rgba + ((size_t)y * (size_t)w->fb_w + (size_t)x) * 4u;
            cap_blend_premul_lin(dst, sr, sg, sb, sa);
        }
    }
}

static void cap_draw_image_locked(CapHostWindow *w, const CapImageInst *im, const CapClipRect *clips, uint64_t clip_count) {
    const CapTextureSlot *tex = NULL;
    if ((im->image & UI_IMAGE_EXTERNAL) != 0u) {
        uint32_t slot = im->image & ~UI_IMAGE_EXTERNAL;
        if (slot >= 1u && slot <= UI_MAX_EXTERNAL && w->ext_slots[slot - 1u].used) {
            tex = &w->ext_slots[slot - 1u];
        }
    } else if (im->image >= 1u && im->image <= UI_MAX_IMAGES && w->images[im->image - 1u].used) {
        tex = &w->images[im->image - 1u];
    }
    if (!tex || !tex->pixels || tex->w == 0u || tex->h == 0u) return;

    float rx = im->rect[0] * w->scale;
    float ry = im->rect[1] * w->scale;
    float rw = im->rect[2] * w->scale;
    float rh = im->rect[3] * w->scale;
    if (!(rw > 0.0f && rh > 0.0f)) return;

    int x0 = (int)floorf(rx);
    int y0 = (int)floorf(ry);
    int x1 = (int)ceilf(rx + rw);
    int y1 = (int)ceilf(ry + rh);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > (int)w->fb_w) x1 = (int)w->fb_w;
    if (y1 > (int)w->fb_h) y1 = (int)w->fb_h;

    CapClipRect clip;
    bool use_ix = (im->flags & UI_IMAGE_CLIP_INDEX) != 0u;
    uint32_t cix = im->flags >> 16;
    cap_resolve_clip(im->clip, use_ix, cix, clips, clip_count, &clip);
    for (int i = 0; i < 4; i++) { clip.rect[i] *= w->scale; clip.radii[i] *= w->scale; }

    float tint[4] = {
        cap_f16_to_f32(im->tint[0]), cap_f16_to_f32(im->tint[1]),
        cap_f16_to_f32(im->tint[2]), cap_f16_to_f32(im->tint[3]),
    };
    bool unity_tint = (fabsf(tint[0] - 1.0f) < 1e-3f && fabsf(tint[1] - 1.0f) < 1e-3f &&
                       fabsf(tint[2] - 1.0f) < 1e-3f && fabsf(tint[3] - 1.0f) < 1e-3f);

    float u0 = im->uv[0], v0 = im->uv[1], u1 = im->uv[2], v1 = im->uv[3];
    for (int y = y0; y < y1; y++) {
        float py = (float)y + 0.5f;
        float ty = cap_clampf((py - ry) / rh, 0.0f, 0.999999f);
        float v = cap_clampf(v0 + (v1 - v0) * ty, 0.0f, 0.999999f);
        uint32_t sy = (uint32_t)(v * (float)tex->h);
        if (sy >= tex->h) sy = tex->h - 1u;
        const uint8_t *row = tex->pixels + (size_t)sy * (size_t)tex->stride;
        for (int x = x0; x < x1; x++) {
            float px = (float)x + 0.5f;
            float cov = cap_clip_coverage(px, py, &clip);
            if (!(cov > 0.0f)) continue;
            float tx = cap_clampf((px - rx) / rw, 0.0f, 0.999999f);
            float u = cap_clampf(u0 + (u1 - u0) * tx, 0.0f, 0.999999f);
            uint32_t sx = (uint32_t)(u * (float)tex->w);
            if (sx >= tex->w) sx = tex->w - 1u;
            const uint8_t *sp = row + (size_t)sx * 4u;
            uint8_t r8 = (tex->order == UI_PIXEL_BGRA8) ? sp[2] : sp[0];
            uint8_t g8 = sp[1];
            uint8_t b8 = (tex->order == UI_PIXEL_BGRA8) ? sp[0] : sp[2];
            uint8_t a8 = sp[3];
            uint8_t *dst = w->fb_rgba + ((size_t)y * (size_t)w->fb_w + (size_t)x) * 4u;
            if (unity_tint && a8 == 255u && cov >= 0.999f) {
                dst[0] = r8; dst[1] = g8; dst[2] = b8; dst[3] = 255u;
            } else {
                float sa = ((float)a8 / 255.0f) * tint[3] * cov;
                float sr = cap_srgb_u8_to_lin(r8) * tint[0] * sa;
                float sg = cap_srgb_u8_to_lin(g8) * tint[1] * sa;
                float sb = cap_srgb_u8_to_lin(b8) * tint[2] * sa;
                cap_blend_premul_lin(dst, sr, sg, sb, sa);
            }
        }
    }
}

static float cap_dist_seg(float px, float py, float ax, float ay, float bx, float by) {
    float vx = bx - ax, vy = by - ay;
    float wx = px - ax, wy = py - ay;
    float denom = vx * vx + vy * vy;
    float t = denom > 1e-6f ? cap_clampf((wx * vx + wy * vy) / denom, 0.0f, 1.0f) : 0.0f;
    float dx = px - (ax + t * vx);
    float dy = py - (ay + t * vy);
    return sqrtf(dx * dx + dy * dy);
}

static void cap_draw_stroke_locked(CapHostWindow *w, const CapStrokeInst *st, const CapClipRect *clips, uint64_t clip_count) {
    float x0 = st->ctrl[0] * w->scale, y0 = st->ctrl[1] * w->scale;
    float cx = st->ctrl[2] * w->scale, cy = st->ctrl[3] * w->scale;
    float x1 = st->end_w[0] * w->scale, y1 = st->end_w[1] * w->scale;
    float hw = st->end_w[2] * w->scale;
    if (!(hw > 0.0f)) return;

    float min_x = fminf(fminf(x0, x1), cx) - hw - 2.0f;
    float max_x = fmaxf(fmaxf(x0, x1), cx) + hw + 2.0f;
    float min_y = fminf(fminf(y0, y1), cy) - hw - 2.0f;
    float max_y = fmaxf(fmaxf(y0, y1), cy) + hw + 2.0f;
    int ix0 = (int)floorf(min_x);
    int iy0 = (int)floorf(min_y);
    int ix1 = (int)ceilf(max_x);
    int iy1 = (int)ceilf(max_y);
    if (ix0 < 0) ix0 = 0;
    if (iy0 < 0) iy0 = 0;
    if (ix1 > (int)w->fb_w) ix1 = (int)w->fb_w;
    if (iy1 > (int)w->fb_h) iy1 = (int)w->fb_h;

    CapClipRect clip = {{0,0,0,0}, {0,0,0,0}};
    bool has_clip = (st->meta[0] != UI_NO_CLIP && st->meta[0] < clip_count && clips);
    if (has_clip) {
        clip = clips[st->meta[0]];
        for (int i = 0; i < 4; i++) { clip.rect[i] *= w->scale; clip.radii[i] *= w->scale; }
    }

    float ink[4] = {
        cap_f16_to_f32(st->ink[0]), cap_f16_to_f32(st->ink[1]),
        cap_f16_to_f32(st->ink[2]), cap_f16_to_f32(st->ink[3]),
    };
    uint32_t kind = st->meta[3];

    for (int y = iy0; y < iy1; y++) {
        float py = (float)y + 0.5f;
        for (int x = ix0; x < ix1; x++) {
            float px = (float)x + 0.5f;
            float clip_cov = has_clip ? cap_clip_coverage(px, py, &clip) : 1.0f;
            if (!(clip_cov > 0.0f)) continue;
            float d = 1e9f;
            if (kind == UI_STROKE_BEZIER) {
                // 8-segment piecewise approximation for quadratic Bezier
                float px_prev = x0, py_prev = y0;
                for (int s = 1; s <= 8; s++) {
                    float t = (float)s / 8.0f;
                    float omt = 1.0f - t;
                    float qx = omt * omt * x0 + 2.0f * omt * t * cx + t * t * x1;
                    float qy = omt * omt * y0 + 2.0f * omt * t * cy + t * t * y1;
                    float sd = cap_dist_seg(px, py, px_prev, py_prev, qx, qy);
                    if (sd < d) d = sd;
                    px_prev = qx; py_prev = qy;
                }
            } else {
                d = cap_dist_seg(px, py, x0, y0, x1, y1);
            }
            float cov = cap_clampf(hw - d + 0.5f, 0.0f, 1.0f) * clip_cov;
            if (!(cov > 0.0f)) continue;
            uint8_t *dst = w->fb_rgba + ((size_t)y * (size_t)w->fb_w + (size_t)x) * 4u;
            cap_blend_premul_lin(dst, ink[0] * cov, ink[1] * cov, ink[2] * cov, ink[3] * cov);
        }
    }
}

static void cap_draw_text_run_locked(
    CapHostWindow *w,
    const CapTextRun *tr,
    const uint8_t *text_bytes,
    uint64_t text_len,
    const CapClipRect *clips,
    uint64_t clip_count
) {
    if (!text_bytes || tr->byte_len == 0u || (uint64_t)tr->byte_off + (uint64_t)tr->byte_len > text_len) return;
    float size_pt = (float)tr->size_milli / 64.0f;
    if (!(size_pt > 0.0f)) size_pt = 14.0f;
    CapFaceSlot *face = cap_ensure_face_locked(w, tr->face, size_pt);
    if (!face || !face->ft_face || !face->hb_font || !w->hb_buf) return;

    hb_buffer_clear_contents(w->hb_buf);
    hb_buffer_add_utf8(w->hb_buf, (const char *)(text_bytes + tr->byte_off), (int)tr->byte_len, 0, (int)tr->byte_len);
    hb_buffer_guess_segment_properties(w->hb_buf);
    hb_shape(face->hb_font, w->hb_buf, NULL, 0u);

    unsigned int gcount = 0u;
    hb_glyph_info_t *infos = hb_buffer_get_glyph_infos(w->hb_buf, &gcount);
    hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(w->hb_buf, &gcount);

    float pen_x = (tr->rect[0] + tr->shift[0]) * w->scale;
    float asc = (float)(face->ft_face->size->metrics.ascender) / 64.0f;
    float base_y = (tr->rect[1] + tr->shift[1]) * w->scale + asc;

    CapClipRect clip;
    bool use_ix = (tr->align & UI_RUN_CLIP_INDEX) != 0u;
    uint32_t cix = (uint32_t)tr->clip[0];
    cap_resolve_clip(tr->clip, use_ix, cix, clips, clip_count, &clip);
    for (int i = 0; i < 4; i++) { clip.rect[i] *= w->scale; clip.radii[i] *= w->scale; }

    float cr = cap_srgb_u8_to_lin(tr->rgba[0]);
    float cg = cap_srgb_u8_to_lin(tr->rgba[1]);
    float cb = cap_srgb_u8_to_lin(tr->rgba[2]);
    float ca = (float)tr->rgba[3] / 255.0f;

    for (unsigned int i = 0u; i < gcount; i++) {
        if (FT_Load_Glyph(face->ft_face, infos[i].codepoint, FT_LOAD_DEFAULT) == 0 &&
            FT_Render_Glyph(face->ft_face->glyph, FT_RENDER_MODE_NORMAL) == 0) {
            FT_GlyphSlot gs = face->ft_face->glyph;
            FT_Bitmap *bm = &gs->bitmap;
            int gx0 = (int)lroundf(pen_x + (float)pos[i].x_offset / 64.0f) + gs->bitmap_left;
            int gy0 = (int)lroundf(base_y - (float)pos[i].y_offset / 64.0f) - gs->bitmap_top;
            for (unsigned int row = 0u; row < bm->rows; row++) {
                int dy = gy0 + (int)row;
                if (dy < 0 || dy >= (int)w->fb_h) continue;
                for (unsigned int col = 0u; col < bm->width; col++) {
                    int dx = gx0 + (int)col;
                    if (dx < 0 || dx >= (int)w->fb_w) continue;
                    uint8_t cov8 = bm->buffer[row * (unsigned int)abs(bm->pitch) + col];
                    if (cov8 == 0u) continue;
                    float clip_cov = cap_clip_coverage((float)dx + 0.5f, (float)dy + 0.5f, &clip);
                    float a = ((float)cov8 / 255.0f) * ca * clip_cov;
                    if (!(a > 0.0f)) continue;
                    uint8_t *dst = w->fb_rgba + ((size_t)dy * (size_t)w->fb_w + (size_t)dx) * 4u;
                    cap_blend_premul_lin(dst, cr * a, cg * a, cb * a, a);
                }
            }
        }
        pen_x += (float)pos[i].x_advance / 64.0f;
    }
}

// ============================================================================
// Teardown & Lifecycle
// ============================================================================

static void cap_window_destroy_raw(void *ptr) {
    CapHostWindow *w = (CapHostWindow *)ptr;
    if (!w) return;
    for (uint32_t i = 0u; i < UI_MAX_EXTERNAL; i++) {
        free(w->ext_slots[i].pixels);
    }
    for (uint32_t i = 0u; i < UI_MAX_IMAGES; i++) {
        free(w->images[i].pixels);
    }
    for (uint32_t i = 0u; i < CAP_FACE_SLOTS; i++) {
        if (w->faces[i].hb_font) hb_font_destroy(w->faces[i].hb_font);
        if (w->faces[i].ft_face) FT_Done_Face(w->faces[i].ft_face);
    }
    if (w->hb_buf) hb_buffer_destroy(w->hb_buf);
    if (w->ft_lib) FT_Done_FreeType(w->ft_lib);

    if (w->wl_ti) cap_ti_v3_destroy(w->wl_ti);
    if (w->wl_ti_mgr) cap_ti_mgr_destroy(w->wl_ti_mgr);
    if (w->wl_ptr) wl_pointer_destroy(w->wl_ptr);
    if (w->wl_kbd) wl_keyboard_destroy(w->wl_kbd);
    if (w->wl_seat) wl_seat_destroy(w->wl_seat);
    if (w->wl_surf) wl_surface_destroy(w->wl_surf);
    if (w->wl_comp) wl_compositor_destroy(w->wl_comp);
    if (w->wl_reg) wl_registry_destroy(w->wl_reg);
    if (w->wl_dpy) wl_display_disconnect(w->wl_dpy);
    if (w->xkb_state) xkb_state_unref(w->xkb_state);
    if (w->xkb_keymap) xkb_keymap_unref(w->xkb_keymap);
    if (w->xkb_ctx) xkb_context_unref(w->xkb_ctx);
    if (w->xcb_conn) {
        if (w->xcb_win) xcb_destroy_window(w->xcb_conn, w->xcb_win);
        xcb_disconnect(w->xcb_conn);
    }

    if (w->vk) {
        cap_vk_destroy(w->vk);
        w->vk = NULL;
    }
    free(w->clipboard);
    free(w->fb_rgba);
    pthread_mutex_destroy(&w->mu);
    free(w);
}

static void cap_try_connect_display(CapHostWindow *w, bool headless_requested) {
    w->backend = CAP_UI_BACKEND_HEADLESS;
    if (headless_requested) return;

    // 1. Try Wayland if WAYLAND_DISPLAY is set
    const char *wl_env = getenv("WAYLAND_DISPLAY");
    if (wl_env && wl_env[0]) {
        struct wl_display *dpy = wl_display_connect(NULL);
        if (dpy) {
            w->wl_dpy = dpy;
            w->wl_reg = wl_display_get_registry(dpy);
            if (w->wl_reg) {
                wl_registry_add_listener(w->wl_reg, &g_wl_reg_listener, w);
                wl_display_roundtrip(dpy);
                wl_display_roundtrip(dpy);
            }
            if (w->wl_comp) {
                w->wl_surf = wl_compositor_create_surface(w->wl_comp);
            }
            w->xkb_ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
            w->backend = CAP_UI_BACKEND_WAYLAND;
            return;
        }
    }

    // 2. Fallback to X11/XCB if DISPLAY is set
    const char *x11_env = getenv("DISPLAY");
    if (x11_env && x11_env[0]) {
        int scr_num = 0;
        xcb_connection_t *conn = xcb_connect(NULL, &scr_num);
        if (conn && !xcb_connection_has_error(conn)) {
            const xcb_setup_t *setup = xcb_get_setup(conn);
            xcb_screen_iterator_t iter = xcb_setup_roots_iterator(setup);
            for (int i = 0; i < scr_num && iter.rem; i++) xcb_screen_next(&iter);
            if (iter.rem) {
                xcb_screen_t *scr = iter.data;
                xcb_window_t win = xcb_generate_id(conn);
                uint32_t mask = XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK;
                uint32_t vals[2] = {
                    scr->black_pixel,
                    XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_KEY_PRESS | XCB_EVENT_MASK_KEY_RELEASE |
                    XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE |
                    XCB_EVENT_MASK_POINTER_MOTION | XCB_EVENT_MASK_STRUCTURE_NOTIFY
                };
                xcb_create_window(
                    conn, XCB_COPY_FROM_PARENT, win, scr->root,
                    0, 0, (uint16_t)w->w_pt, (uint16_t)w->h_pt, 0,
                    XCB_WINDOW_CLASS_INPUT_OUTPUT, scr->root_visual, mask, vals
                );
                if ((w->kind & UI_WINDOW_START_HIDDEN) == 0u) {
                    xcb_map_window(conn, win);
                }
                xcb_flush(conn);
                w->xcb_conn = conn;
                w->xcb_win = win;
                w->backend = CAP_UI_BACKEND_X11;
                return;
            }
            xcb_disconnect(conn);
        } else if (conn) {
            xcb_disconnect(conn);
        }
    }
}

static void cap_pump_live_events_locked(CapHostWindow *w) {
    if (w->backend == CAP_UI_BACKEND_WAYLAND && w->wl_dpy) {
        pthread_mutex_unlock(&w->mu);
        wl_display_dispatch_pending(w->wl_dpy);
        wl_display_flush(w->wl_dpy);
        pthread_mutex_lock(&w->mu);
    } else if (w->backend == CAP_UI_BACKEND_X11 && w->xcb_conn) {
        xcb_generic_event_t *ev = NULL;
        while ((ev = xcb_poll_for_event(w->xcb_conn)) != NULL) {
            uint8_t type = ev->response_type & ~0x80u;
            if (type == XCB_BUTTON_PRESS) {
                const xcb_button_press_event_t *bp = (const xcb_button_press_event_t *)ev;
                uint64_t ts = cap_mono_ns();
                // FIX for Blood Linux gap #2: X11 buttons 4/5 (vertical) AND 6/7 (horizontal)!
                if (bp->detail == 4u || bp->detail == 5u) {
                    cap_inbox_push_locked(w, (CapHostEvent){
                        .kind = UI_EV_SCROLL,
                        .mods = 0u,
                        .a = 0,
                        .b = (bp->detail == 4u ? 24 : -24) * 16,
                        .t_ns = ts,
                    });
                } else if (bp->detail == 6u || bp->detail == 7u) {
                    cap_inbox_push_locked(w, (CapHostEvent){
                        .kind = UI_EV_SCROLL,
                        .mods = 0u,
                        .a = (bp->detail == 6u ? 24 : -24) * 16,
                        .b = 0,
                        .t_ns = ts,
                    });
                } else if (bp->detail >= 1u && bp->detail <= 3u) {
                    uint32_t btn = (bp->detail == 1u) ? UI_BUTTON_LEFT
                                 : ((bp->detail == 3u) ? UI_BUTTON_RIGHT : UI_BUTTON_MIDDLE);
                    cap_inbox_push_locked(w, (CapHostEvent){
                        .kind = UI_EV_DOWN,
                        .mods = btn << UI_BUTTON_SHIFT,
                        .a = cap_clamp_fp16((double)bp->event_x / w->scale),
                        .b = cap_clamp_fp16((double)bp->event_y / w->scale),
                        .t_ns = ts,
                    });
                }
            } else if (type == XCB_MOTION_NOTIFY) {
                const xcb_motion_notify_event_t *mn = (const xcb_motion_notify_event_t *)ev;
                cap_inbox_push_locked(w, (CapHostEvent){
                    .kind = UI_EV_MOVE, .mods = 0u,
                    .a = cap_clamp_fp16((double)mn->event_x / w->scale),
                    .b = cap_clamp_fp16((double)mn->event_y / w->scale),
                    .t_ns = cap_mono_ns(),
                });
            }
            free(ev);
        }
    }
}

// ============================================================================
// Exported Public C ABI (`cap_ui_*`)
// ============================================================================

uint32_t cap_ui_abi_version(void) {
    return CAP_UI_HOST_ABI_VERSION;
}

uint64_t cap_ui_capabilities(void) {
    uint64_t caps = UI_CAP_TRIS
         | UI_CAP_GLASS
         | UI_CAP_EXTERNAL_TEX
         | UI_CAP_UI_SCALE
         | UI_CAP_LAYER_OVERLAY
         | UI_CAP_IME
         | UI_CAP_QUAD_FROST
         | UI_CAP_HSCROLL;
    if (cap_vk_probe_available()) {
        caps |= UI_CAP_VULKAN_GPU;
    }
    return caps;
}

uint64_t cap_ui_now_ns(void) {
    return cap_mono_ns();
}

uint64_t cap_ui_open(uint64_t w_pt, uint64_t h_pt, const uint8_t *title_ptr, uint64_t title_len, uint64_t kind) {
    if (w_pt == 0u || h_pt == 0u || w_pt > CAP_MAX_DIM || h_pt > CAP_MAX_DIM) return 0uLL;
    CapHostWindow *win = (CapHostWindow *)calloc(1u, sizeof(CapHostWindow));
    if (!win) return 0uLL;
    pthread_mutex_init(&win->mu, NULL);
    win->kind = (uint32_t)kind;
    win->w_pt = (uint32_t)w_pt;
    win->h_pt = (uint32_t)h_pt;
    win->scale = 1.0f;
    win->ui_scale = 1.0f;
    win->visible = (kind & UI_WINDOW_START_HIDDEN) == 0u;
    win->light_theme = (kind & UI_WINDOW_LIGHT) != 0u;
    if (title_ptr && title_len > 0u) {
        size_t n = title_len < sizeof(win->title) - 1u ? (size_t)title_len : sizeof(win->title) - 1u;
        memcpy(win->title, title_ptr, n);
        win->title[n] = '\0';
    }

    if (FT_Init_FreeType(&win->ft_lib) != 0) {
        win->ft_lib = NULL;
    }
    win->hb_buf = hb_buffer_create();

    bool headless = (kind & UI_WINDOW_HEADLESS_DAEMON) != 0u;
    cap_try_connect_display(win, headless);

    if (!cap_ensure_fb_locked(win)) {
        cap_window_destroy_raw(win);
        return 0uLL;
    }
    memset(win->fb_rgba, 0, (size_t)win->fb_w * (size_t)win->fb_h * 4u);
    win->vk = cap_vk_create(win->fb_w, win->fb_h);

    uint64_t handle = cap_host_table_alloc(&g_host_table, win);
    if (handle == 0uLL) {
        cap_window_destroy_raw(win);
        return 0uLL;
    }
    return handle;
}

uint64_t cap_ui_close(uint64_t host) {
    return cap_host_table_close(&g_host_table, host, cap_window_destroy_raw) ? 0uLL : 0uLL;
}

uint64_t cap_ui_set_visible(uint64_t host, uint64_t visible) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    w->visible = visible != 0uLL;
    if (w->backend == CAP_UI_BACKEND_X11 && w->xcb_conn && w->xcb_win) {
        if (w->visible) xcb_map_window(w->xcb_conn, w->xcb_win);
        else xcb_unmap_window(w->xcb_conn, w->xcb_win);
        xcb_flush(w->xcb_conn);
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_set_title(uint64_t host, const uint8_t *title_ptr, uint64_t title_len) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    if (title_ptr && title_len > 0u) {
        size_t n = title_len < sizeof(w->title) - 1u ? (size_t)title_len : sizeof(w->title) - 1u;
        memcpy(w->title, title_ptr, n);
        w->title[n] = '\0';
    } else {
        w->title[0] = '\0';
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_set_theme(uint64_t host, uint64_t light) {
    if (light > 1uLL) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    w->light_theme = (light == 1uLL);
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_set_window_level(uint64_t host, uint64_t level) {
    if (level > UI_WINDOW_LEVEL_SCREEN_SAVER) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    w->window_level = (uint32_t)level;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

void cap_ui_set_logical_size(uint64_t host, uint32_t w_pt, uint32_t h_pt) {
    if (w_pt == 0u || h_pt == 0u || w_pt > CAP_MAX_DIM || h_pt > CAP_MAX_DIM) return;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return;
    pthread_mutex_lock(&w->mu);
    w->w_pt = w_pt;
    w->h_pt = h_pt;
    (void)cap_ensure_fb_locked(w);
    cap_inbox_push_locked(w, (CapHostEvent){
        .kind = UI_EV_RESIZE,
        .mods = 0u,
        .a = (int32_t)(w_pt * 16u),
        .b = (int32_t)(h_pt * 16u),
        .t_ns = cap_mono_ns(),
    });
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
}

uint64_t cap_ui_set_min_size(uint64_t host, float min_w_pt, float min_h_pt) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    w->min_w_pt = min_w_pt > 0.0f ? min_w_pt : 0.0f;
    w->min_h_pt = min_h_pt > 0.0f ? min_h_pt : 0.0f;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_set_cursor(uint64_t host, uint32_t kind) {
    if (kind > UI_CURSOR_RESIZE_NS) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    w->cursor_kind = kind;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_set_ui_scale(uint64_t host, uint64_t scale_milli) {
    if (scale_milli < 250uLL || scale_milli > 4000uLL) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    w->ui_scale = (float)scale_milli / 1000.0f;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

float cap_ui_ui_scale(uint64_t host) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 1.0f;
    pthread_mutex_lock(&w->mu);
    float s = w->ui_scale;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return s;
}

uint64_t cap_ui_set_glass(uint64_t host, const CapGlassKnobs *knobs_ptr, uint64_t knobs_len) {
    if (!knobs_ptr || knobs_len == 0uLL) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    w->glass = *knobs_ptr;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_toggle_fullscreen(uint64_t host) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    w->fullscreen = !w->fullscreen;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint32_t cap_ui_backend_kind(uint64_t host) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return CAP_UI_BACKEND_HEADLESS;
    pthread_mutex_lock(&w->mu);
    uint32_t b = w->backend;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return b;
}

uint64_t cap_ui_display_metrics(uint64_t host, CapDisplayMetrics *out_ptr) {
    if (!out_ptr) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    memset(out_ptr, 0, sizeof(*out_ptr));
    out_ptr->frame[0] = 0.0f;
    out_ptr->frame[1] = 0.0f;
    out_ptr->frame[2] = (float)(w->w_pt > 1920u ? w->w_pt : 1920u);
    out_ptr->frame[3] = (float)(w->h_pt > 1080u ? w->h_pt : 1080u);
    memcpy(out_ptr->visible, out_ptr->frame, sizeof(float) * 4u);
    out_ptr->scale = w->scale;
    out_ptr->flags = UI_DISPLAY_IS_PRIMARY | UI_DISPLAY_TOP_LEFT_ORIGIN;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_window_size(uint64_t host, uint32_t *out_w, uint32_t *out_h) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    if (out_w) *out_w = w->fb_w;
    if (out_h) *out_h = w->fb_h;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_post_event(uint64_t host, uint64_t kind, uint64_t mods, int64_t a, int64_t b) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    cap_inbox_push_locked(w, (CapHostEvent){
        .kind = (uint32_t)kind,
        .mods = (uint32_t)mods,
        .a = (int32_t)a,
        .b = (int32_t)b,
        .t_ns = cap_mono_ns(),
    });
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_push_scroll_event(uint64_t host, float dx_pt, float dy_pt, uint32_t mods, uint32_t precise) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    uint32_t m = (mods & 0xFu) | (precise ? UI_WHEEL_PRECISE : 0u);
    pthread_mutex_lock(&w->mu);
    cap_inbox_push_locked(w, (CapHostEvent){
        .kind = UI_EV_SCROLL,
        .mods = m,
        .a = cap_clamp_fp16((double)dx_pt),
        .b = cap_clamp_fp16((double)dy_pt),
        .t_ns = cap_mono_ns(),
    });
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_poll(uint64_t host, uint64_t wait_ms, CapHostEvent *ev_ptr, uint64_t ev_cap) {
    if (!ev_ptr || ev_cap == 0uLL) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    cap_pump_live_events_locked(w);
    uint64_t n = 0uLL;
    while (n < ev_cap && cap_inbox_pop_locked(w, &ev_ptr[n])) {
        n++;
    }
    if (n == 0uLL && wait_ms > 0uLL) {
        int cap_ms = wait_ms > 100uLL ? 100 : (int)wait_ms;
        pthread_mutex_unlock(&w->mu);
        (void)poll(NULL, 0, cap_ms);
        pthread_mutex_lock(&w->mu);
        cap_pump_live_events_locked(w);
        while (n < ev_cap && cap_inbox_pop_locked(w, &ev_ptr[n])) {
            n++;
        }
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return n;
}

uint64_t cap_ui_set_ime_cursor(uint64_t host, const CapImeCursor *cursor_ptr) {
    if (!cursor_ptr) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    w->ime.cursor = *cursor_ptr;
    if (w->backend == CAP_UI_BACKEND_WAYLAND && w->wl_ti) {
        if (cursor_ptr->active) {
            cap_ti_v3_enable(w->wl_ti);
            cap_ti_v3_set_cursor_rectangle(
                w->wl_ti,
                (int32_t)lroundf(cursor_ptr->x),
                (int32_t)lroundf(cursor_ptr->y),
                (int32_t)lroundf(cursor_ptr->w > 1.0f ? cursor_ptr->w : 1.0f),
                (int32_t)lroundf(cursor_ptr->h > 1.0f ? cursor_ptr->h : 16.0f)
            );
        } else {
            cap_ti_v3_disable(w->wl_ti);
        }
        cap_ti_v3_commit(w->wl_ti);
        wl_display_flush(w->wl_dpy);
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_ime_inject_preedit(uint64_t host, const uint8_t *text_ptr, uint64_t text_len, int32_t cursor_begin, int32_t cursor_end) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    cap_ime_set_pending_preedit_locked(w, text_ptr, (size_t)text_len, cursor_begin, cursor_end);
    cap_ime_apply_done_locked(w);
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_ime_inject_commit(uint64_t host, const uint8_t *text_ptr, uint64_t text_len, uint32_t composed) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    cap_ime_set_pending_commit_locked(w, text_ptr, (size_t)text_len, composed != 0u);
    cap_ime_apply_done_locked(w);
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_ime_preedit(uint64_t host, uint8_t *out_ptr, uint64_t out_cap) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    uint64_t len = w->ime.preedit_len;
    if (out_ptr && out_cap > 0uLL && len > 0uLL) {
        uint64_t n = len < out_cap ? len : out_cap;
        memcpy(out_ptr, w->ime.preedit, (size_t)n);
        len = n;
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return len;
}

uint64_t cap_ui_ime_commit(uint64_t host, uint8_t *out_ptr, uint64_t out_cap) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    uint64_t len = w->ime.commit_len;
    if (out_ptr && out_cap > 0uLL && len > 0uLL) {
        uint64_t n = len < out_cap ? len : out_cap;
        memcpy(out_ptr, w->ime.commit, (size_t)n);
        len = n;
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return len;
}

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
) {
    (void)icons_ptr; (void)icons_len; (void)flags; (void)sidebar_w_milli;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    if (!cap_ensure_fb_locked(w)) {
        pthread_mutex_unlock(&w->mu);
        cap_host_table_end_borrow(&g_host_table, host);
        return 0uLL;
    }

    // Clear color according to theme / window kind
    uint8_t bg_r = w->light_theme ? 245u : 20u;
    uint8_t bg_g = w->light_theme ? 245u : 20u;
    uint8_t bg_b = w->light_theme ? 247u : 24u;
    uint8_t bg_a = ((w->kind & UI_WINDOW_KIND_MASK) == UI_WINDOW_OVERLAY_HUD) ? 0u : 255u;
    uint8_t clear_rgba[4] = { bg_r, bg_g, bg_b, bg_a };

    // Determine highest active draw band (at least 6 bands: 0..5)
    uint32_t max_band = 5u;
    for (uint64_t i = 0uLL; i < quads_len && quads_ptr; i++) {
        uint32_t b = (quads_ptr[i].flags & UI_DRAW_BAND_MASK) >> UI_DRAW_BAND_SHIFT;
        if (b > max_band && b < 32u) max_band = b;
    }
    for (uint64_t i = 0uLL; i < images_len && images_ptr; i++) {
        uint32_t b = (images_ptr[i].flags & UI_DRAW_BAND_MASK) >> UI_DRAW_BAND_SHIFT;
        if (b > max_band && b < 32u) max_band = b;
    }

    // Attempt real Vulkan 1.3 + SPIR-V hardware GPU rendering for clear + Quads + Images
    bool vk_rendered = false;
    if (w->vk && cap_vk_is_active(w->vk)) {
        CapVkTextureRef ext_refs[UI_MAX_EXTERNAL];
        CapVkTextureRef img_refs[UI_MAX_IMAGES];
        for (uint32_t i = 0u; i < UI_MAX_EXTERNAL; i++) {
            ext_refs[i].pixels = w->ext_slots[i].pixels;
            ext_refs[i].w = w->ext_slots[i].w;
            ext_refs[i].h = w->ext_slots[i].h;
            ext_refs[i].stride = w->ext_slots[i].stride;
            ext_refs[i].order = w->ext_slots[i].order;
            ext_refs[i].gen = w->ext_slots[i].gen;
            ext_refs[i].used = w->ext_slots[i].used;
        }
        for (uint32_t i = 0u; i < UI_MAX_IMAGES; i++) {
            img_refs[i].pixels = w->images[i].pixels;
            img_refs[i].w = w->images[i].w;
            img_refs[i].h = w->images[i].h;
            img_refs[i].stride = w->images[i].stride;
            img_refs[i].order = w->images[i].order;
            img_refs[i].gen = w->images[i].gen;
            img_refs[i].used = w->images[i].used;
        }
        vk_rendered = cap_vk_render_frame(
            w->vk, w->fb_w, w->fb_h, w->scale, clear_rgba,
            quads_ptr, quads_len,
            images_ptr, images_len,
            clips_ptr, clips_len,
            ext_refs, UI_MAX_EXTERNAL,
            img_refs, UI_MAX_IMAGES,
            w->fb_rgba
        );
    }

    if (!vk_rendered) {
        size_t px_count = (size_t)w->fb_w * (size_t)w->fb_h;
        for (size_t i = 0u; i < px_count; i++) {
            uint8_t *p = w->fb_rgba + i * 4u;
            p[0] = bg_r; p[1] = bg_g; p[2] = bg_b; p[3] = bg_a;
        }
    }

    // 2-Layer (layer=0 Base, layer=1 Overlay) x 6-Band pass execution
    // When Vulkan rendered clear + Quads + Images on GPU, only composite remaining Tri/Stroke/Text bands.
    bool need_cpu_pass = !vk_rendered || (tris_len > 0uLL && tris_ptr) ||
                         (strokes_len > 0uLL && strokes_ptr) || (runs_len > 0uLL && runs_ptr);
    if (need_cpu_pass) {
        for (uint32_t layer = 0u; layer < 2u; layer++) {
            bool want_ov = (layer == 1u);
            for (uint32_t band = 0u; band <= max_band; band++) {
                if (!vk_rendered) {
                    for (uint64_t i = 0uLL; i < quads_len && quads_ptr; i++) {
                        bool ov = (quads_ptr[i].flags & UI_QUAD_OVERLAY) != 0u;
                        uint32_t b = (quads_ptr[i].flags & UI_DRAW_BAND_MASK) >> UI_DRAW_BAND_SHIFT;
                        if (ov == want_ov && b == band) {
                            cap_draw_quad_locked(w, &quads_ptr[i], clips_ptr, clips_len);
                        }
                    }
                }
                for (uint64_t i = 0uLL; i < tris_len && tris_ptr; i++) {
                    bool ov = (tris_ptr[i].meta[1] & UI_QUAD_OVERLAY) != 0u;
                    uint32_t b = (tris_ptr[i].meta[1] & UI_DRAW_BAND_MASK) >> UI_DRAW_BAND_SHIFT;
                    if (ov == want_ov && b == band) {
                        cap_draw_tri_locked(w, &tris_ptr[i], clips_ptr, clips_len);
                    }
                }
                if (!vk_rendered) {
                    for (uint64_t i = 0uLL; i < images_len && images_ptr; i++) {
                        bool ov = (images_ptr[i].flags & UI_QUAD_OVERLAY) != 0u;
                        uint32_t b = (images_ptr[i].flags & UI_DRAW_BAND_MASK) >> UI_DRAW_BAND_SHIFT;
                        if (ov == want_ov && b == band) {
                            cap_draw_image_locked(w, &images_ptr[i], clips_ptr, clips_len);
                        }
                    }
                }
                for (uint64_t i = 0uLL; i < strokes_len && strokes_ptr; i++) {
                    bool ov = (strokes_ptr[i].meta[2] & UI_STROKE_OVERLAY) != 0u;
                    uint32_t b = (strokes_ptr[i].meta[2] & UI_DRAW_BAND_MASK) >> UI_DRAW_BAND_SHIFT;
                    if (ov == want_ov && b == band) {
                        cap_draw_stroke_locked(w, &strokes_ptr[i], clips_ptr, clips_len);
                    }
                }
                for (uint64_t i = 0uLL; i < runs_len && runs_ptr; i++) {
                    bool ov = (runs_ptr[i].align & UI_RUN_OVERLAY) != 0u;
                    uint32_t b = (runs_ptr[i].align & UI_RUN_BANDED) != 0u ? (uint32_t)runs_ptr[i].clip[1] : 0u;
                    if (ov == want_ov && b == band) {
                        cap_draw_text_run_locked(w, &runs_ptr[i], text_bytes_ptr, text_bytes_len, clips_ptr, clips_len);
                    }
                }
            }
        }
    }

    w->fence_counter++;
    uint64_t token = w->fence_counter;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return token;
}

uint64_t cap_ui_gpu_fence(uint64_t host, uint64_t token) {
    (void)token;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    cap_host_table_end_borrow(&g_host_table, host);
    // Synchronous software/offscreen submission completes immediately -> 0 means complete
    return 0uLL;
}

uint64_t cap_ui_readback_rgba(uint64_t host, uint8_t *dst_ptr, uint64_t dst_cap, uint32_t *out_w, uint32_t *out_h) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    uint64_t bytes = (uint64_t)w->fb_w * (uint64_t)w->fb_h * 4uLL;
    if (out_w) *out_w = w->fb_w;
    if (out_h) *out_h = w->fb_h;
    uint64_t written = bytes;
    if (dst_ptr) {
        if (dst_cap < bytes || !w->fb_rgba) {
            written = 0uLL;
        } else {
            memcpy(dst_ptr, w->fb_rgba, (size_t)bytes);
        }
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return written;
}

uint32_t cap_ui_is_vulkan_active(uint64_t host) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0u;
    pthread_mutex_lock(&w->mu);
    uint32_t active = (w->vk && cap_vk_is_active(w->vk)) ? 1u : 0u;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return active;
}

uint32_t cap_ui_gpu_device_name(uint64_t host, char *dst, uint32_t cap) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0u;
    pthread_mutex_lock(&w->mu);
    uint32_t n = cap_vk_device_name(w->vk, dst, cap);
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return n;
}

static bool cap_store_texture(CapTextureSlot *slot, const uint8_t *px, uint32_t w, uint32_t h, uint32_t stride, uint32_t order) {
    if (!px || w == 0u || h == 0u || w > CAP_MAX_DIM || h > CAP_MAX_DIM) return false;
    uint32_t min_stride = w * 4u;
    if (stride == 0u) stride = min_stride;
    if (stride < min_stride) return false;
    size_t total = (size_t)stride * (size_t)h;
    uint8_t *copy = (uint8_t *)malloc(total);
    if (!copy) return false;
    memcpy(copy, px, total);
    free(slot->pixels);
    slot->pixels = copy;
    slot->w = w;
    slot->h = h;
    slot->stride = stride;
    slot->order = order;
    slot->gen++;
    slot->used = true;
    return true;
}

uint64_t cap_ui_upload_image(uint64_t host, uint64_t id, const uint8_t *rgba_ptr, uint64_t rgba_len, uint64_t w_px, uint64_t h_px) {
    if (id < 1uLL || id > UI_MAX_IMAGES || rgba_len < w_px * h_px * 4uLL) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    bool ok = cap_store_texture(&w->images[id - 1uLL], rgba_ptr, (uint32_t)w_px, (uint32_t)h_px, (uint32_t)(w_px * 4uLL), UI_PIXEL_RGBA8);
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return ok ? id : 0uLL;
}

uint64_t cap_ui_release_image(uint64_t host, uint64_t id) {
    if (id < 1uLL || id > UI_MAX_IMAGES) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    CapTextureSlot *slot = &w->images[id - 1uLL];
    free(slot->pixels);
    slot->pixels = NULL;
    slot->w = slot->h = slot->stride = 0u;
    slot->used = false;
    if (w->vk) cap_vk_release_texture(w->vk, false, (uint32_t)(id - 1uLL));
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_set_external_surface(uint64_t host, uint64_t slot, const uint8_t *rgba_ptr, uint32_t w_px, uint32_t h_px, uint32_t stride, uint32_t order) {
    if (slot < 1uLL || slot > UI_MAX_EXTERNAL) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    bool ok = cap_store_texture(&w->ext_slots[slot - 1uLL], rgba_ptr, w_px, h_px, stride, order);
    uint64_t gen = ok ? w->ext_slots[slot - 1uLL].gen : 0uLL;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return gen;
}

uint64_t cap_ui_clear_external_surface(uint64_t host, uint64_t slot) {
    if (slot < 1uLL || slot > UI_MAX_EXTERNAL) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    CapTextureSlot *s = &w->ext_slots[slot - 1uLL];
    free(s->pixels);
    s->pixels = NULL;
    s->w = s->h = s->stride = 0u;
    s->used = false;
    if (w->vk) cap_vk_release_texture(w->vk, true, (uint32_t)(slot - 1uLL));
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_external_surface_info(uint64_t host, uint64_t slot, uint32_t *out_w, uint32_t *out_h, uint64_t *out_gen) {
    if (slot < 1uLL || slot > UI_MAX_EXTERNAL) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    const CapTextureSlot *s = &w->ext_slots[slot - 1uLL];
    uint64_t ok = s->used ? 1uLL : 0uLL;
    if (out_w) *out_w = s->w;
    if (out_h) *out_h = s->h;
    if (out_gen) *out_gen = s->gen;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return ok;
}

uint64_t cap_ui_register_font(uint64_t host, uint64_t face, const uint8_t *spec_ptr, uint64_t spec_len, uint64_t weight) {
    if (face >= CAP_FACE_SLOTS || !spec_ptr || spec_len == 0uLL) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    char spec[256];
    size_t n = spec_len < sizeof(spec) - 1u ? (size_t)spec_len : sizeof(spec) - 1u;
    memcpy(spec, spec_ptr, n);
    spec[n] = '\0';

    pthread_mutex_lock(&w->mu);
    CapFaceSlot *slot = &w->faces[face];
    if (slot->hb_font) { hb_font_destroy(slot->hb_font); slot->hb_font = NULL; }
    if (slot->ft_face) { FT_Done_Face(slot->ft_face); slot->ft_face = NULL; }
    slot->loaded_px = 0.0f;
    bool ok = false;
    if (spec[0] == '/') {
        snprintf(slot->path, sizeof(slot->path), "%s", spec);
        slot->index = 0;
        slot->resolved = true;
        ok = true;
    } else {
        ok = cap_fc_find_font(spec, cap_fc_weight_from_ui(weight), slot->path, sizeof(slot->path), &slot->index);
        slot->resolved = ok;
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return ok ? 1uLL : 0uLL;
}

uint64_t cap_ui_measure_text(
    uint64_t host,
    const uint8_t *text_ptr, uint64_t text_len,
    float size_pt, uint64_t weight,
    const uint8_t *family_ptr, uint64_t family_len,
    float *out_w, float *out_ascent, float *out_descent, uint32_t *out_glyph_count
) {
    if (!(size_pt > 0.0f)) size_pt = 14.0f;
    if (out_w) *out_w = 0.0f;
    if (out_ascent) *out_ascent = size_pt * 0.8f;
    if (out_descent) *out_descent = size_pt * 0.2f;
    if (out_glyph_count) *out_glyph_count = 0u;
    if (!text_ptr || text_len == 0uLL) return 1uLL;

    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    uint32_t face_id = (uint32_t)(weight & 3uLL);
    if (family_ptr && family_len > 0uLL) {
        if (family_len >= 4uLL && strncasecmp((const char *)family_ptr, "mono", 4u) == 0) {
            face_id = 4u;
        }
    }
    CapFaceSlot *face = cap_ensure_face_locked(w, face_id, size_pt);
    if (face && face->ft_face && face->hb_font && w->hb_buf) {
        hb_buffer_clear_contents(w->hb_buf);
        hb_buffer_add_utf8(w->hb_buf, (const char *)text_ptr, (int)text_len, 0, (int)text_len);
        hb_buffer_guess_segment_properties(w->hb_buf);
        hb_shape(face->hb_font, w->hb_buf, NULL, 0u);
        unsigned int count = 0u;
        hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(w->hb_buf, &count);
        float total_px = 0.0f;
        for (unsigned int i = 0u; i < count; i++) {
            total_px += (float)pos[i].x_advance / 64.0f;
        }
        float inv_s = w->scale > 0.0f ? (1.0f / w->scale) : 1.0f;
        if (out_w) *out_w = total_px * inv_s;
        if (out_ascent) *out_ascent = ((float)face->ft_face->size->metrics.ascender / 64.0f) * inv_s;
        if (out_descent) *out_descent = fabsf((float)face->ft_face->size->metrics.descender / 64.0f) * inv_s;
        if (out_glyph_count) *out_glyph_count = count;
    } else {
        // Fallback proportional metrics when container has zero system fonts installed
        uint32_t cp_count = 0u;
        for (uint64_t i = 0uLL; i < text_len; i++) {
            if ((text_ptr[i] & 0xC0u) != 0x80u) cp_count++;
        }
        if (out_w) *out_w = (float)cp_count * size_pt * 0.56f;
        if (out_glyph_count) *out_glyph_count = cp_count;
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}

uint64_t cap_ui_font_metrics(uint64_t host, float size_pt, uint64_t face, float out4[4]) {
    if (!out4) return 0uLL;
    if (!(size_pt > 0.0f)) size_pt = 14.0f;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    CapFaceSlot *f = cap_ensure_face_locked(w, (uint32_t)face, size_pt);
    if (f && f->ft_face) {
        float inv_s = w->scale > 0.0f ? (1.0f / w->scale) : 1.0f;
        float asc = ((float)f->ft_face->size->metrics.ascender / 64.0f) * inv_s;
        float desc = fabsf((float)f->ft_face->size->metrics.descender / 64.0f) * inv_s;
        float height = ((float)f->ft_face->size->metrics.height / 64.0f) * inv_s;
        float lead = height > (asc + desc) ? (height - asc - desc) : 0.0f;
        out4[0] = asc;
        out4[1] = desc;
        out4[2] = lead;
        out4[3] = asc * 0.72f;
    } else {
        out4[0] = size_pt * 0.80f;
        out4[1] = size_pt * 0.20f;
        out4[2] = size_pt * 0.15f;
        out4[3] = size_pt * 0.70f;
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 4uLL;
}

uint64_t cap_ui_shape_run(uint64_t host, const uint8_t *text_ptr, uint64_t text_len, float size_pt, uint64_t face, CapShapedGlyph *out_glyphs, uint64_t out_cap) {
    if (!text_ptr || text_len == 0uLL) return 0uLL;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    CapFaceSlot *f = cap_ensure_face_locked(w, (uint32_t)face, size_pt);
    uint64_t written = 0uLL;
    if (f && f->ft_face && f->hb_font && w->hb_buf) {
        hb_buffer_clear_contents(w->hb_buf);
        hb_buffer_add_utf8(w->hb_buf, (const char *)text_ptr, (int)text_len, 0, (int)text_len);
        hb_buffer_guess_segment_properties(w->hb_buf);
        hb_shape(f->hb_font, w->hb_buf, NULL, 0u);
        unsigned int count = 0u;
        hb_glyph_info_t *infos = hb_buffer_get_glyph_infos(w->hb_buf, &count);
        hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(w->hb_buf, &count);
        float inv_s = w->scale > 0.0f ? (1.0f / w->scale) : 1.0f;
        written = count;
        if (out_glyphs && out_cap > 0uLL) {
            uint64_t lim = count < out_cap ? count : out_cap;
            for (uint64_t i = 0uLL; i < lim; i++) {
                out_glyphs[i].gid = infos[i].codepoint;
                out_glyphs[i].cluster = infos[i].cluster;
                out_glyphs[i].x_advance = ((float)pos[i].x_advance / 64.0f) * inv_s;
                out_glyphs[i].y_advance = ((float)pos[i].y_advance / 64.0f) * inv_s;
                out_glyphs[i].x_offset = ((float)pos[i].x_offset / 64.0f) * inv_s;
                out_glyphs[i].y_offset = ((float)pos[i].y_offset / 64.0f) * inv_s;
            }
            written = lim;
        }
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return written;
}

uint64_t cap_ui_rasterize_glyph(
    uint64_t host, uint32_t gid, float size_pt, uint64_t face,
    uint8_t *dst_alpha, uint64_t dst_cap,
    uint32_t *out_w, uint32_t *out_h, int32_t *out_bx, int32_t *out_by
) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    uint64_t bytes = 0uLL;
    CapFaceSlot *f = cap_ensure_face_locked(w, (uint32_t)face, size_pt);
    if (f && f->ft_face &&
        FT_Load_Glyph(f->ft_face, gid, FT_LOAD_DEFAULT) == 0 &&
        FT_Render_Glyph(f->ft_face->glyph, FT_RENDER_MODE_NORMAL) == 0) {
        FT_GlyphSlot gs = f->ft_face->glyph;
        FT_Bitmap *bm = &gs->bitmap;
        uint32_t bw = bm->width;
        uint32_t bh = bm->rows;
        if (out_w) *out_w = bw;
        if (out_h) *out_h = bh;
        if (out_bx) *out_bx = gs->bitmap_left;
        if (out_by) *out_by = gs->bitmap_top;
        bytes = (uint64_t)bw * (uint64_t)bh;
        if (dst_alpha && bytes > 0uLL) {
            if (dst_cap >= bytes) {
                for (uint32_t r = 0u; r < bh; r++) {
                    memcpy(dst_alpha + (size_t)r * (size_t)bw,
                           bm->buffer + (size_t)r * (size_t)abs(bm->pitch),
                           (size_t)bw);
                }
            } else {
                bytes = 0uLL;
            }
        }
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return bytes;
}

uint64_t cap_ui_clipboard_write(uint64_t host, const uint8_t *text_ptr, uint64_t text_len) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    free(w->clipboard);
    w->clipboard = NULL;
    w->clipboard_len = 0u;
    bool ok = true;
    if (text_ptr && text_len > 0uLL) {
        size_t n = text_len < CAP_CLIP_BUF_CAP ? (size_t)text_len : CAP_CLIP_BUF_CAP;
        w->clipboard = (uint8_t *)malloc(n);
        if (w->clipboard) {
            memcpy(w->clipboard, text_ptr, n);
            w->clipboard_len = n;
        } else {
            ok = false;
        }
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return ok ? 1uLL : 0uLL;
}

uint64_t cap_ui_clipboard_read(uint64_t host, uint8_t *out_ptr, uint64_t out_cap) {
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    uint64_t len = (uint64_t)w->clipboard_len;
    if (out_ptr && out_cap > 0uLL && len > 0uLL && w->clipboard) {
        uint64_t n = len < out_cap ? len : out_cap;
        memcpy(out_ptr, w->clipboard, (size_t)n);
        len = n;
    }
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return len;
}

uint64_t cap_ui_a11y_update(uint64_t host, const CapA11yNode *nodes_ptr, uint64_t nodes_len, uint64_t focus_id) {
    (void)nodes_ptr;
    CapHostWindow *w = (CapHostWindow *)cap_host_table_borrow(&g_host_table, host);
    if (!w) return 0uLL;
    pthread_mutex_lock(&w->mu);
    w->a11y_node_count = nodes_len;
    w->a11y_focus_id = focus_id;
    pthread_mutex_unlock(&w->mu);
    cap_host_table_end_borrow(&g_host_table, host);
    return 1uLL;
}
