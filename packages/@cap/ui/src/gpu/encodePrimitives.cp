// Origin: Ported from _ref/blood/pkg/ui/gpu/encode.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// GPU frame encoder data models (`EncodeDecl`, `EncodeShown`, `DrawBands`, `LayerBand`,
// `BandTrace`, `CardSlot`) and 2-layer 6-band primitive emitters (surfaces, glass, frost,
// gradients, shadows, icons, images, strokes, triangles, PaintRect, and PaintTextAt).

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    Color, FrameBuffers, Glass, GlassRim, ICON_BAND_HI_MASK, ICON_BAND_LO_MASK, ICON_BAND_LO_SHIFT,
    ICON_CLIP_INDEX, ICON_MULTICOLOR, ICON_WEIGHT_MASK, IconRun, Id, ImageId, ImageInst, LiveAt,
    MAX_CLIPS, MAX_DRAW_BAND, NO_CLIP, NO_NODE, QUAD_DRAW_BAND_MASK, QUAD_DRAW_BAND_SHIFT,
    QUAD_FIELD_MARK, QUAD_GLASS, QUAD_GLASS_PILL, QUAD_MATERIAL_BASE, QUAD_OVERLAY, QUAD_RECT,
    QUAD_SQUIRCLE, QUAD_VIBRANCY, QuadInst, RUN_BANDED, RUN_CLIP_INDEX, RUN_ON_DARK, RUN_ON_LIGHT,
    RUN_TRIM_CAP, Rect, StrokeInst, TextAlign, TextRun, Theme, ThemeKind, TriInst, absF32, clamp01,
    clipRectRounded, emptyClip, finiteRect, frosted, glassQuad, gradientQuad, halfBorderW,
    halfMulAlpha, halfSigned, hasClipRadii, iconEmoji, iconFile, iconPrewarm, iconSymbol, imageInst,
    isFiniteF32, isNoClip, linearToSrgbU8, maxF32, minF32, nonnegF32, quad, quadFlagsForBand, textRun,
} from "./abi.cp";
import { Align, Font, IconKind, IconSpec, IconTint, Insets, Style } from "../style.cp";
import {
    Aabb, CanvasRec, PaintAt, PaintRect, PaintTextAt, clipRoundedTo, innerClipBox, paintBoundsOk,
    resolveCornerRadii, resolveCorners, resolvePaintRect, scaleRectXy, strokeBounds, strokeClipIx,
    strokeInClip, strokeIsOverlay, strokeShifted, triInClip, triIsOverlay, triShifted,
} from "./paint.cp";

// --- Encoder Constants & Snapshot Data Models ---

pub const HOVER: u8 = 1;
pub const PRESS: u8 = 2;
pub const FOCUS: u8 = 4;

pub const FADE_TEXT_FIELD: u8 = 1;
pub const FADE_TEXT_MULTILINE: u8 = 2;
pub const FADE_TEXT_BACKDROP: u8 = 4;
pub const FADE_TEXT_PLACEHOLDER: u8 = 8;

pub const MARK_LOCALE: u8 = 1;
pub const READ_ONLY: u8 = 1;

pub const MAX_CARDS: usize = 4;
pub const SCALE_XY_CAP: usize = 16;

pub const BUTTON_PAD_X: f32 = 8.0;
pub const BUTTON_PAD_Y: f32 = 4.0;
pub const FIELD_PAD_Y: f32 = 9.0;
pub const CELL_BUTTON_PAD_X: f32 = 1.0;
pub const CELL_BUTTON_PAD_Y: f32 = 0.0;

pub const CARET_LUMA_THRESHOLD: f32 = 0.214;
pub const CARET_INK_ALPHA: f32 = 0.95;
pub const FOCUS_OUTSET: f32 = 3.5;
pub const FOCUS_STATE_LAYER_ALPHA: f32 = 0.10;

pub const BAND_BOX_CAP: usize = 16;
pub const RANK_QUAD: u8 = 0;
pub const RANK_TRI: u8 = 1;
pub const RANK_IMAGE: u8 = 2;
pub const RANK_STROKE: u8 = 3;
pub const RANK_ICON: u8 = 4;
pub const RANK_GLYPH: u8 = 5;

pub const RUN_LOCALE_MAGIC: u32 = 0x4c4f4300;
pub const ROT_CARD_KIND: u32 = 0x524f5400;
pub const STRETCH_CARD_KIND: u32 = 0x53545200;

pub struct GridKindData { at: u32 = 0, cols: u32 = 0 }

pub enum NodeKind {
    Row: Align, Col: Align, Stack, Grid: GridKindData, Scroll,
    List: u32, Text, Button, Spacer, Icon, Surface: u32,
}

pub struct IconAt { node: u32, spec: IconSpec }
pub struct ImageAt { node: u32, image: ImageId }

pub struct Mark {
    node: u32 = 0, extra: u8 = 0, flags: u8 = 0,
    multiline_field: bool = false, has_field_label: bool = false,
    value_at: u32 = 0, value_len: u32 = 0,
}

pub struct TextSlide {
    node: u32 = 0, dx: f32 = 0.0, dy: f32 = 0.0, fade_y: f32 = 0.0, min_w: f32 = 0.0, top_inset: f32 = 0.0,
}

pub struct FadeText {
    node: u32 = NO_NODE, byte_off: u32 = 0, byte_len: u32 = 0, font: Font = Font{},
    flags: u8 = 0, backdrop_luma: f32 = 0.0, slide_dx: f32 = 0.0, slide_dy: f32 = 0.0,
    slide_fade_y: f32 = 0.0, min_w: f32 = 0.0, top_inset: f32 = 0.0,
}

pub struct FadeIcon { node: u32 = NO_NODE, byte_off: u32 = 0, byte_len: u32 = 0, spec: IconSpec = IconSpec{} }
pub struct FadeImage { node: u32 = NO_NODE, image: ImageId = ImageId{}, stamp: u64 = 0 }

pub struct CardSlot {
    start_row: usize = 0, end_row: usize = 0, key: u64 = 0, group_alpha: f32 = 1.0,
    stretch_x: f32 = 0.0, stretch_y: f32 = 0.0, stretch_fade_top: f32 = 0.0,
    stretch_overlay: bool = false, stretch_rect: Rect = Rect{},
    stretch_clip: Rect = Rect{}, stretch_clip_radii: [4]f32 = [0.0, 0.0, 0.0, 0.0],

    fn isStretch(): bool { return _.stretch_x != 0.0 || _.stretch_y != 0.0 || _.stretch_fade_top > 0.0; }
}

pub struct ScaleXyAnchor { ax: f32 = 0.5, ay: f32 = 0.5 }
pub enum ScaleXySelf { StyleMode, Uniform: ScaleXyAnchor, Loose }
pub struct ScaleXyOrigin { node: u32 = NO_NODE, self_mode: ScaleXySelf = ScaleXySelf.StyleMode, loose_children: bool = false }

pub struct EncodeDecl {
    id: ManagedVec<Id>, kind: ManagedVec<NodeKind>, parent: ManagedVec<u32>, end_idx: ManagedVec<u32>,
    msg: ManagedVec<u32?>, text_at: ManagedVec<u32>, text_len: ManagedVec<u32>, font: ManagedVec<Font>,
    bytes: OwnedBytes, marks: ManagedVec<Mark>, slides: ManagedVec<TextSlide>, live_boxes: ManagedVec<LiveAt>,
    paints: ManagedVec<PaintAt>, paint_texts: ManagedVec<PaintTextAt>, images: ManagedVec<ImageAt>,
    icons: ManagedVec<IconAt>, tris_len_hint: usize = 0, strokes_len_hint: usize = 0, has_routes: bool = false,

    static fn init(alloc: std.mem.Allocator): EncodeDecl {
        return EncodeDecl{
            id: ManagedVec<Id>.init(alloc), kind: ManagedVec<NodeKind>.init(alloc),
            parent: ManagedVec<u32>.init(alloc), end_idx: ManagedVec<u32>.init(alloc),
            msg: ManagedVec<u32?>.init(alloc), text_at: ManagedVec<u32>.init(alloc),
            text_len: ManagedVec<u32>.init(alloc), font: ManagedVec<Font>.init(alloc),
            bytes: OwnedBytes.init(alloc), marks: ManagedVec<Mark>.init(alloc),
            slides: ManagedVec<TextSlide>.init(alloc), live_boxes: ManagedVec<LiveAt>.init(alloc),
            paints: ManagedVec<PaintAt>.init(alloc), paint_texts: ManagedVec<PaintTextAt>.init(alloc),
            images: ManagedVec<ImageAt>.init(alloc), icons: ManagedVec<IconAt>.init(alloc),
        };
    }

    fn nodeCount(): usize { return _.id.len; }

    fn clear(*_) {
        _.id.clearRetainingCapacity(); _.kind.clearRetainingCapacity(); _.parent.clearRetainingCapacity();
        _.end_idx.clearRetainingCapacity(); _.msg.clearRetainingCapacity(); _.text_at.clearRetainingCapacity();
        _.text_len.clearRetainingCapacity(); _.font.clearRetainingCapacity(); _.bytes.clearRetainingCapacity();
        _.marks.clearRetainingCapacity(); _.slides.clearRetainingCapacity(); _.live_boxes.clearRetainingCapacity();
        _.paints.clearRetainingCapacity(); _.paint_texts.clearRetainingCapacity();
        _.images.clearRetainingCapacity(); _.icons.clearRetainingCapacity();
        _.tris_len_hint = 0; _.strokes_len_hint = 0; _.has_routes = false;
    }

