// Origin: Derived from _ref/blood/pkg/ui/{mac/ui_types.h,ui_host_abi_gen.h} (MIT, anomalyco/blood, commit 302a713fa5f2)
// Exact binary-compatible C11/C23 GPU instance, event, display, a11y, and IME ABI types shared by
// @cap/ui-host native libraries (Linux/macOS/Windows) and @cap/ui GPU FrameBuffers.
#ifndef CAP_UI_TYPES_H
#define CAP_UI_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct __attribute__((aligned(16))) CapQuadInst {
    float    rect[4];
    float    clip[4];
    uint32_t kind;
    uint32_t flags;
    uint16_t radii[4];
    uint16_t border[4];
    uint16_t fill[4];
    uint16_t second_ink[4];
    uint16_t shadow[4];
} CapQuadInst;
_Static_assert(sizeof(CapQuadInst) == 80, "CapQuadInst: size");
_Static_assert(_Alignof(CapQuadInst) == 16, "CapQuadInst: align");
_Static_assert(offsetof(CapQuadInst, rect) == 0, "CapQuadInst.rect");
_Static_assert(offsetof(CapQuadInst, clip) == 16, "CapQuadInst.clip");
_Static_assert(offsetof(CapQuadInst, kind) == 32, "CapQuadInst.kind");
_Static_assert(offsetof(CapQuadInst, flags) == 36, "CapQuadInst.flags");
_Static_assert(offsetof(CapQuadInst, radii) == 40, "CapQuadInst.radii");
_Static_assert(offsetof(CapQuadInst, border) == 48, "CapQuadInst.border");
_Static_assert(offsetof(CapQuadInst, fill) == 56, "CapQuadInst.fill");
_Static_assert(offsetof(CapQuadInst, second_ink) == 64, "CapQuadInst.second_ink");
_Static_assert(offsetof(CapQuadInst, shadow) == 72, "CapQuadInst.shadow");

typedef struct __attribute__((aligned(8))) CapGlyphInst {
    float    pos[2];
    uint16_t color[4];
    uint16_t size[2];
    uint16_t uv_pos[2];
    uint16_t uv_size[2];
    uint32_t clip_ix;
} CapGlyphInst;
_Static_assert(sizeof(CapGlyphInst) == 32, "CapGlyphInst: size");
_Static_assert(_Alignof(CapGlyphInst) == 8, "CapGlyphInst: align");
_Static_assert(offsetof(CapGlyphInst, color) == 8, "CapGlyphInst.color");
_Static_assert(offsetof(CapGlyphInst, clip_ix) == 28, "CapGlyphInst.clip_ix");

typedef struct __attribute__((aligned(16))) CapStrokeInst {
    float    ctrl[4];
    float    end_w[4];
    uint16_t arc[4];
    uint16_t ink[4];
    uint32_t meta[4];
} CapStrokeInst;
_Static_assert(sizeof(CapStrokeInst) == 64, "CapStrokeInst: size");
_Static_assert(_Alignof(CapStrokeInst) == 16, "CapStrokeInst: align");
_Static_assert(offsetof(CapStrokeInst, end_w) == 16, "CapStrokeInst.end_w");
_Static_assert(offsetof(CapStrokeInst, arc) == 32, "CapStrokeInst.arc");
_Static_assert(offsetof(CapStrokeInst, ink) == 40, "CapStrokeInst.ink");
_Static_assert(offsetof(CapStrokeInst, meta) == 48, "CapStrokeInst.meta");

typedef struct __attribute__((aligned(16))) CapTriInst {
    float    a[2];
    float    b[2];
    float    c[2];
    uint16_t ink_a[4];
    uint16_t ink_b[4];
    uint16_t ink_c[4];
    uint32_t meta[4];
} CapTriInst;
_Static_assert(sizeof(CapTriInst) == 64, "CapTriInst: size");
_Static_assert(_Alignof(CapTriInst) == 16, "CapTriInst: align");
_Static_assert(offsetof(CapTriInst, b) == 8, "CapTriInst.b");
_Static_assert(offsetof(CapTriInst, c) == 16, "CapTriInst.c");
_Static_assert(offsetof(CapTriInst, ink_a) == 24, "CapTriInst.ink_a");
_Static_assert(offsetof(CapTriInst, meta) == 48, "CapTriInst.meta");

typedef struct __attribute__((aligned(16))) CapImageInst {
    float    rect[4];
    float    clip[4];
    float    uv[4];
    uint16_t tint[4];
    uint32_t image;
    uint32_t flags;
} CapImageInst;
_Static_assert(sizeof(CapImageInst) == 64, "CapImageInst: size");
_Static_assert(_Alignof(CapImageInst) == 16, "CapImageInst: align");
_Static_assert(offsetof(CapImageInst, uv) == 32, "CapImageInst.uv");
_Static_assert(offsetof(CapImageInst, tint) == 48, "CapImageInst.tint");
_Static_assert(offsetof(CapImageInst, image) == 56, "CapImageInst.image");
_Static_assert(offsetof(CapImageInst, flags) == 60, "CapImageInst.flags");