    fn deinit(*_) {
        _.id.deinit(); _.kind.deinit(); _.parent.deinit(); _.end_idx.deinit();
        _.msg.deinit(); _.text_at.deinit(); _.text_len.deinit(); _.font.deinit();
        _.bytes.deinit(); _.marks.deinit(); _.slides.deinit(); _.live_boxes.deinit();
        _.paints.deinit(); _.paint_texts.deinit(); _.images.deinit(); _.icons.deinit();
    }
    ~init() { _.deinit(); }
}

pub struct EncodeShown {
    snap_scaled_text_origin: bool = false, focus_state_layer: bool = false, focus_layer_alpha: f32 = 1.0,
    focus_fade_anchor: u32 = NO_NODE, focus_fade_alpha: f32 = 0.0, focus_anchor: u32 = NO_NODE,
    focus_visible: bool = false, cell_medium: bool = false,
    card_slots: [4]CardSlot = [CardSlot{}, CardSlot{}, CardSlot{}, CardSlot{}], card_len: u8 = 0,
    id: ManagedVec<Id>, kind: ManagedVec<NodeKind>, presented: ManagedVec<Rect>,
    scales: ManagedVec<f32>, scales_y: ManagedVec<f32>,
    scale_origins: [16]ScaleXyOrigin = [ScaleXyOrigin{}; 16], scale_origin_len: usize = 0, scale_origin_overflow: bool = false,
    clip: ManagedVec<Rect>, clip_radii: ManagedVec<[4]f32>, alpha: ManagedVec<f32>, state: ManagedVec<u8>,
    style: ManagedVec<Style>, clips: ManagedVec<Rect>, clip_slot_radii: ManagedVec<[4]f32>,
    live: ManagedVec<StrokeInst>, lives: ManagedVec<CanvasRec>, tris: ManagedVec<TriInst>,
    tri_nodes: ManagedVec<u32>, field_slides: ManagedVec<TextSlide>, field_paints: ManagedVec<PaintAt>,
    field_text: OwnedBytes, field_preedit_node: u32 = NO_NODE,
    fade_texts: ManagedVec<FadeText>, fade_icons: ManagedVec<FadeIcon>, fade_images: ManagedVec<FadeImage>,
    fade_bytes: OwnedBytes, ghost_payload: ManagedVec<u32>,
    ghost_texts_from: u32 = 0, ghost_icons_from: u32 = 0, ghost_images_from: u32 = 0,
    ghost_bytes_from: u32 = 0, exiting_from: u32 = 0,

    static fn init(alloc: std.mem.Allocator): EncodeShown {
        return EncodeShown{
            id: ManagedVec<Id>.init(alloc), kind: ManagedVec<NodeKind>.init(alloc),
            presented: ManagedVec<Rect>.init(alloc), scales: ManagedVec<f32>.init(alloc),
            scales_y: ManagedVec<f32>.init(alloc), clip: ManagedVec<Rect>.init(alloc),
            clip_radii: ManagedVec<[4]f32>.init(alloc), alpha: ManagedVec<f32>.init(alloc),
            state: ManagedVec<u8>.init(alloc), style: ManagedVec<Style>.init(alloc),
            clips: ManagedVec<Rect>.init(alloc), clip_slot_radii: ManagedVec<[4]f32>.init(alloc),
            live: ManagedVec<StrokeInst>.init(alloc), lives: ManagedVec<CanvasRec>.init(alloc),
            tris: ManagedVec<TriInst>.init(alloc), tri_nodes: ManagedVec<u32>.init(alloc),
            field_slides: ManagedVec<TextSlide>.init(alloc), field_paints: ManagedVec<PaintAt>.init(alloc),
            field_text: OwnedBytes.init(alloc), fade_texts: ManagedVec<FadeText>.init(alloc),
            fade_icons: ManagedVec<FadeIcon>.init(alloc), fade_images: ManagedVec<FadeImage>.init(alloc),
            fade_bytes: OwnedBytes.init(alloc), ghost_payload: ManagedVec<u32>.init(alloc),
        };
    }

    fn cardCount(): usize { const n: usize = _.card_len as usize; return if (n < MAX_CARDS) n else MAX_CARDS; }
    fn scaleAt(i: usize): f32 { return if (i < _.scales.len) _.scales.asSlice()[i] else 1.0; }
    fn scaleYAt(i: usize): f32 { return if (i < _.scales_y.len) _.scales_y.asSlice()[i] else _.scaleAt(i); }
    fn clipRadiiAt(i: usize): [4]f32 {
        if (i < _.clip_radii.len) return _.clip_radii.asSlice()[i];
        return [0.0, 0.0, 0.0, 0.0];
    }
    fn clipSlotRadiiAt(i: usize): [4]f32 {
        if (i < _.clip_slot_radii.len) return _.clip_slot_radii.asSlice()[i];
        return [0.0, 0.0, 0.0, 0.0];
    }

    fn pushCard(*_, slot: CardSlot): bool {
        const n = _.cardCount();
        if (n >= MAX_CARDS || slot.start_row >= slot.end_row) return false;
        if (n > 0 && slot.start_row < _.card_slots[n - 1].end_row) return false;
        _.card_slots[n] = slot;
        _.card_len = (n + 1) as u8;
        return true;
    }

    fn deinit(*_) {
        _.id.deinit(); _.kind.deinit(); _.presented.deinit(); _.scales.deinit(); _.scales_y.deinit();
        _.clip.deinit(); _.clip_radii.deinit(); _.alpha.deinit(); _.state.deinit(); _.style.deinit();
        _.clips.deinit(); _.clip_slot_radii.deinit(); _.live.deinit(); _.lives.deinit();
        _.tris.deinit(); _.tri_nodes.deinit(); _.field_slides.deinit(); _.field_paints.deinit();
        _.field_text.deinit(); _.fade_texts.deinit(); _.fade_icons.deinit(); _.fade_images.deinit();
        _.fade_bytes.deinit(); _.ghost_payload.deinit();
    }
    ~init() { _.deinit(); }
}

// --- Style, Color, Luminance & Field-Metric Helpers ---

@inline pub fn alphaU8(a: f32): u8 { return (clamp01(a) * 255.0 + 0.5) as u8; }
@inline pub fn paintState(state: u8, focus_visible: bool): u8 { return if (focus_visible) state else (state & (255 ^ FOCUS)); }

pub fn pickStateColor(base: Color?, hover: Color?, pressed: Color?, state: u8): Color? {
    if ((state & (PRESS | FOCUS)) != 0) {
        if (pc := pressed) return pc;
        if (hc := hover) return hc;
    } else if ((state & HOVER) != 0) {
        if (hc := hover) return hc;
    }
    return base;
}

@inline pub fn resolveQuadBorder(st: Style, state: u8): Color? { return pickStateColor(st.border, st.hover_border, st.pressed_border, state); }
@inline pub fn resolveInkColor(st: Style, state: u8): Color? { return pickStateColor(st.color, st.hover_color, st.pressed_color, state); }

pub fn resolveQuadFill(st: Style, is_button: bool, state: u8, theme: ThemeKind): Color {
    if (fc := pickStateColor(st.bg, st.hover_bg, st.pressed_bg, state)) return fc;
    if (!is_button) return Color.clear();
    const pal = Theme.forKind(theme);
    if ((state & (PRESS | FOCUS)) != 0) return pal.border;
    if ((state & HOVER) != 0) return pal.surface;
    return pal.bg;
}

@inline pub fn alignCode(a: TextAlign): u8 { switch (a) { .Left => return 0, .Center => return 1, .Right => return 2, } }
@inline pub fn linY(c: Color): f32 { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b; }

const THEME_TEXT_DARK: [3]u8 = [244, 244, 245];
const THEME_TEXT_LIGHT: [3]u8 = [24, 24, 27];

pub fn caretInkForLuma(bg_lin: f32): Color {
    return if (bg_lin >= CARET_LUMA_THRESHOLD) Color.srgb(30, 34, 39, CARET_INK_ALPHA) else Color.srgb(232, 238, 255, CARET_INK_ALPHA);
}

pub fn isSurfaceKind(k: NodeKind): bool { switch (k) { .Text => return false, .Spacer => return false, .Icon => return false, .Surface => return false, else => return true, } }
pub fn isButtonKind(k: NodeKind): bool { switch (k) { .Button => return true, else => return false, } }
pub fn isTextKind(k: NodeKind): bool { switch (k) { .Text => return true, else => return false, } }
pub fn isSpacerKind(k: NodeKind): bool { switch (k) { .Spacer => return true, else => return false, } }
pub fn isIconKind(k: NodeKind): bool { switch (k) { .Icon => return true, else => return false, } }

pub fn resolveBackdropLinY(decl: &EncodeDecl, shown: &EncodeShown, theme: ThemeKind, i: usize, is_btn: bool): f32 {
    const n = decl.nodeCount();
    const pal = Theme.forKind(theme);
    const parent_slice = decl.parent.asSlice();
    const kind_slice = shown.kind.asSlice();
    const style_slice = shown.style.asSlice();
    const alpha_slice = shown.alpha.asSlice();
    const state_slice = shown.state.asSlice();
    let cur: u32 = if (is_btn) (i as u32) else parent_slice[i];
    let steps: usize = 0;
    while (cur != NO_NODE && steps < n) : (steps += 1) {
        const p: usize = cur as usize;
        if (p >= n || p >= style_slice.len) break;
        const pk = kind_slice[p];
        if (isSurfaceKind(pk)) {
            const pa = alpha_slice[p];
            const ps = style_slice[p];
            if (!ps.vibrancy) {
                if (g := ps.gradient) {
                    if (0.5 * (g.start_color.a + g.end_color.a) * pa >= 0.5) return 0.5 * (linY(g.start_color) + linY(g.end_color));
                } else {
                    const fill = resolveQuadFill(ps, isButtonKind(pk), paintState(state_slice[p], shown.focus_visible), theme);
                    if (fill.a * pa >= 0.5) return linY(fill);
                }
            }
        }
        cur = parent_slice[p];
    }
    return linY(pal.bg);
}

@inline pub fn colorToRgba(c: Color, alpha: f32): [4]u8 {
    return [linearToSrgbU8(c.r), linearToSrgbU8(c.g), linearToSrgbU8(c.b), alphaU8(c.a * alpha)];
}

pub fn resolveInkRgbaState(st: Style, state: u8, theme: ThemeKind, alpha: f32): [4]u8 {
    if (c := resolveInkColor(st, state)) return colorToRgba(c, alpha);
    const base = if (theme == ThemeKind.Dark) THEME_TEXT_DARK else THEME_TEXT_LIGHT;
    return [base[0], base[1], base[2], alphaU8(alpha)];
}

pub struct InkWithLuma { rgba: [4]u8, luma: f32 }

pub fn resolveInkWithLumaState(st: Style, state: u8, theme: ThemeKind, alpha: f32): InkWithLuma {
    let luma: f32 = linY(Theme.forKind(theme).text);
    if (c := resolveInkColor(st, state)) luma = linY(c);
    return InkWithLuma{ rgba: resolveInkRgbaState(st, state, theme, alpha), luma: luma };
}

pub fn tintAlphaU8(tint: IconTint, alpha: f32): u8 {
    switch (tint) {
        .Native na => return alphaU8(na * alpha),
        .ColorVal c => return alphaU8(c.a * alpha),
        .StyleInk => return alphaU8(alpha),
    }
}

pub fn gradientBorder(st: Style, state: u8): Color? {
    if (st.vibrancy || st.gradient == null || !(nonnegF32(st.border_w) > 0.0)) return null;
    if (bc := resolveQuadBorder(st, state)) return if (bc.a > 0.0) bc else null;
    return null;
}

fn borderVisible(c: Color?): bool { if (bc := c) return bc.a > 0.0; return false; }

pub fn hasGradientBorder(st: Style): bool {
    if (st.vibrancy || st.gradient == null || !(nonnegF32(st.border_w) > 0.0)) return false;
    return borderVisible(st.border) || borderVisible(st.hover_border) || borderVisible(st.pressed_border);
}

pub fn hasVisibleShadow(st: Style, alpha: f32): bool {
    const sblur_h: f16 = @floatCast(halfBorderW(st.shadow_blur));
    const sblur_q: f32 = @floatCast(sblur_h);
    const sa_h: f16 = @floatCast(clamp01(halfMulAlpha(clamp01(nonnegF32(st.shadow_alpha)), alpha)));
    const sa_q: f32 = @floatCast(sa_h);
    return sblur_q > 0.01 && sa_q > 0.001;
}

pub fn hasGradientShadow(st: Style): bool { return !st.vibrancy && st.gradient != null && hasVisibleShadow(st, 1.0); }
@inline pub fn isGlassStyle(st: Style): bool { return st.glass != Glass.Flat || st.glass_rim != null; }
pub fn effectiveFace(f: Font): u8 { return if (f.explicit_face || f.face != 0) f.face else 0; }

fn textRectWithDefault(at: Rect, pad: Insets, def_x: f32, def_y: f32): Rect {
    if (!pad.specified) return at.insetXy(def_x, def_y);
    return Rect.init(at.x + nonnegF32(pad.left), at.y + nonnegF32(pad.top),
        nonnegF32(at.w - nonnegF32(pad.left) - nonnegF32(pad.right)),
        nonnegF32(at.h - nonnegF32(pad.top) - nonnegF32(pad.bottom)));
}

pub fn buttonTextRectIn(at: Rect, pad: Insets, cell: bool): Rect {
    return if (cell) textRectWithDefault(at, pad, CELL_BUTTON_PAD_X, CELL_BUTTON_PAD_Y) else textRectWithDefault(at, pad, BUTTON_PAD_X, BUTTON_PAD_Y);
}
pub fn editorTextRectIn(at: Rect, pad: Insets, cell: bool): Rect {
    return if (cell) textRectWithDefault(at, pad, CELL_BUTTON_PAD_X, CELL_BUTTON_PAD_Y) else textRectWithDefault(at, pad, BUTTON_PAD_X, FIELD_PAD_Y);
}
pub fn insetRect(at: Rect, pad: Insets): Rect {
    const l = nonnegF32(pad.left);
    const t = nonnegF32(pad.top);
    return Rect.init(at.x + l, at.y + t, nonnegF32(at.w - l - nonnegF32(pad.right)), nonnegF32(at.h - t - nonnegF32(pad.bottom)));
}

pub struct FieldMarkInfo { multiline: bool = false, any: bool = false, placeholder: bool = false }

pub fn fieldMarkInfo(decl: &EncodeDecl, i: usize): FieldMarkInfo {
    const marks = decl.marks.asSlice();
    if (!decl.has_routes || marks.len == 0 || decl.msg.asSlice()[i] != null) return FieldMarkInfo{};
    const target: u32 = i as u32;
    let lo: usize = 0;
    let hi: usize = marks.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (marks[mid].node < target) lo = mid + 1 else hi = mid;
    }
    let info = FieldMarkInfo{};
    let saw_label = false;
    let q = lo;
    while (q < marks.len && marks[q].node == target) : (q += 1) {
        const mk = marks[q];
        if (mk.multiline_field) { info.multiline = true; info.any = true; }
        if (mk.has_field_label && !saw_label) {
            saw_label = true;
            info.any = true;
            info.placeholder = mk.value_len == 0 && (mk.flags & READ_ONLY) == 0;
        }
        if (info.multiline && saw_label) break;
    }
    return info;
}

// --- Clip Interning, Culling & 2-Layer 6-Band Ordering ---

@inline pub fn safeClip(clip: Rect): Rect { return if (finiteRect(clip)) clip else emptyClip(); }

pub fn resolveClipSlot(shown: &EncodeShown, node: usize, raw_ix: u32): Rect {
    const ix: usize = raw_ix as usize;
    if (raw_ix != NO_CLIP && ix < shown.clips.len) return safeClip(shown.clips.asSlice()[ix]);
    if (node < shown.clip.len) return safeClip(shown.clip.asSlice()[node]);
    return emptyClip();
}

@inline pub fn resolveBandClip(raw_ix: u32, cull_clip: Rect): Rect { return if (raw_ix == NO_CLIP) Rect.zero() else cull_clip; }

pub fn internFbClip(fb: *FrameBuffers, clip: Rect, radii: [4]f32): u32 {
    return fb.clip_index.intern(*fb.clips, clipRectRounded(safeClip(clip), radii[0], radii[1], radii[2], radii[3]));
}

fn clipSlotVec(cix: u32): [4]f32 { const f0: f32 = @bitCast(cix); return [f0, 0.0, 0.0, 0.0]; }

fn clipSlotBandVec(cix: u32, band: u32, scale: f32, style: u32, scale_y: f32): [4]f32 {
    const f0: f32 = @bitCast(cix);
    const f1: f32 = @bitCast((band & MAX_DRAW_BAND) | style);
    return [f0, f1, if (scale == 1.0) 0.0 else scale, if (scale_y == scale) 0.0 else scale_y];
}

pub fn applyQuadClip(q: QuadInst, clip: Rect, radii: [4]f32, fb: *FrameBuffers): QuadInst {
    return if (!hasClipRadii(radii) || !(clip.w > 0.0 && clip.h > 0.0)) q else q.withClipIx(internFbClip(fb, clip, radii));
}

pub fn applyImageClip(im: ImageInst, clip: Rect, radii: [4]f32, fb: *FrameBuffers): ImageInst {
    return if (!hasClipRadii(radii) || !(clip.w > 0.0 && clip.h > 0.0)) im else im.withClipIx(internFbClip(fb, clip, radii));
}

fn textRunWithClip(run: TextRun, new_align: u8, new_clip: [4]f32): TextRun {
    return TextRun{
        rect: run.rect, clip: new_clip, byte_off: run.byte_off, byte_len: run.byte_len,
        size_milli: run.size_milli, face: run.face, align_bits: new_align, rgba: run.rgba,
        shift: run.shift, loose: run.loose, fade_y: run.fade_y,
    };
}

fn applyRunClip(run: TextRun, clip: Rect, radii: [4]f32, fb: *FrameBuffers): TextRun {
    if (!hasClipRadii(radii) || !(clip.w > 0.0 && clip.h > 0.0)) return run;
    const cix = internFbClip(fb, clip, radii);
    if ((cix as usize) < MAX_CLIPS) return textRunWithClip(run, run.align_bits | RUN_CLIP_INDEX, clipSlotVec(cix));
    return textRunWithClip(run, run.align_bits, [-1.0, -1.0, 0.0, 0.0]);
}