typedef struct __attribute__((aligned(16))) CapTextRun {
    float    rect[4];
    float    clip[4];
    uint32_t byte_off;
    uint32_t byte_len;
    uint16_t size_milli;
    uint8_t  face;
    uint8_t  align;
    uint8_t  rgba[4];
    float    shift[2];
    float    loose;
    float    fade_y;
} CapTextRun;
_Static_assert(sizeof(CapTextRun) == 64, "CapTextRun: size");
_Static_assert(_Alignof(CapTextRun) == 16, "CapTextRun: align");
_Static_assert(offsetof(CapTextRun, byte_off) == 32, "CapTextRun.byte_off");
_Static_assert(offsetof(CapTextRun, size_milli) == 40, "CapTextRun.size_milli");
_Static_assert(offsetof(CapTextRun, rgba) == 44, "CapTextRun.rgba");
_Static_assert(offsetof(CapTextRun, shift) == 48, "CapTextRun.shift");
_Static_assert(offsetof(CapTextRun, fade_y) == 60, "CapTextRun.fade_y");

typedef struct __attribute__((aligned(16))) CapIconRun {
    float    rect[4];
    float    clip[4];
    uint32_t byte_off;
    uint32_t byte_len;
    uint16_t size_milli;
    uint8_t  kind;
    uint8_t  weight;
    uint8_t  rgba[4];
} CapIconRun;
_Static_assert(sizeof(CapIconRun) == 48, "CapIconRun: size");
_Static_assert(_Alignof(CapIconRun) == 16, "CapIconRun: align");

typedef struct __attribute__((aligned(8))) CapHostEvent {
    uint32_t kind;
    uint32_t mods;
    int32_t  a;
    int32_t  b;
    uint64_t t_ns;
} CapHostEvent;
_Static_assert(sizeof(CapHostEvent) == 24, "CapHostEvent: size");
_Static_assert(_Alignof(CapHostEvent) == 8, "CapHostEvent: align");

typedef struct __attribute__((aligned(16))) CapClipRect {
    float rect[4];
    float radii[4];
} CapClipRect;
_Static_assert(sizeof(CapClipRect) == 32, "CapClipRect: size");
_Static_assert(_Alignof(CapClipRect) == 16, "CapClipRect: align");

typedef struct CapGlassKnobs {
    float    glass_opacity;
    float    frost_opacity;
    float    tint_alpha;
    float    corner_radius;
    uint32_t tint_rgb;
    uint32_t style;
    uint32_t appearance;
} CapGlassKnobs;
_Static_assert(sizeof(CapGlassKnobs) == 28, "CapGlassKnobs: size");
_Static_assert(_Alignof(CapGlassKnobs) == 4, "CapGlassKnobs: align");

typedef struct __attribute__((aligned(16))) CapDisplayMetrics {
    float    frame[4];
    float    visible[4];
    float    safe_insets[4];
    float    aux_top_left_w;
    float    aux_top_right_w;
    float    scale;
    uint32_t flags;
} CapDisplayMetrics;
_Static_assert(sizeof(CapDisplayMetrics) == 64, "CapDisplayMetrics: size");
_Static_assert(_Alignof(CapDisplayMetrics) == 16, "CapDisplayMetrics: align");

typedef struct __attribute__((aligned(8))) CapA11yNode {
    uint64_t id;
    uint64_t parent;
    float    x;
    float    y;
    float    w;
    float    h;
    uint32_t label_at;
    uint32_t label_len;
    uint32_t value_at;
    uint32_t value_len;
    uint32_t pos_in_set;
    uint32_t set_size;
    uint8_t  role;
    uint8_t  flags;
    uint16_t reserved;
    uint32_t pad;
} CapA11yNode;
_Static_assert(sizeof(CapA11yNode) == 64, "CapA11yNode: size");
_Static_assert(_Alignof(CapA11yNode) == 8, "CapA11yNode: align");

typedef struct CapImeCursor {
    float    x;
    float    y;
    float    w;
    float    h;
    uint32_t sel_start;
    uint32_t sel_end;
    uint32_t active;
    uint32_t pad;
} CapImeCursor;
_Static_assert(sizeof(CapImeCursor) == 32, "CapImeCursor: size");
_Static_assert(_Alignof(CapImeCursor) == 4, "CapImeCursor: align");

typedef struct CapShapedGlyph {
    uint32_t gid;
    uint32_t cluster;
    float    x_advance;
    float    y_advance;
    float    x_offset;
    float    y_offset;
} CapShapedGlyph;
_Static_assert(sizeof(CapShapedGlyph) == 24, "CapShapedGlyph: size");

#ifdef __cplusplus
}
#endif

#endif /* CAP_UI_TYPES_H */