pub fn applyRunClipAndBand(run: TextRun, clip: Rect, radii: [4]f32, band: u32, fb: *FrameBuffers, scale: f32, style: u32, scale_y: f32): TextRun {
    const clipped = applyRunClip(run, clip, radii, fb);
    const b: u32 = band & MAX_DRAW_BAND;
    const sy: f32 = if (scale_y > 0.0 && isFiniteF32(scale_y)) scale_y else scale;
    if (b == 0 && scale == 1.0 && sy == 1.0 && style == 0) return clipped;
    if ((clipped.align_bits & RUN_CLIP_INDEX) != 0) {
        const cix: u32 = @bitCast(clipped.clip[0]);
        return textRunWithClip(clipped, clipped.align_bits | RUN_BANDED, clipSlotBandVec(cix, b, scale, style, sy));
    }
    if (hasClipRadii(radii) && clip.w > 0.0 && clip.h > 0.0) return clipped;
    const sc = safeClip(clip);
    if (isNoClip(sc)) {
        return textRunWithClip(clipped, clipped.align_bits | RUN_CLIP_INDEX | RUN_BANDED, clipSlotBandVec(NO_CLIP, b, scale, style, sy));
    }
    if (!(sc.w > 0.0 && sc.h > 0.0)) return clipped;
    const cix = internFbClip(fb, sc, [0.0, 0.0, 0.0, 0.0]);
    if ((cix as usize) < MAX_CLIPS) {
        return textRunWithClip(clipped, clipped.align_bits | RUN_CLIP_INDEX | RUN_BANDED, clipSlotBandVec(cix, b, scale, style, sy));
    }
    return clipped;
}

pub fn applyIconClip(ir: IconRun, clip: Rect, radii: [4]f32, fb: *FrameBuffers): IconRun {
    if (!hasClipRadii(radii) || !(clip.w > 0.0 && clip.h > 0.0)) return ir;
    const cix = internFbClip(fb, clip, radii);
    if ((cix as usize) < MAX_CLIPS) {
        return IconRun{ rect: ir.rect, clip: clipSlotVec(cix), byte_off: ir.byte_off, byte_len: ir.byte_len, size_milli: ir.size_milli, kind: ir.kind | ICON_CLIP_INDEX, weight: ir.weight, rgba: ir.rgba };
    }
    return IconRun{ rect: ir.rect, clip: [-1.0, -1.0, 0.0, 0.0], byte_off: ir.byte_off, byte_len: ir.byte_len, size_milli: ir.size_milli, kind: ir.kind, weight: ir.weight, rgba: ir.rgba };
}

@inline pub fn touchesClip(at: Rect, clip: Rect, pad: f32): bool {
    if (!(clip.w > 0.0 && clip.h > 0.0)) return isNoClip(clip);
    if (pad == 0.0 && !(at.w > 0.0 && at.h > 0.0)) return false;
    return at.y - pad < clip.y + clip.h && at.y + at.h + pad > clip.y
        && at.x - pad < clip.x + clip.w && at.x + at.w + pad > clip.x;
}

pub fn quadReach(st: Style, focus: bool): f32 {
    let pad: f32 = if (focus) 1.5 + FOCUS_OUTSET else 1.5;
    const sblur = halfBorderW(st.shadow_blur);
    if (nonnegF32(st.shadow_alpha) > 0.0 && sblur > 0.0) {
        const dy = absF32(halfSigned(st.shadow_dy));
        const sblur_h: f16 = @floatCast(sblur);
        const sblur_q: f32 = @floatCast(sblur_h);
        const dy_h: f16 = @floatCast(dy);
        const dy_q: f32 = @floatCast(dy_h);
        const shadow = maxF32(sblur, sblur_q) * 2.5 + maxF32(dy, dy_q) + 2.0;
        if (shadow > pad) pad = shadow;
    }
    return pad + nonnegF32(st.border_w);
}

pub struct BandBox { x0: f32 = 0.0, y0: f32 = 0.0, x1: f32 = 0.0, y1: f32 = 0.0, max_rank: u8 = 0 }

pub struct LayerBand {
    band: u32 = 0, count: u32 = 0, reserved: u32 = 0, boxes: [16]BandBox = [BandBox{}; 16],

    fn place(*_, rank: u8, x0: f32, y0: f32, x1: f32, y1: f32): u32 {
        const cap: u32 = if (_.reserved < MAX_DRAW_BAND) MAX_DRAW_BAND - _.reserved else 0;
        if (!(x1 > x0 && y1 > y0) || _.band >= cap) return _.band;
        const n: usize = _.count as usize;
        let clash = false;
        let k: usize = 0;
        while (k < n) : (k += 1) {
            const b = _.boxes[k];
            if (b.max_rank > rank && x0 < b.x1 && x1 > b.x0 && y0 < b.y1 && y1 > b.y0) { clash = true; break; }
        }
        if (clash) {
            _.band += 1;
            _.count = 0;
            if (_.band >= cap) return _.band;
        }
        if (rank > 0) {
            const cur: usize = _.count as usize;
            if (cur < BAND_BOX_CAP) {
                _.boxes[cur] = BandBox{ x0: x0, y0: y0, x1: x1, y1: y1, max_rank: rank };
                _.count += 1;
            } else {
                let best: usize = 0;
                let best_add: f64 = 0.0;
                let has_best = false;
                k = 0;
                while (k < BAND_BOX_CAP) : (k += 1) {
                    const b = _.boxes[k];
                    if (x0 >= b.x0 && y0 >= b.y0 && x1 <= b.x1 && y1 <= b.y1) {
                        if (rank > b.max_rank) _.boxes[k].max_rank = rank;
                        return _.band;
                    }
                    const ux0: f64 = minF32(x0, b.x0) as f64;
                    const uy0: f64 = minF32(y0, b.y0) as f64;
                    const ux1: f64 = maxF32(x1, b.x1) as f64;
                    const uy1: f64 = maxF32(y1, b.y1) as f64;
                    const add = (ux1 - ux0) * (uy1 - uy0) - ((b.x1 as f64) - (b.x0 as f64)) * ((b.y1 as f64) - (b.y0 as f64));
                    if (!has_best || add < best_add) { best = k; best_add = add; has_best = true; }
                }
                const m = _.boxes[best];
                _.boxes[best] = BandBox{
                    x0: minF32(x0, m.x0), y0: minF32(y0, m.y0), x1: maxF32(x1, m.x1), y1: maxF32(y1, m.y1),
                    max_rank: if (rank > m.max_rank) rank else m.max_rank,
                };
            }
        }
        return _.band;
    }
}

pub struct DrawBands {
    card_open: usize = MAX_CARDS, rotation_first: u32 = 0, rotation_run: usize = 0,
    base: LayerBand = LayerBand{}, ov: LayerBand = LayerBand{},
    img_cur: usize = 0, icon_cur: usize = 0, ghost_icon_cur: usize = 0,
    tri_cur: usize = 0, ov_tri_start: usize = 0, ov_tri_cur: usize = 0, saw_ov_tri: bool = false, tris_mixed: bool = false,
    stroke_cur: usize = 0, ov_stroke_start: usize = 0, ov_stroke_cur: usize = 0, saw_ov_stroke: bool = false, strokes_mixed: bool = false,
    clip_n: usize = 0, focus_end: usize = 0, focus_fade_end: usize = 0, mark_cur: usize = 0,
}

pub struct CardBand { overlay: bool = false, first: u8 = 0, last: u8 = 0, alpha: f32 = 1.0 }

pub struct BandTrace {
    active: bool = false,
    quad_band: ManagedVec<u8>, text_band: ManagedVec<u8>, img_band: ManagedVec<u8>,
    icon_band: ManagedVec<u8>, paint_band: ManagedVec<u8>, text_vis: ManagedVec<Rect>,
    text_muted: ManagedVec<bool>, cards: [4]CardBand = [CardBand{}, CardBand{}, CardBand{}, CardBand{}], card_len: u8 = 0,

    static fn off(alloc: std.mem.Allocator): BandTrace {
        return BandTrace{
            quad_band: ManagedVec<u8>.init(alloc), text_band: ManagedVec<u8>.init(alloc),
            img_band: ManagedVec<u8>.init(alloc), icon_band: ManagedVec<u8>.init(alloc),
            paint_band: ManagedVec<u8>.init(alloc), text_vis: ManagedVec<Rect>.init(alloc),
            text_muted: ManagedVec<bool>.init(alloc),
        };
    }

    static fn initActive(alloc: std.mem.Allocator, nodes: usize, images: usize, icons: usize, paints: usize): BandTrace ! RaiiColError {
        let t = BandTrace.off(alloc);
        t.active = true;
        t.quad_band.reserve(nodes)?; t.text_band.reserve(nodes)?; t.text_vis.reserve(nodes)?; t.text_muted.reserve(nodes)?;
        let i: usize = 0;
        while (i < nodes) : (i += 1) {
            t.quad_band.appendAssumeCapacity(0); t.text_band.appendAssumeCapacity(0);
            t.text_vis.appendAssumeCapacity(Rect.zero()); t.text_muted.appendAssumeCapacity(false);
        }
        t.img_band.reserve(images)?;
        i = 0; while (i < images) : (i += 1) { t.img_band.appendAssumeCapacity(0); }
        t.icon_band.reserve(icons)?;
        i = 0; while (i < icons) : (i += 1) { t.icon_band.appendAssumeCapacity(0); }
        t.paint_band.reserve(paints)?;
        i = 0; while (i < paints) : (i += 1) { t.paint_band.appendAssumeCapacity(0); }
        return t;
    }

    fn deinit(*_) {
        _.quad_band.deinit(); _.text_band.deinit(); _.img_band.deinit();
        _.icon_band.deinit(); _.paint_band.deinit(); _.text_vis.deinit(); _.text_muted.deinit();
    }
    ~init() { _.deinit(); }
}

pub fn quadBandAt(quads: []const QuadInst, q0: usize, fallback: u32): u8 {
    return if (quads.len > q0) (((quads[q0].flags & QUAD_DRAW_BAND_MASK) >> QUAD_DRAW_BAND_SHIFT) & 0xFF) as u8 else (fallback & 0xFF) as u8;
}
pub fn traceQuad(t: *BandTrace, i: usize, band: u32) {
    if (!t.active || i >= t.quad_band.len) return;
    let s = t.quad_band.asMutSlice(); s[i] = (band & 0xFF) as u8;
}
pub fn traceQuadFrom(t: *BandTrace, i: usize, quads: []const QuadInst, q0: usize, fallback: u32) {
    if (!t.active || i >= t.quad_band.len) return;
    let s = t.quad_band.asMutSlice(); s[i] = quadBandAt(quads, q0, fallback);
}
pub fn tracePaintFrom(t: *BandTrace, pi: usize, quads: []const QuadInst, q0: usize, fallback: u32) {
    if (!t.active || pi >= t.paint_band.len) return;
    let s = t.paint_band.asMutSlice(); s[pi] = quadBandAt(quads, q0, fallback);
}
pub fn traceText(t: *BandTrace, i: usize, band: u32, vis: Rect, muted: bool) {
    if (!t.active || i >= t.text_band.len) return;
    let tb = t.text_band.asMutSlice(); let tv = t.text_vis.asMutSlice(); let tm = t.text_muted.asMutSlice();
    tb[i] = (band & 0xFF) as u8; tv[i] = vis; tm[i] = muted;
}
pub fn traceImg(t: *BandTrace, idx: usize, band: u32) {
    if (!t.active || idx >= t.img_band.len) return;
    let s = t.img_band.asMutSlice(); s[idx] = (band & 0xFF) as u8;
}
pub fn traceIconFrom(t: *BandTrace, idx: usize, icons: []const IconRun, ic0: usize, fallback: u32) {
    if (!t.active || idx >= t.icon_band.len) return;
    let s = t.icon_band.asMutSlice();
    if (icons.len > ic0) {
        const ir = icons[ic0];
        s[idx] = ((ir.kind & ICON_BAND_LO_MASK) >> ICON_BAND_LO_SHIFT) | (ir.weight & ICON_BAND_HI_MASK);
    } else { s[idx] = (fallback & 0xFF) as u8; }
}
pub fn traceCard(t: *BandTrace, overlay: bool, first: u32, last: u32, alpha: f32) {
    if (!t.active || !(alpha < 1.0)) return;
    const ix: usize = t.card_len as usize;
    if (ix < MAX_CARDS) { t.cards[ix] = CardBand{ overlay: overlay, first: first as u8, last: last as u8, alpha: alpha }; t.card_len = (ix + 1) as u8; }
}

pub fn clipAabb(x0: f32, y0: f32, x1: f32, y1: f32, clip: Rect): Aabb {
    if (!isFiniteF32(x0) || !isFiniteF32(y0) || !isFiniteF32(x1) || !isFiniteF32(y1) || !(x1 > x0 && y1 > y0)) return Aabb{};
    if (isNoClip(clip)) return Aabb{ x0: x0, y0: y0, x1: x1, y1: y1 };
    if (!finiteRect(clip) || !(clip.w > 0.0 && clip.h > 0.0)) return Aabb{};
    const cx0 = maxF32(x0, clip.x); const cy0 = maxF32(y0, clip.y);
    const cx1 = minF32(x1, clip.right()); const cy1 = minF32(y1, clip.bottom());
    return if (!isFiniteF32(cx1) || !isFiniteF32(cy1) || !(cx1 > cx0 && cy1 > cy0)) Aabb{} else Aabb{ x0: cx0, y0: cy0, x1: cx1, y1: cy1 };
}

@inline pub fn bandCurrent(bands: &DrawBands, overlay: bool): u32 { return if (overlay) bands.ov.band else bands.base.band; }
pub fn bandPlaceAabb(bands: *DrawBands, overlay: bool, rank: u8, x0: f32, y0: f32, x1: f32, y1: f32, clip: Rect): u32 {
    const c = clipAabb(x0, y0, x1, y1, clip);
    return if (overlay) bands.ov.place(rank, c.x0, c.y0, c.x1, c.y1) else bands.base.place(rank, c.x0, c.y0, c.x1, c.y1);
}
pub fn bandPlaceRect(bands: *DrawBands, overlay: bool, rank: u8, r: Rect, clip: Rect): u32 {
    return bandPlaceAabb(bands, overlay, rank, r.x, r.y, r.right(), r.bottom(), clip);
}
pub fn quadBandFlags(bands: *DrawBands, overlay: bool, r: Rect, clip: Rect, advance: bool): u32 {
    return quadFlagsForBand(if (advance) bandPlaceRect(bands, overlay, RANK_QUAD, r, clip) else bandCurrent(bands, overlay), overlay);
}

// --- Primitive Emitters (Surface, PaintRect, PaintTextAt, Image, Icon, Stroke, Tri) ---

pub fn sanitizeGroupAlpha(a: f32): f32 { return if (a >= 0.0 && a <= 1.0) a else 1.0; }

pub struct GhostTextCtx {
    can_splice: bool = false, base: u32 = 0, bytes_from: u32 = 0, bytes_len: usize = 0,
    exiting_from: usize = 0, invalid_images: []const u64 = [], invalid_img_overflow: u64 = 0,
}

pub fn ghostImageStale(image: ImageId, stamp: u64, invalid_images: []const u64, invalid_overflow: u64): bool {
    if (image.isNone() || image.isExternal()) return true;
    const idx: usize = (image.raw - 1) as usize;
    return stamp <= (if (idx < invalid_images.len) invalid_images[idx] else invalid_overflow);
}

pub fn ghostByteSpanOk(gctx: GhostTextCtx, off: u32, len: u32): bool {
    if (!gctx.can_splice || len == 0 || off < gctx.bytes_from) return false;
    const rel: usize = (off - gctx.bytes_from) as usize;
    return rel <= gctx.bytes_len && (len as usize) <= gctx.bytes_len - rel;
}

pub fn surfaceReach(st: Style, at: Rect, alpha: f32, focus_on: bool, body_present: bool): Rect {
    let reach = if (focus_on) at.inset(-FOCUS_OUTSET) else at;
    if (body_present && !st.vibrancy && (st.gradient != null || !isGlassStyle(st)) && hasVisibleShadow(st, alpha)) {
        const sblur_raw = halfBorderW(st.shadow_blur);
        const sblur_h: f16 = @floatCast(sblur_raw);
        const sblur_q: f32 = @floatCast(sblur_h);
        const dy = halfSigned(st.shadow_dy);
        const dy_h: f16 = @floatCast(dy);
        const dy_q: f32 = @floatCast(dy_h);
        const sblur = maxF32(sblur_raw, sblur_q) * 2.5 + 2.0;
        const rx0 = minF32(reach.x, at.x - sblur);
        const ry0 = minF32(reach.y, at.y + minF32(0.0, minF32(dy, dy_q)) - sblur);
        const rw = maxF32(reach.right(), at.right() + sblur) - rx0;
        const rh = maxF32(reach.bottom(), at.bottom() + maxF32(0.0, maxF32(dy, dy_q)) + sblur) - ry0;
        if (isFiniteF32(rx0) && isFiniteF32(ry0) && isFiniteF32(rw) && isFiniteF32(rh)
            && isFiniteF32(rx0 + rw) && isFiniteF32(ry0 + rh) && rw > 0.0 && rh > 0.0) {
            reach = Rect.init(rx0, ry0, rw, rh);
        }
    }
    return reach;
}

pub fn emitSurface(
    shown: &EncodeShown, theme: ThemeKind, i: usize, is_btn: bool, keep_clear: bool,
    at: Rect, clip: Rect, clip_r: [4]f32, alpha: f32, bands: *DrawBands, fb: *FrameBuffers, state: u8,
): bool {
    if (!(at.w > 0.0 && at.h > 0.0)) return false;
    const st = shown.style.asSlice()[i];
    const focus = (shown.focus_anchor as usize) == i && !shown.focus_state_layer;
    if (!touchesClip(at, clip, quadReach(st, focus))) return false;
    const clear = Color.clear();
    const overlay = st.overlay;
    const frost: f32 = if (overlay) st.frost * alpha else 0.0;
    const is_glass = isGlassStyle(st);
    const vibrancy = st.vibrancy;
    const border_w = nonnegF32(st.border_w);
    const shadow_alpha = clamp01(nonnegF32(st.shadow_alpha));
    let has_body = true;
    let fill = clear;
    if (!vibrancy && st.gradient == null) {
        fill = resolveQuadFill(st, is_btn, state, theme);
        if (!(frost > 0.0) && !keep_clear && !is_glass && !(fill.a > 0.0) && !(border_w > 0.0) && !(shadow_alpha > 0.0)) {
            has_body = false;
            if (!focus) return false;
        }
    }
    const rc = resolveCorners(st, at);
    const eff_r = rc.radii;
    const eff_radius = eff_r[0];
    const asym = st.radii != null;
    const reach = surfaceReach(st, at, alpha, focus, has_body);
    const flags: u32 = (if (rc.squircle) QUAD_SQUIRCLE else 0) | quadBandFlags(bands, overlay, reach, clip, alpha > 0.0);
    if (focus) {
        const inset = FOCUS_OUTSET;
        const fq = quad(at.inset(-inset), clip, QUAD_RECT, flags, eff_radius + inset, 1.5, clear, Theme.forKind(theme).text.withAlpha(0.80), 0.0, 0.0, 0.0, alpha);
        const fq2 = if (asym) fq.withRadii(eff_r[0] + inset, eff_r[1] + inset, eff_r[2] + inset, eff_r[3] + inset) else fq;
        fb.quads.push(applyQuadClip(fq2, clip, clip_r, fb)) catch {};
    }
    if (!has_body) return false;
    if (!vibrancy && (frost > 0.0 || is_glass)) fb.glass_layers |= if (overlay) 2 else 1;
    if (vibrancy) {
        const q = quad(at, clip, QUAD_VIBRANCY, flags, eff_radius, 0.0, clear, clear, 0.0, 0.0, 0.0, alpha);
        fb.quads.push(applyQuadClip(if (asym) q.withRadii(eff_r[0], eff_r[1], eff_r[2], eff_r[3]) else q, clip, clip_r, fb)) catch {};
    } else if (g := st.gradient) {
        const gb = gradientBorder(st, state);
        const q = gradientQuad(at, clip, flags, eff_radius, g.start_color, g.end_color, g.vertical, if (gb != null) 0.0 else border_w, if (gb != null) 0.0 else g.rim_alpha, alpha);
        const q2 = if (asym) q.withRadii(eff_r[0], eff_r[1], eff_r[2], eff_r[3]) else q;
        const q3 = if (frost > 0.0) frosted(q2, frost) else q2;
        if (hasVisibleShadow(st, alpha)) {
            const sq = quad(at, clip, QUAD_RECT, flags, eff_radius, 0.0, clear, clear, st.shadow_blur, st.shadow_dy, shadow_alpha, alpha);
            fb.quads.push(applyQuadClip(if (asym) sq.withRadii(eff_r[0], eff_r[1], eff_r[2], eff_r[3]) else sq, clip, clip_r, fb)) catch {};
        }
        fb.quads.push(applyQuadClip(q3, clip, clip_r, fb)) catch {};
        if (bc := gb) {
            const bq = quad(at, clip, QUAD_RECT, flags, eff_radius, border_w, clear, bc, 0.0, 0.0, 0.0, alpha);
            fb.quads.push(applyQuadClip(if (asym) bq.withRadii(eff_r[0], eff_r[1], eff_r[2], eff_r[3]) else bq, clip, clip_r, fb)) catch {};
        }
    } else {
        const state_border = resolveQuadBorder(st, state);
        let b_col = if (border_w > 0.0) Theme.forKind(theme).border else clear;
        if (bc := state_border) b_col = bc;
        let q = quad(at, clip, QUAD_RECT, flags, eff_radius, border_w, fill, b_col, st.shadow_blur, st.shadow_dy, shadow_alpha, alpha);
        if (is_glass) {
            const kind: u32 = if (st.glass == Glass.Pill) QUAD_GLASS_PILL else QUAD_GLASS;
            const rim_ink: Color = if (state_border != null || border_w > 0.0) b_col else Color.srgb(255, 255, 255, 0.06);
            let rim = if (border_w > 0.0) GlassRim{ width: border_w } else GlassRim{};
            if (r := st.glass_rim) rim = r;
            q = glassQuad(at, clip, kind, flags, eff_radius, fill, rim_ink, rim, alpha);
        }
        const q2 = if (asym) q.withRadii(eff_r[0], eff_r[1], eff_r[2], eff_r[3]) else q;
        fb.quads.push(applyQuadClip(if (frost > 0.0) frosted(q2, frost) else q2, clip, clip_r, fb)) catch {};
    }
    return true;
}

pub fn emitPaintRect(p: PaintRect, i: usize, s: &EncodeShown, own_clip: bool, bands: *DrawBands, fb: *FrameBuffers) {
    const bp = p.normalizedBorder();
    if (!p.emits(bp.width)) return;
    const box_rect = s.presented.asSlice()[i];
    const alpha = s.alpha.asSlice()[i];
    if (!(box_rect.w > 0.0 && box_rect.h > 0.0 && alpha > 0.0 && alpha <= 1.0)) return;
    const node_clip = s.clip.asSlice()[i];
    if (!paintBoundsOk(box_rect) || !paintBoundsOk(node_clip)) return;
    const scale = s.scaleAt(i);
    const rect = resolvePaintRect(p, box_rect, scale, s.scaleYAt(i));
    const base_r = s.clipRadiiAt(i);
    const st = s.style.asSlice()[i];
    let cbox = clipRoundedTo(node_clip, base_r, box_rect, resolveCornerRadii(st, box_rect));
    if (!own_clip) {
        if (st.clip_children) {
            const inner = innerClipBox(st, box_rect);
            cbox = clipRoundedTo(node_clip, base_r, inner.rect, inner.radii);
        } else {
            cbox.rect = node_clip;
            cbox.radii = base_r;
        }
    }
    if (!paintBoundsOk(rect) || !touchesClip(rect, cbox.rect, 1.5)) return;
    const flags = quadBandFlags(bands, st.overlay, rect, cbox.rect, true) | (if (own_clip) QUAD_FIELD_MARK else 0);
    const kind: u32 = if (p.material > 0) QUAD_MATERIAL_BASE + p.material else QUAD_RECT;
    const q = quad(rect, cbox.rect, kind, flags, p.radius * scale, bp.width * scale, p.fill, bp.color, 0.0, 0.0, 0.0, alpha);
    fb.quads.push(applyQuadClip(q, cbox.rect, cbox.radii, fb)) catch {};
}

pub struct OriginPair { x: f32, y: f32 }

pub fn unscaleAnchor(s: &EncodeShown, cur: usize, parent: u32): OriginPair? {
    if (s.scale_origin_overflow) return null;
    let ax = s.style.asSlice()[cur].anchor_x;
    let ay = s.style.asSlice()[cur].anchor_y;
    const n = s.scale_origin_len;
    if (n == 0) return OriginPair{ x: ax, y: ay };
    const cur_u32: u32 = cur as u32;
    let k: usize = 0;
    while (k < n) : (k += 1) {
        const e = s.scale_origins[k];
        if (e.node == cur_u32) {
            switch (e.self_mode) {
                .StyleMode => {},
                .Uniform u => { ax = u.ax; ay = u.ay; },
                .Loose => return null,
            }
        }
        if (parent != NO_NODE && e.node == parent && e.loose_children) return null;
    }
    return OriginPair{ x: ax, y: ay };
}

pub fn unscaledOrigin(decl: &EncodeDecl, shown: &EncodeShown, i: usize): OriginPair? {
    const parents = decl.parent.asSlice();
    if (i >= parents.len) return null;
    const zoom = shown.scaleAt(i);
    if (zoom == 1.0 || !(zoom > 0.0) || !isFiniteF32(zoom) || shown.scaleYAt(i) != zoom) return null;
    let cur = i;
    let rx = shown.presented.asSlice()[i].x;
    let ry = shown.presented.asSlice()[i].y;
    let steps: usize = 0;
    while (steps < 64) : (steps += 1) {
        const cs = shown.scaleAt(cur);
        if (shown.scaleYAt(cur) != cs) return null;
        const p = parents[cur];
        if (p != NO_NODE && (p as usize) >= parents.len) return null;
        const anc = unscaleAnchor(shown, cur, p) ?? return null;
        const ps: f32 = if (p == NO_NODE) 1.0 else shown.scaleAt(p as usize);
        if (cs != ps) {
            if (!(ps > 0.0) || !isFiniteF32(ps) || !(cs > 0.0) || !isFiniteF32(cs)) return null;
            const local = cs / ps;
            if (!(local > 0.0) || !isFiniteF32(local)) return null;
            const cp = shown.presented.asSlice()[cur];
            const pre_x = cp.x - (cp.w / local) * (1.0 - local) * anc.x;
            const pre_y = cp.y - (cp.h / local) * (1.0 - local) * anc.y;
            rx = pre_x + (rx - cp.x) / local;
            ry = pre_y + (ry - cp.y) / local;
        }
        if (p == NO_NODE) return if (isFiniteF32(rx) && isFiniteF32(ry)) OriginPair{ x: rx, y: ry } else null;
        cur = p as usize;
    }
    return null;
}

pub fn emitPaintTextsAt(
    decl: &EncodeDecl, shown: &EncodeShown, theme: ThemeKind, i: usize,
    start_idx: usize, bands: *DrawBands, fb: *FrameBuffers,
): usize {
    const pts = decl.paint_texts.asSlice();
    let end_idx = start_idx;
    while (end_idx < pts.len && (pts[end_idx].node as usize) == i) : (end_idx += 1) {}
    if (end_idx == start_idx) return end_idx;
    const box_rect = shown.presented.asSlice()[i];
    const alpha = shown.alpha.asSlice()[i];
    if (!(box_rect.w > 0.0 && box_rect.h > 0.0 && alpha > 0.0 && alpha <= 1.0) || !paintBoundsOk(box_rect)) return end_idx;
    const base_clip = safeClip(shown.clip.asSlice()[i]);
    const base_r = shown.clipRadiiAt(i);
    const st = shown.style.asSlice()[i];
    let run_clip = base_clip;
    let run_r = base_r;
    if (st.clip_children) {
        const inner = innerClipBox(st, box_rect);
        const cb = clipRoundedTo(base_clip, base_r, inner.rect, inner.radii);
        run_clip = cb.rect;
        run_r = cb.radii;
    }
    const overlay = st.overlay;
    const bg_lin = resolveBackdropLinY(decl, shown, theme, i, true);
    const overlay_bit: u8 = if (overlay) 128 else 0;
    const bytes_len = decl.bytes.len;
    const scale = shown.scaleAt(i);
    const scale_y = shown.scaleYAt(i);
    const rest_box: OriginPair? = if (shown.snap_scaled_text_origin && scale != 1.0 && scale == scale_y) unscaledOrigin(decl, shown, i) else null;
    let idx = start_idx;
    while (idx < end_idx) : (idx += 1) {
        const it = pts[idx];
        if (it.byte_len == 0) continue;
        const off: usize = it.byte_off as usize;
        const len: usize = it.byte_len as usize;
        if (off > bytes_len || len > bytes_len - off) continue;
        const a_u8 = alphaU8(it.color_a * alpha);
        if (a_u8 == 0) continue;
        const px = it.pinX();
        const py = it.pinY();
        const local = scaleRectXy(Rect.init(it.x, it.y, it.w, it.h), scale, scale_y);
        let run_tr = local.offset(box_rect.x + px.offset(box_rect.w - local.w), box_rect.y + py.offset(box_rect.h - local.h));
        if (it.scale != 1.0) {
            run_tr.x += run_tr.w * (1.0 - it.scale) * 0.5;
            run_tr.y += run_tr.h * (1.0 - it.scale) * 0.5;
            run_tr.w *= it.scale;
            run_tr.h *= it.scale;
        }
        if (!paintBoundsOk(run_tr)) continue;
        const sx = it.shift_x * scale;
        const sy = it.shift_y * scale_y;
        const shifted_tr = Rect.init(run_tr.x + sx, run_tr.y + sy, run_tr.w, run_tr.h);
        if (!paintBoundsOk(shifted_tr) || !touchesClip(shifted_tr, run_clip, 16.0 * (it.size_pt / 13.0))) continue;
        fb.glyph_layers |= if (overlay) 2 else 1;
        const ab: u8 = (it.text_align & 3) | (if (it.trimCap()) RUN_TRIM_CAP else 0) | (if (it.ink_lin < bg_lin) RUN_ON_LIGHT else RUN_ON_DARK) | overlay_bit;
        let run = textRun(run_tr, run_clip, it.byte_off, it.byte_len, it.size_pt, it.face, ab, it.rgb[0], it.rgb[1], it.rgb[2], a_u8);
        if (scale * it.scale != 1.0 || scale_y * it.scale != 1.0) {
            let snapped = false;
            if (it.scale == 1.0) {
                if (rb := rest_box) {
                    const rest_w = box_rect.w / scale;
                    const rest_h = box_rect.h / scale;
                    if (isFiniteF32(rest_w) && isFiniteF32(rest_h)) {
                        const rest_x = rb.x + it.x + px.offset(rest_w - it.w);
                        const rest_y = rb.y + it.y + py.offset(rest_h - it.h);
                        const dx = run_tr.x - rest_x + sx;
                        const dy = run_tr.y - rest_y + sy;
                        if (isFiniteF32(rest_x) && isFiniteF32(rest_y) && isFiniteF32(dx) && isFiniteF32(dy)) {
                            run.rect = [rest_x, rest_y, run_tr.w, run_tr.h];
                            run = run.shifted(dx, dy, 0.0);
                            snapped = true;
                        }
                    }
                }
            }
            if (!snapped) run = run.shifted(sx, sy, 1.0);
        } else if (it.shift_x != 0.0 || it.shift_y != 0.0) {
            run = run.shifted(sx, sy, 0.0);
        }
        if (it.fade_y != 0.0) run.fade_y = it.fade_y * scale_y;
        const run_band: u32 = if (shifted_tr.w > 0.0 && shifted_tr.h > 0.0) bandPlaceRect(bands, overlay, RANK_GLYPH, shifted_tr, run_clip) else bandCurrent(bands, overlay);
        fb.runs.push(applyRunClipAndBand(run, run_clip, run_r, run_band, fb, scale * it.scale, it.run_style, scale_y * it.scale)) catch {};
    }
    return end_idx;
}

pub fn pushShiftedStrokes(src: []const StrokeInst, rec: CanvasRec, shown: &EncodeShown, bands: *DrawBands, dst: *ManagedVec<StrokeInst>) {
    const node: usize = rec.node as usize;
    if (node >= shown.presented.len) return;
    const at = shown.presented.asSlice()[node];
    let i: usize = rec.start_idx as usize;
    const lim: usize = rec.end_idx as usize;
    while (i < lim && i < src.len) : (i += 1) {
        const stroke = src[i];
        const raw_ix = strokeClipIx(stroke);
        const clip = resolveClipSlot(shown, node, raw_ix);
        if (strokeInClip(stroke, at.x, at.y, clip)) {
            const is_ov = strokeIsOverlay(stroke);
            const band: u32 = if (raw_ix == NO_CLIP || (raw_ix as usize) < bands.clip_n) blk: {
                const b = strokeBounds(stroke, at.x, at.y);
                break :blk bandPlaceAabb(bands, is_ov, RANK_STROKE, b.x0, b.y0, b.x1, b.y1, resolveBandClip(raw_ix, clip));
            } else bandCurrent(bands, is_ov);
            if (is_ov) bands.saw_ov_stroke = true else if (bands.saw_ov_stroke) bands.strokes_mixed = true;
            dst.push(strokeShifted(stroke, at.x, at.y).withBand(band)) catch {};
        }
    }
}

fn triNodeAt(shown: &EncodeShown, idx: usize): usize {
    return if (idx < shown.tri_nodes.len) (shown.tri_nodes.asSlice()[idx] as usize) else 0xFFFF_FFFF_FFFF_FFFE;
}

pub fn pushBandedTri(raw: TriInst, node: usize, shown: &EncodeShown, bands: *DrawBands, fb: *FrameBuffers) {
    if (node >= shown.presented.len) return;
    const cix = raw.meta[0];
    if (cix != NO_CLIP && (cix as usize) >= MAX_CLIPS) return;
    const at = shown.presented.asSlice()[node];
    const tclip = resolveClipSlot(shown, node, cix);
    if (!triInClip(raw, at.x, at.y, tclip)) return;
    const t = triShifted(raw, at.x, at.y);
    const is_ov = triIsOverlay(t);
    const band: u32 = if (cix == NO_CLIP || (cix as usize) < bands.clip_n) blk: {
        break :blk bandPlaceAabb(bands, is_ov, RANK_TRI,
            minF32(t.a[0], minF32(t.b[0], t.c[0])), minF32(t.a[1], minF32(t.b[1], t.c[1])),
            maxF32(t.a[0], maxF32(t.b[0], t.c[0])), maxF32(t.a[1], maxF32(t.b[1], t.c[1])),
            resolveBandClip(cix, tclip));
    } else bandCurrent(bands, is_ov);
    if (is_ov) bands.saw_ov_tri = true else if (bands.saw_ov_tri) bands.tris_mixed = true;
    fb.tris.push(t.withBand(band)) catch {};
}

pub fn emitTrisBefore(shown: &EncodeShown, limit_node: usize, bands: *DrawBands, fb: *FrameBuffers) {
    const tris = shown.tris.asSlice();
    while (bands.tri_cur < bands.ov_tri_start) {
        const node = triNodeAt(shown, bands.tri_cur);
        if (node >= limit_node) break;
        const t = tris[bands.tri_cur];
        bands.tri_cur += 1;
        pushBandedTri(t, node, shown, bands, fb);
    }
    while (bands.ov_tri_cur < tris.len) {
        const node = triNodeAt(shown, bands.ov_tri_cur);
        if (node >= limit_node) break;
        const t = tris[bands.ov_tri_cur];
        bands.ov_tri_cur += 1;
        pushBandedTri(t, node, shown, bands, fb);
    }
}

pub fn emitImage(shown: &EncodeShown, node: usize, image: ImageId, bands: *DrawBands, fb: *FrameBuffers): u32? {
    const clip = safeClip(shown.clip.asSlice()[node]);
    const at = shown.presented.asSlice()[node];
    if (!touchesClip(at, clip, 0.0)) return null;
    const alpha = shown.alpha.asSlice()[node];
    const overlay = shown.style.asSlice()[node].overlay;
    const band: u32 = if (at.w > 0.0 && at.h > 0.0 && alpha > 0.0) bandPlaceRect(bands, overlay, RANK_IMAGE, at, clip) else bandCurrent(bands, overlay);
    const flags: u32 = (if (overlay) QUAD_OVERLAY else 0) | (band << 8);
    fb.images.push(applyImageClip(imageInst(at, clip, image, flags, alpha), clip, shown.clipRadiiAt(node), fb)) catch {};
    return band;
}

pub fn emitImagesBefore(decl: &EncodeDecl, shown: &EncodeShown, limit_node: usize, bands: *DrawBands, fb: *FrameBuffers, trace: *BandTrace) {
    const imgs = decl.images.asSlice();
    while (bands.img_cur < imgs.len) {
        const idx = bands.img_cur;
        const im = imgs[idx];
        const node: usize = im.node as usize;
        if (node >= limit_node) break;
        bands.img_cur += 1;
        if (node < shown.presented.len && !im.image.isNone()) {
            if (band := emitImage(shown, node, im.image, bands, fb)) traceImg(trace, idx, band);
        }
    }
}

pub fn emitStrokesBefore(shown: &EncodeShown, limit_node: usize, bands: *DrawBands, fb: *FrameBuffers) {
    const lives = shown.lives.asSlice();
    const live_strokes = shown.live.asSlice();
    while (bands.stroke_cur < bands.ov_stroke_start) {
        const rec = lives[bands.stroke_cur];
        if ((rec.node as usize) >= limit_node) break;
        bands.stroke_cur += 1;
        pushShiftedStrokes(live_strokes, rec, shown, bands, *fb.strokes);
    }
    while (bands.ov_stroke_cur < lives.len) {
        const rec = lives[bands.ov_stroke_cur];
        if ((rec.node as usize) >= limit_node) break;
        bands.ov_stroke_cur += 1;
        pushShiftedStrokes(live_strokes, rec, shown, bands, *fb.strokes);
    }
}

fn iconBandFor(bands: *DrawBands, overlay: bool, at: Rect, clip: Rect, visible: bool): u32 {
    return if (visible && at.w > 0.0 && at.h > 0.0) bandPlaceRect(bands, overlay, RANK_ICON, at, clip) else bandCurrent(bands, overlay);
}

pub fn emitIcon(
    spec: IconSpec, at: Rect, clip: Rect, ic_r: [4]f32, st: Style, state: u8,
    alpha: f32, off: u32, len: u32, theme: ThemeKind, bands: *DrawBands, fb: *FrameBuffers,
) {
    if (spec.kind != IconKind.Prewarm && !touchesClip(at, clip, 0.0)) return;
    if (spec.kind == IconKind.Symbol && (!isFiniteF32(spec.pt_size) || spec.pt_size < 0.0)) return;
    const ov = spec.overlay || st.overlay;
    if (spec.kind != IconKind.Prewarm) fb.glyph_layers |= if (ov) 2 else 1;
    switch (spec.kind) {
        .Prewarm => { fb.icons.push(iconPrewarm(off, len)) catch {}; },
        .Symbol => {
            const base_w: u8 = spec.weight & ICON_WEIGHT_MASK;
            let ir = iconPrewarm(off, len);
            switch (spec.tint) {
                .Native na => { ir = iconSymbol(at, clip, off, len, spec.pt_size, base_w | ICON_MULTICOLOR, ov, 0, 0, 0, alphaU8(na * alpha)); },
                .ColorVal c => { ir = iconSymbol(at, clip, off, len, spec.pt_size, base_w, ov, linearToSrgbU8(c.r), linearToSrgbU8(c.g), linearToSrgbU8(c.b), alphaU8(c.a * alpha)); },
                .StyleInk => {
                    const rgba = resolveInkRgbaState(st, state, theme, alpha);
                    ir = iconSymbol(at, clip, off, len, spec.pt_size, base_w, ov, rgba[0], rgba[1], rgba[2], rgba[3]);
                },
            }
            const band = iconBandFor(bands, ov, at, clip, ir.rgba[3] > 0);
            fb.icons.push(applyIconClip(ir, clip, ic_r, fb).withBand(band)) catch {};
        },
        .File => {
            const ir = iconFile(at, clip, off, len, ov, tintAlphaU8(spec.tint, alpha));
            const band = iconBandFor(bands, ov, at, clip, ir.rgba[3] > 0);
            fb.icons.push(applyIconClip(ir, clip, ic_r, fb).withBand(band)) catch {};
        },
        .Emoji => {
            const ir = iconEmoji(at, clip, off, len, ov, tintAlphaU8(spec.tint, alpha));
            const band = iconBandFor(bands, ov, at, clip, ir.rgba[3] > 0);
            fb.icons.push(applyIconClip(ir, clip, ic_r, fb).withBand(band)) catch {};
        },
    }
}

pub fn emitIconsBefore(
    decl: &EncodeDecl, shown: &EncodeShown, theme: ThemeKind, gctx: GhostTextCtx,
    limit_node: usize, bands: *DrawBands, fb: *FrameBuffers, trace: *BandTrace,
) {
    const n = decl.nodeCount();
    const pn = shown.presented.len;
    const icons = decl.icons.asSlice();
    while (bands.icon_cur < icons.len) {
        const idx = bands.icon_cur;
        const ic = icons[idx];
        const node: usize = ic.node as usize;
        if (node >= limit_node) break;
        bands.icon_cur += 1;
        if (node < pn && node < n && decl.text_len.asSlice()[node] > 0) {
            const ic0 = fb.icons.len;
            emitIcon(ic.spec, shown.presented.asSlice()[node], safeClip(shown.clip.asSlice()[node]), shown.clipRadiiAt(node),
                shown.style.asSlice()[node], paintState(shown.state.asSlice()[node], shown.focus_visible),
                shown.alpha.asSlice()[node], decl.text_at.asSlice()[node], decl.text_len.asSlice()[node], theme, bands, fb);
            traceIconFrom(trace, idx, fb.icons.asSlice(), ic0, bandCurrent(bands, ic.spec.overlay || shown.style.asSlice()[node].overlay));
        }
    }
    const gi_from: usize = shown.ghost_icons_from as usize;
    const gim_from: usize = shown.ghost_images_from as usize;
    const has_ghost_icon = gctx.can_splice && gi_from < shown.fade_icons.len;
    const has_ghost_img = gim_from < shown.fade_images.len;
    if (!has_ghost_icon && !has_ghost_img) return;
    if (shown.ghost_payload.len > 0) {
        const gp = shown.ghost_payload.asSlice();
        while (bands.ghost_icon_cur < gp.len) {
            const slot = bands.ghost_icon_cur;
            const node = gctx.exiting_from + slot;
            if (node >= limit_node) break;
            bands.ghost_icon_cur += 1;
            if (node < n || node >= pn || node >= shown.kind.len) continue;
            const p = gp[slot];
            if (p == NO_NODE) continue;
            const k = shown.kind.asSlice()[node];
            if (isSpacerKind(k) && has_ghost_img) {
                const pi: usize = p as usize;
                if (pi < gim_from || pi >= shown.fade_images.len) continue;
                const im = shown.fade_images.asSlice()[pi];
                if ((im.node as usize) != node || ghostImageStale(im.image, im.stamp, gctx.invalid_images, gctx.invalid_img_overflow)) continue;
                const before = fb.images.len;
                if (emitImage(shown, node, im.image, bands, fb) != null) {
                    if (fb.ghost_images_from == fb.ghost_images_end) fb.ghost_images_from = before;
                    fb.ghost_images_end = fb.images.len;
                }
            } else if (isIconKind(k) && has_ghost_icon) {
                const pi: usize = p as usize;
                if (pi < gi_from || pi >= shown.fade_icons.len) continue;
                const ic = shown.fade_icons.asSlice()[pi];
                if ((ic.node as usize) != node || ic.spec.kind == IconKind.Prewarm || !ghostByteSpanOk(gctx, ic.byte_off, ic.byte_len)) continue;
                emitIcon(ic.spec, shown.presented.asSlice()[node], safeClip(shown.clip.asSlice()[node]), shown.clipRadiiAt(node),
                    shown.style.asSlice()[node], 0, shown.alpha.asSlice()[node], gctx.base + (ic.byte_off - gctx.bytes_from), ic.byte_len, theme, bands, fb);
            }
        }
    } else if (has_ghost_icon) {
        const fi = shown.fade_icons.asSlice();
        while (bands.ghost_icon_cur < fi.len) {
            const ic = fi[bands.ghost_icon_cur];
            if (ic.node == NO_NODE) { bands.ghost_icon_cur += 1; continue; }
            const node: usize = ic.node as usize;
            if (node >= limit_node) break;
            bands.ghost_icon_cur += 1;
            if (ic.spec.kind == IconKind.Prewarm || node < n || node >= pn || !ghostByteSpanOk(gctx, ic.byte_off, ic.byte_len)) continue;
            emitIcon(ic.spec, shown.presented.asSlice()[node], safeClip(shown.clip.asSlice()[node]), shown.clipRadiiAt(node),
                shown.style.asSlice()[node], 0, shown.alpha.asSlice()[node], gctx.base + (ic.byte_off - gctx.bytes_from), ic.byte_len, theme, bands, fb);
        }
    }
}

pub fn emitSidecarsBefore(
    decl: &EncodeDecl, shown: &EncodeShown, theme: ThemeKind, gctx: GhostTextCtx,
    limit_node: usize, bands: *DrawBands, fb: *FrameBuffers, trace: *BandTrace,
) {
    const has_ghost_icon = gctx.can_splice && (shown.ghost_icons_from as usize) < shown.fade_icons.len;
    const has_ghost_img = (shown.ghost_images_from as usize) < shown.fade_images.len;
    const use_payload = (has_ghost_icon || has_ghost_img) && shown.ghost_payload.len > 0;
    while (true) {
        let next = limit_node;
        if (bands.img_cur < decl.images.len) { const nd: usize = decl.images.asSlice()[bands.img_cur].node as usize; if (nd < next) next = nd; }
        if (bands.icon_cur < decl.icons.len) { const nd: usize = decl.icons.asSlice()[bands.icon_cur].node as usize; if (nd < next) next = nd; }
        if (use_payload) {
            if (bands.ghost_icon_cur < shown.ghost_payload.len) { const nd = gctx.exiting_from + bands.ghost_icon_cur; if (nd < next) next = nd; }
        } else if (has_ghost_icon) {
            while (bands.ghost_icon_cur < shown.fade_icons.len && shown.fade_icons.asSlice()[bands.ghost_icon_cur].node == NO_NODE) { bands.ghost_icon_cur += 1; }
            if (bands.ghost_icon_cur < shown.fade_icons.len) { const nd: usize = shown.fade_icons.asSlice()[bands.ghost_icon_cur].node as usize; if (nd < next) next = nd; }
        }
        if (bands.stroke_cur < bands.ov_stroke_start) { const nd: usize = shown.lives.asSlice()[bands.stroke_cur].node as usize; if (nd < next) next = nd; }
        if (bands.tri_cur < bands.ov_tri_start) { const nd = triNodeAt(shown, bands.tri_cur); if (nd < next) next = nd; }
        if (bands.ov_tri_cur < shown.tris.len) { const nd = triNodeAt(shown, bands.ov_tri_cur); if (nd < next) next = nd; }
        if (bands.ov_stroke_cur < shown.lives.len) { const nd: usize = shown.lives.asSlice()[bands.ov_stroke_cur].node as usize; if (nd < next) next = nd; }
        if (next >= limit_node) break;
        const step = next + 1;
        emitTrisBefore(shown, step, bands, fb);
        emitImagesBefore(decl, shown, step, bands, fb, trace);
        emitStrokesBefore(shown, step, bands, fb);
        emitIconsBefore(decl, shown, theme, gctx, step, bands, fb, trace);
    }
}
