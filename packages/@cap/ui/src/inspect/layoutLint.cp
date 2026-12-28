// Origin: Ported from _ref/blood/pkg/ui/inspect/layout_lint.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Configurable, app-agnostic layout caliper linter over a stepped `HeadlessScene<Msg>` composing
// `encodeGpu`/`encodeGpuBands` and `auditFramePanes`: pill padding symmetry, row alignment drift,
// text/canvas overflow, clip slicing, hit-target size, sibling overlap, duplicate keys, squircle
// clip detection, concentric radius, redundant overdraw, focus-in-hidden-fade, WCAG 2.1 contrast
// (analytical + pixel corner sampling + Bezier stroke / triangle occlusion), and layout invariance.

import std from "std";
import { ManagedVec, OwnedStr, RaiiColError } from "cap:col";
import {
    CAP_DASH, CAP_ROUND, Color, CornerShape, FrameBuffers, Id, MAX_CLIPS, MAX_MATERIALS, NO_CLIP,
    NO_NODE, QUAD_CLIP_INDEX, QUAD_DRAW_BAND_MASK, QUAD_DRAW_BAND_SHIFT, QUAD_FIELD_MARK,
    QUAD_FROST, QUAD_GRADIENT, QUAD_OVERLAY, QUAD_RECT, RUN_WRAP_HEIGHT_RATIO, Rect, STROKE_ARC,
    STROKE_BAND_MASK, STROKE_BAND_SHIFT, StrokeInst, TRI_BAND_MASK, TRI_BAND_SHIFT, TextAlign,
    TextTrim, Theme, ThemeKind, absF32, clamp01, clipTo, finiteRect, isFiniteF32, isNoClip,
    maxF32, minF32, nonnegF32, srgbU8ToLinearF32,
} from "../gpu/abi.cp";
import {
    BandTrace, EncodeDecl, EncodeShown, NodeKind, PaintRect, RANK_IMAGE, RANK_QUAD, RANK_STROKE,
    RANK_TRI, buttonTextRectIn, clipAabb, decodeRotCardMarker, editorTextRectIn, encodeGpu,
    encodeGpuBands, ensureFrameBuffersFor, halfBorderW, innerClipBox, insetRect, isGlassStyle,
    linY, paintBoundsOk, paintState, resolveCornerRadii, resolveCorners, resolveInkColor,
    resolvePaintRect, resolveQuadFill, safeClip, strokeBounds, strokeIsOverlay, touchesClip,
    triIsOverlay,
} from "../gpu/index.cp";
import { IconKind, IconTint, Insets, Sizing, Style } from "../style.cp";
import { FieldBinding } from "../view/events.cp";
import {
    CTX_STROKES, CTX_TRIS, DISABLED, SELECTABLE, ViewDecl, isViewMultilineField,
} from "../view/node.cp";
import { HeadlessScene, ViewLaid } from "../host/fakeShell.cp";
import {
    AuditConfig, AuditItem, AuditKind, AuditReport, PixelGrid, ResolvedTri, RgbSample,
    auditFrame, contrastRatioLinear, pointInAabb, rectIntersect, sampleBgCorners, strokeAlphaAt,
    triAlphaAt,
} from "./audit.cp";

export { PixelGrid, contrastRatioLinear };

// --- Layout Rule Taxonomy, Constants & Configuration ---

pub enum LayoutRule {
    PillPadAsymmetry,
    RowAlignmentDrift,
    ContentOverflow,
    ClipSlice,
    ZeroSizeInteractive,
    TinyHitTarget,
    SiblingOverlap,
    DuplicateSiblingKey,
    ViewportRead,
    TextBelow6pt,
    SquircleClip,
    ConcentricRadius,
    RedundantOverdraw,
    FocusInHiddenFade,
    LowContrast,
    HoverLayoutShift,
    CanvasOverflow,
    AuditDefect: AuditKind,

    fn slug(): string {
        switch (_) {
            .PillPadAsymmetry => return "pill_pad_asymmetry",
            .RowAlignmentDrift => return "row_alignment_drift",
            .ContentOverflow => return "content_overflow",
            .ClipSlice => return "clip_slice",
            .ZeroSizeInteractive => return "zero_size_interactive",
            .TinyHitTarget => return "tiny_hit_target",
            .SiblingOverlap => return "sibling_overlap",
            .DuplicateSiblingKey => return "duplicate_sibling_key",
            .ViewportRead => return "viewport_read",
            .TextBelow6pt => return "text_below_6pt",
            .SquircleClip => return "squircle_clip",
            .ConcentricRadius => return "concentric_radius",
            .RedundantOverdraw => return "redundant_overdraw",
            .FocusInHiddenFade => return "focus_in_hidden_fade",
            .LowContrast => return "low_contrast",
            .HoverLayoutShift => return "hover_layout_shift",
            .CanvasOverflow => return "canvas_overflow",
            .AuditDefect k => return k.slug(),
        }
    }

    fn eql(other: LayoutRule): bool {
        return std.mem.eql(u8, _.slug(), other.slug());
    }
}

pub const MIN_TEXT_PT: f32 = 6.0;
pub const RADIUS_SM: f32 = 6.0;
pub const VIEWPORT_READ_DETAIL: string = "View.width()/height()/list() disables synchronous live resize";

pub const LINT_NO_SQUIRCLE_CLIP: u8 = 1;
pub const LINT_CONCENTRIC_RADIUS: u8 = 2;
pub const LINT_REDUNDANT_OVERDRAW: u8 = 4;
pub const LINT_FOCUS_IN_HIDDEN_FADE: u8 = 8;

pub const CONCENTRIC_TOL_PT: f32 = 1.0;
pub const MAX_FULLSCREEN_FILLS: u32 = 1;

pub struct LayoutFinding {
    rule: LayoutRule = LayoutRule.ViewportRead,
    node: u32 = 0,
    other: u32 = 0,
    detail: OwnedStr,
    rect: Rect = Rect{},
    target_rect: Rect = Rect{},
    measured: f32 = 0.0,
    limit: f32 = 0.0,

    static fn init(
        alloc: std.mem.Allocator, rule: LayoutRule, node: u32, other: u32,
        detail: []const u8, rect: Rect, target_rect: Rect, measured: f32, limit: f32,
    ): LayoutFinding ! RaiiColError {
        let det = OwnedStr.init(alloc);
        det.appendSlice(detail)?;
        return LayoutFinding{
            rule: rule, node: node, other: other, detail: move det,
            rect: rect, target_rect: target_rect, measured: measured, limit: limit,
        };
    }

    fn detailSlice(): []const u8 { return _.detail.asSlice(); }
    fn deinit(*_) { _.detail.deinit(); }
    ~init() { _.deinit(); }
}

pub struct LintReport {
    items: ManagedVec<LayoutFinding>,

    static fn init(alloc: std.mem.Allocator): LintReport {
        return LintReport{ items: ManagedVec<LayoutFinding>.init(alloc) };
    }

    fn len(): usize { return _.items.len; }
    fn isEmpty(): bool { return _.items.len == 0; }
    fn asSlice(): []const LayoutFinding { return _.items.asSlice(); }

    fn countRule(rule: LayoutRule): usize {
        let c: usize = 0;
        const s = _.items.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].rule.eql(rule)) c += 1; }
        return c;
    }

    fn clear(*_) {
        let s = _.items.asMutSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { s[i].deinit(); }
        _.items.clearRetainingCapacity();
    }

    fn deinit(*_) { _.clear(); _.items.deinit(); }
    ~init() { _.deinit(); }
}

pub struct LayoutLintConfig {
    viewport: Rect = Rect{},
    theme: ThemeKind = ThemeKind.Dark,
    check_viewport_read: bool = false,
    check_text_below_6pt: bool = false,
    flags: u8 = 0,
    pad_tol_pt: f32 = 3.0,
    min_pill_edge_pt: f32 = 2.0,
    pill_min_pt: f32 = 10.0,
    pill_max_w_pt: f32 = 260.0,
    pill_max_h_pt: f32 = 56.0,
    left_row_min_w_pt: f32 = 180.0,
    inline_row_max_h_pt: f32 = 52.0,
    row_align_tol_pt: f32 = 3.0,
    overflow_tol_pt: f32 = 1.5,
    overlap_area_tol: f32 = 1.0,
    min_hit_pt: f32 = 16.0,

    static fn defaultCfg(): LayoutLintConfig { return LayoutLintConfig{}; }

    static fn strict(): LayoutLintConfig {
        return LayoutLintConfig{
            check_viewport_read: true,
            check_text_below_6pt: true,
            flags: LINT_REDUNDANT_OVERDRAW,
        };
    }
}

pub struct ContrastConfig {
    theme: ThemeKind = ThemeKind.Dark,
    min_text: f32 = 4.5,
    min_ui: f32 = 3.0,
}

pub struct RectSnapshot {
    id: Id = Id{},
    node: u32 = 0,
    rect: Rect = Rect{},
}

// --- Internal Helpers & Inherited Mark Bitmask ---

const LL_DISABLED: u8 = 1;
const LL_DECORATIVE: u8 = 2;
const LL_SELECTABLE: u8 = 4;
const LL_LAYER_BASE: u8 = 8;
const LL_LAYER_OVERLAY: u8 = 16;

fn llPush(
    alloc: std.mem.Allocator, out: *LintReport, rule: LayoutRule,
    node: usize, other: usize, detail: []const u8,
    rect: Rect, target_rect: Rect, measured: f32, limit: f32,
): void ! RaiiColError {
    const f = LayoutFinding.init(alloc, rule, node as u32, other as u32, detail, rect, target_rect, measured, limit)?;
    out.items.push(move f)?;
}

fn llVisibleRect(r: Rect, clip: Rect): Rect {
    return if (isNoClip(clip)) r else clipTo(clip, r);
}

fn llInheritedMarks(alloc: std.mem.Allocator, d: &ViewDecl, n: usize): ManagedVec<u8> ! RaiiColError {
    let flags = ManagedVec<u8>.init(alloc);
    flags.reserve(n)?;
    let i: usize = 0;
    while (i < n) : (i += 1) { flags.appendAssumeCapacity(0); }
    if (n == 0) return flags;
    let fm = flags.asMutSlice();
    const ms = d.marks.asSlice();
    if (ms.len > 0) {
        i = 0;
        while (i < ms.len) : (i += 1) {
            const mk = ms[i];
            const node: usize = mk.node as usize;
            if (node < n) {
                if ((mk.flags & DISABLED) != 0) fm[node] |= LL_DISABLED;
                if (mk.decorative) fm[node] |= LL_DECORATIVE;
                if ((mk.flags & SELECTABLE) != 0) fm[node] |= LL_SELECTABLE;
            }
        }
        const inherited: u8 = LL_DISABLED | LL_DECORATIVE;
        i = 0;
        while (i < n) : (i += 1) {
            const p = d.parent.asSlice()[i];
            if (p != NO_NODE && (p as usize) < i) fm[i] |= fm[p as usize] & inherited;
        }
    }
    const ics = d.icons.asSlice();
    i = 0;
    while (i < ics.len) : (i += 1) {
        const node: usize = ics[i].node as usize;
        if (node < n && ics[i].spec.kind != IconKind.Prewarm && d.text_len.asSlice()[node] > 0) {
            fm[node] |= if (ics[i].spec.overlay) LL_LAYER_OVERLAY else LL_LAYER_BASE;
        }
    }
    const imgs = d.images.asSlice();
    i = 0;
    while (i < imgs.len) : (i += 1) {
        const node: usize = imgs[i].node as usize;
        if (node < n && !imgs[i].image.isNone()) fm[node] |= LL_LAYER_BASE;
    }
    const cvs = d.canvases.asSlice();
    i = 0;
    while (i < cvs.len) : (i += 1) {
        const node: usize = cvs[i].node as usize;
        if (node < n) fm[node] |= if (cvs[i].overlay) LL_LAYER_OVERLAY else LL_LAYER_BASE;
    }
    return flags;
}

fn llIsField(fields: []const FieldBinding, node: usize): bool {
    let i: usize = 0;
    while (i < fields.len) : (i += 1) { if ((fields[i].node as usize) == node) return true; }
    return false;
}

fn llInScrollOrList(d: &ViewDecl, node: usize): bool {
    let p = d.parent.asSlice()[node];
    while (p != NO_NODE) {
        const px: usize = p as usize;
        switch (d.kind.asSlice()[px]) {
            .Scroll, .List => return true,
            else => {},
        }
        p = d.parent.asSlice()[px];
    }
    return false;
}

fn llHasSurface(st: Style, k: NodeKind): bool {
    let ok_kind = false;
    let is_btn = false;
    switch (k) {
        .Row, .Col, .Stack => ok_kind = true,
        .Button => { ok_kind = true; is_btn = true; },
        else => {},
    }
    if (!ok_kind) return false;
    if (st.gradient != null || st.border_w > 0.0 || isGlassStyle(st)) return true;
    if (c := st.bg) return c.a > 0.02;
    return is_btn;
}

fn llIsPill(st: Style, r: Rect): bool {
    if (!finiteRect(r)) return false;
    const mh = nonnegF32(minF32(r.w, r.h) * 0.5);
    if (!(mh > 0.5)) return false;
    const need = minF32(RADIUS_SM, mh);
    const rads = resolveCornerRadii(st, r);
    return rads[0] >= need && rads[1] >= need && rads[2] >= need && rads[3] >= need;
}

struct TextSpanX { x0: f32 = 0.0, tw: f32 = 0.0, inner: Rect = Rect{} }

fn llTextSpanX(d: &ViewDecl, node: usize, r: Rect, pad: Insets, is_btn: bool, cell: bool, line_w: f32, ta: TextAlign): TextSpanX {
    const ir = if (is_btn) (
        if (isViewMultilineField(d, node)) editorTextRectIn(r, pad, cell) else buttonTextRectIn(r, pad, cell)
    ) else insetRect(r, pad);
    const tw = minF32(nonnegF32(line_w), ir.w);
    const x0: f32 = switch (ta) {
        .Left => ir.x,
        .Center => ir.x + (ir.w - tw) * 0.5,
        .Right => ir.x + ir.w - tw,
    };
    return TextSpanX{ x0: x0, tw: tw, inner: ir };
}

fn llParseNodeRef(ref_id: []const u8): usize {
    if (ref_id.len <= 2 || ref_id[0] != 'n' || ref_id[1] != ':') return 0;
    let acc: usize = 0;
    let i: usize = 2;
    while (i < ref_id.len) : (i += 1) {
        const b = ref_id[i];
        if (b < '0' || b > '9') return 0;
        acc = acc * 10 + ((b - '0') as usize);
    }
    return acc;
}

fn llIconLayers(d: &ViewDecl, marks: []const u8, node: usize): u8 {
    switch (d.kind.asSlice()[node]) {
        .Icon, .Spacer => return marks[node] & (LL_LAYER_BASE | LL_LAYER_OVERLAY),
        else => return 0,
    }
}

fn llRectInside(inner: Rect, outer: Rect): bool {
    return inner.w > 0.0 && inner.h > 0.0
        && inner.x >= outer.x && inner.y >= outer.y
        && inner.right() <= outer.right() && inner.bottom() <= outer.bottom();
}

fn llGroupAlphaAt(s: &EncodeShown, node: usize): f32 {
    const nc = s.cardCount();
    let k: usize = 0;
    while (k < nc) : (k += 1) {
        const c = s.card_slots[k];
        if (!c.isStretch() && node >= c.start_row && node < c.end_row) return clamp01(c.group_alpha);
    }
    return 1.0;
}

@inline fn effAlpha(s: &EncodeShown, i: usize): f32 {
    return if (i < s.alpha.len) (s.alpha.asSlice()[i] * llGroupAlphaAt(s, i)) else 0.0;
}

fn llLocalClip(d: &ViewDecl, s: &EncodeShown, node: usize, stop: usize, rect: Rect): Rect {
    if (!finiteRect(rect) || !(rect.w > 0.0 && rect.h > 0.0)) return Rect.zero();
    let cur = rect;
    let p = d.parent.asSlice()[node];
    while (p != NO_NODE) {
        const px: usize = p as usize;
        if (px < stop) break;
        const pst = s.style.asSlice()[px];
        let clips = pst.clip_children;
        switch (d.kind.asSlice()[px]) { .Scroll, .List => clips = true, else => {}, }
        if (clips) {
            const ib = innerClipBox(pst, s.presented.asSlice()[px]);
            cur = clipTo(cur, ib.rect);
            if (!(cur.w > 0.0 && cur.h > 0.0)) return Rect.zero();
        }
        p = d.parent.asSlice()[px];
    }
    return cur;
}

// --- Pill Padding Symmetry Checks (`PillPadAsymmetry`) ---

struct PillSpan {
    x0: f32 = 1.0e9,
    x1: f32 = -1.0e9,
    n_text: usize = 0,
    n_icon: usize = 0,
    first: usize = 0,
    nested: bool = false,
    text_align: TextAlign = TextAlign.Left,
}

fn llAccumPillSpan(
    d: &ViewDecl, l: &ViewLaid, s: &EncodeShown, marks: []const u8,
    start_i: usize, end_i: usize, owner: usize, ornament: bool,
    orn_bounds: Rect, orn_overlay: bool, acc: *PillSpan,
) {
    let clip_until: usize = 0;
    let j = start_i;
    while (j < end_i) {
        const j_end: usize = d.end_idx.asSlice()[j] as usize;
        const next_sub = if (j_end > j) j_end else (j + 1);
        const rj = s.presented.asSlice()[j];
        const kj = d.kind.asSlice()[j];
        const stj = s.style.asSlice()[j];
        let j_clips = stj.clip_children;
        switch (kj) { .Scroll, .List => j_clips = true, else => {}, }
        if (j_clips && next_sub > clip_until) clip_until = next_sub;
        if (!(effAlpha(s, j) > 0.02) || !finiteRect(rj) || !(rj.w > 0.5 && rj.h > 0.5)) { j += 1; continue; }
        const is_surf = llHasSurface(stj, kj);
        let is_txt_kind = false;
        let is_surface_slot = false;
        let is_icon_kind = false;
        switch (kj) {
            .Text => is_txt_kind = true,
            .Surface => is_surface_slot = true,
            .Icon => is_icon_kind = true,
            else => {},
        }
        const is_text = !is_surf && is_txt_kind && d.text_len.asSlice()[j] > 0;
        const icon_layers: u8 = if (!is_surf && !is_text) llIconLayers(d, marks, j) else 0;
        const is_embed = !is_surf && !is_text && !ornament && is_surface_slot;
        const is_icon = icon_layers != 0 || is_embed;
        if (!is_surf && !is_text && !is_icon) { j += 1; continue; }
        if (is_surf && !ornament) { acc.nested = true; return; }
        const ta = stj.text_align ?? d.font.asSlice()[j].text_align;
        const item_r = if (is_text) (
            Rect.init(
                llTextSpanX(d, j, rj, stj.pad, false, l.isCellMedium(), l.line.asSlice()[j], ta).x0,
                rj.y,
                llTextSpanX(d, j, rj, stj.pad, false, l.isCellMedium(), l.line.asSlice()[j], ta).tw,
                rj.h,
            )
        ) else rj;
        if (ornament) {
            const want: u8 = if (orn_overlay) LL_LAYER_OVERLAY else LL_LAYER_BASE;
            const raw_layers: u8 = if (is_icon) icon_layers else LL_LAYER_BASE;
            const eff_layers: u8 = if (stj.overlay) LL_LAYER_OVERLAY else raw_layers;
            if ((eff_layers & want) == 0) { j = if (stj.overlay) next_sub else (j + 1); continue; }
            const cr = if (j < clip_until) llLocalClip(d, s, j, start_i, item_r) else item_r;
            const full_w = !is_icon_kind && cr.w >= orn_bounds.w - 0.5;
            if (!finiteRect(cr) || full_w || !llRectInside(cr, orn_bounds)) {
                j = if (is_surf && !full_w) next_sub else (j + 1);
                continue;
            }
            acc.x0 = minF32(acc.x0, cr.x);
            acc.x1 = maxF32(acc.x1, cr.right());
            j = if (is_surf) next_sub else (j + 1);
            continue;
        }
        acc.x0 = minF32(acc.x0, item_r.x);
        acc.x1 = maxF32(acc.x1, item_r.right());
        if (is_text) {
            if (acc.n_text == 0) acc.text_align = ta;
            acc.n_text += 1;
        } else {
            acc.n_icon += 1;
        }
        if (acc.first == owner) acc.first = j;
        j += 1;
    }
}

fn llStackDecoSpan(d: &ViewDecl, l: &ViewLaid, s: &EncodeShown, marks: []const u8, node: usize, r: Rect, overlay: bool, acc: *PillSpan) {
    const p = d.parent.asSlice()[node];
    if (p == NO_NODE) return;
    const px: usize = p as usize;
    let is_stack_p = false;
    switch (d.kind.asSlice()[px]) { .Stack => is_stack_p = true, else => {}, }
    if (!is_stack_p) return;
    const end: usize = d.end_idx.asSlice()[px] as usize;
    const node_end: usize = d.end_idx.asSlice()[node] as usize;
    let sib = if (node_end > node) node_end else (node + 1);
    while (sib < end) {
        if ((marks[sib] & LL_DECORATIVE) == 0) break;
        const sib_end: usize = d.end_idx.asSlice()[sib] as usize;
        const next_sib = if (sib_end > sib) sib_end else (sib + 1);
        const sr = s.presented.asSlice()[sib];
        const layer_ok = overlay || !s.style.asSlice()[sib].overlay;
        if (effAlpha(s, sib) > 0.02 && finiteRect(sr) && layer_ok) {
            const iv = rectIntersect(r, sr);
            if (iv.w > 0.0 && iv.h > 0.0) {
                llAccumPillSpan(d, l, s, marks, sib, next_sib, node, true, r, overlay, acc);
            }
        }
        sib = next_sib;
    }
}

fn llIsLeftRow(cfg: LayoutLintConfig, d: &ViewDecl, marks: []const u8, node: usize, st: Style, acc: PillSpan, w: f32, lp: f32, rp: f32): bool {
    if (!(lp >= 6.0 && lp <= 16.0)) return false;
    if (w >= cfg.left_row_min_w_pt) return true;
    const pad_sym = !st.pad.specified || absF32(st.pad.left - st.pad.right) <= cfg.pad_tol_pt;
    let is_fill = false;
    switch (d.w.asSlice()[node]) { .Fill => is_fill = true, else => {}, }
    return (marks[node] & LL_SELECTABLE) != 0 && is_fill && acc.n_text > 0 && acc.text_align == TextAlign.Left && rp >= lp && pad_sym;
}

fn llCheckPills(
    alloc: std.mem.Allocator, d: &ViewDecl, l: &ViewLaid, s: &EncodeShown,
    fields: []const FieldBinding, marks: []const u8, cfg: LayoutLintConfig, out: *LintReport,
): void ! RaiiColError {
    const n = d.len();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const deco = (marks[i] & LL_DECORATIVE) != 0;
        const r = s.presented.asSlice()[i];
        if (!(effAlpha(s, i) > 0.02) || deco || r.w < cfg.pill_min_pt || r.h < cfg.pill_min_pt || r.w > cfg.pill_max_w_pt || r.h > cfg.pill_max_h_pt) continue;
        const vis = llVisibleRect(r, s.clip.asSlice()[i]);
        const st = s.style.asSlice()[i];
        const k = d.kind.asSlice()[i];
        if (vis.w <= 0.5 || vis.h <= 0.5 || !llHasSurface(st, k) || !llIsPill(st, r)) continue;
        let is_btn = false;
        switch (k) { .Button => is_btn = true, else => {}, }
        let acc = PillSpan{ first: i };
        if (is_btn) {
            if (d.text_len.asSlice()[i] == 0 || llIsField(fields, i)) continue;
            const ta = st.text_align ?? d.font.asSlice()[i].text_align;
            const span_x = llTextSpanX(d, i, r, st.pad, true, l.isCellMedium(), l.line.asSlice()[i], ta);
            acc.x0 = span_x.x0;
            acc.x1 = span_x.x0 + span_x.tw;
            acc.n_text = 1;
            acc.text_align = ta;
            llStackDecoSpan(d, l, s, marks, i, r, st.overlay, *acc);
        } else {
            llAccumPillSpan(d, l, s, marks, i + 1, d.end_idx.asSlice()[i] as usize, i, false, Rect.zero(), false, *acc);
            if (acc.nested || acc.first == i || acc.n_text > 1 || acc.n_icon > 1) continue;
        }
        const lp = acc.x0 - r.x;
        const rp = r.right() - acc.x1;
        const left_row = llIsLeftRow(cfg, d, marks, i, st, acc, r.w, lp, rp);
        const asym = absF32(lp - rp) > cfg.pad_tol_pt && !left_row;
        if (asym || minF32(lp, rp) < cfg.min_pill_edge_pt) {
            const detail = if (is_btn) "asymmetric or cramped horizontal padding in rounded button pill" else "asymmetric or cramped horizontal padding in rounded pill container";
            const span_r = Rect.init(acc.x0, r.y, maxF32(acc.x1 - acc.x0, 0.0), r.h);
            llPush(alloc, out, LayoutRule.PillPadAsymmetry, i, acc.first, detail, span_r, r, lp - rp, cfg.pad_tol_pt)?;
        }
    }
}

fn llHasLeadingRail(d: &ViewDecl, s: &EncodeShown, row: usize, r: Rect): bool {
    const first = row + 1;
    if (first >= (d.end_idx.asSlice()[row] as usize)) return false;
    const rr = s.presented.asSlice()[first];
    let is_stack = false;
    switch (d.kind.asSlice()[first]) { .Stack => is_stack = true, else => {}, }
    return effAlpha(s, first) > 0.02 && is_stack && llHasSurface(s.style.asSlice()[first], d.kind.asSlice()[first])
        && rr.w > 0.0 && rr.w <= 3.0 && rr.h >= r.h - 2.0 && absF32(rr.x - r.x) <= 1.0;
}

// --- Row Alignment, Leaf Overflow, Clip Slice, Hit Targets & Font Size ---

fn llCheckRowsAndLeaves(
    alloc: std.mem.Allocator, d: &ViewDecl, l: &ViewLaid, s: &EncodeShown,
    fields: []const FieldBinding, marks: []const u8, cfg: LayoutLintConfig, out: *LintReport,
): void ! RaiiColError {
    const n = d.len();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const k = d.kind.asSlice()[i];
        const r = s.presented.asSlice()[i];
        const vis = effAlpha(s, i) > 0.02;
        const dis = (marks[i] & LL_DISABLED) != 0;
        let is_btn = false;
        let is_txt = false;
        let is_scroll = false;
        let is_icon = false;
        let is_row = false;
        switch (k) {
            .Button => is_btn = true,
            .Text => is_txt = true,
            .Scroll => is_scroll = true,
            .Icon => is_icon = true,
            .Row => is_row = true,
            else => {},
        }
        const interactive_ctrl = is_btn || (is_scroll && (d.end_idx.asSlice()[i] as usize) > i + 1);
        if (interactive_ctrl && !dis && vis) {
            if (!(r.w > 0.0 && r.h > 0.0)) {
                llPush(alloc, out, LayoutRule.ZeroSizeInteractive, i, i, "enabled interactive control collapsed to zero width or height", r, cfg.viewport, minF32(r.w, r.h), 0.0)?;
            } else if (is_btn && cfg.min_hit_pt > 0.0 && (r.w < cfg.min_hit_pt || r.h < cfg.min_hit_pt)) {
                llPush(alloc, out, LayoutRule.TinyHitTarget, i, i, "interactive button smaller than minimum hit-target size", r, Rect.init(r.x, r.y, cfg.min_hit_pt, cfg.min_hit_pt), minF32(r.w, r.h), cfg.min_hit_pt)?;
            }
        }
        if (cfg.check_text_below_6pt && vis && r.w > 0.0 && r.h > 0.0 && (is_txt || is_btn) && d.text_len.asSlice()[i] > 0) {
            const clip_r = llVisibleRect(r, s.clip.asSlice()[i]);
            const pt = d.font.asSlice()[i].effectivePt();
            if (clip_r.w > 0.0 && clip_r.h > 0.0 && pt > 0.0 && pt < MIN_TEXT_PT && !l.isCellMedium()) {
                llPush(alloc, out, LayoutRule.TextBelow6pt, i, i, "text font size is below 6pt minimum", r, r, pt, MIN_TEXT_PT)?;
            }
        }
        if (!vis || !(r.w > 0.5 && r.h > 0.5)) continue;
        if ((is_txt || is_btn) && d.text_len.asSlice()[i] > 0 && !llIsField(fields, i)) {
            if (is_txt && s.style.asSlice()[i].text_trim != TextTrim.Cap && r.h > d.font.asSlice()[i].effectivePt() * RUN_WRAP_HEIGHT_RATIO) {
                if (i < l.nat.len && l.nat.asSlice()[i].h > r.h + cfg.overflow_tol_pt) {
                    llPush(alloc, out, LayoutRule.ContentOverflow, i, i, "wrapped multiline text height exceeds assigned box", Rect.init(r.x, r.y, r.w, l.nat.asSlice()[i].h), r, l.nat.asSlice()[i].h, r.h)?;
                }
            } else if (i < l.line.len) {
                const spx = llTextSpanX(d, i, r, s.style.asSlice()[i].pad, is_btn, l.isCellMedium(), l.line.asSlice()[i], TextAlign.Left);
                if (l.line.asSlice()[i] > spx.inner.w + cfg.overflow_tol_pt) {
                    llPush(alloc, out, LayoutRule.ContentOverflow, i, i, "single-line text advance exceeds inner box width", Rect.init(spx.inner.x, spx.inner.y, l.line.asSlice()[i], spx.inner.h), spx.inner, l.line.asSlice()[i], spx.inner.w)?;
                }
            }
        }
        if ((is_txt || is_icon) && d.text_len.asSlice()[i] > 0 && !isNoClip(s.clip.asSlice()[i]) && !llInScrollOrList(d, i)) {
            const iv = rectIntersect(r, s.clip.asSlice()[i]);
            const cut = 1.0 - (iv.w * iv.h) / (r.w * r.h);
            if (cut > 0.10 && cut < 0.90) {
                llPush(alloc, out, LayoutRule.ClipSlice, i, i, "leaf content partially sliced by non-scrolling clip rect", r, s.clip.asSlice()[i], cut * 100.0, 10.0)?;
            }
        }
        if (is_row && cfg.row_align_tol_pt > 0.0 && r.h <= cfg.inline_row_max_h_pt && !llHasLeadingRail(d, s, i, r)) {
            const end: usize = d.end_idx.asSlice()[i] as usize;
            let has_ref = false;
            let ref_node: usize = 0;
            let j = i + 1;
            while (j < end && j < n) {
                const kj = d.kind.asSlice()[j];
                const rj = s.presented.asSlice()[j];
                let j_txt = false;
                let j_btn = false;
                let j_ic = false;
                switch (kj) {
                    .Text => j_txt = true,
                    .Button => j_btn = true,
                    .Icon => j_ic = true,
                    else => {},
                }
                const inline_leaf = (j_txt && d.text_len.asSlice()[j] > 0) || j_btn || (j_ic && d.text_len.asSlice()[j] > 0);
                if (inline_leaf && effAlpha(s, j) > 0.02 && rj.w > 0.5 && rj.h > 0.5) {
                    if (!has_ref) { has_ref = true; ref_node = j; } else {
                        const r0 = s.presented.asSlice()[ref_node];
                        const center_diff = absF32((rj.y + rj.h * 0.5) - (r0.y + r0.h * 0.5));
                        let ref_tb = false;
                        switch (d.kind.asSlice()[ref_node]) { .Text, .Button => ref_tb = true, else => {}, }
                        const base_ok = ref_tb && (j_txt || j_btn)
                            && absF32((r0.y + l.resolvedBase(d, ref_node, r0.h)) - (rj.y + l.resolvedBase(d, j, rj.h))) <= cfg.row_align_tol_pt;
                        if (center_diff > cfg.row_align_tol_pt && !base_ok) {
                            llPush(alloc, out, LayoutRule.RowAlignmentDrift, j, ref_node, "inline row siblings share neither vertical center nor baseline", rj, r0, center_diff, cfg.row_align_tol_pt)?;
                        }
                    }
                }
                const nxt: usize = d.end_idx.asSlice()[j] as usize;
                j = if (nxt > j) nxt else (j + 1);
            }
        }
    }
}

// --- Canvas Overflow, Squircle Clip, Concentric Radius, Redundant Overdraw & Focus Fade ---

fn llClampRadii(rads: [4]f32, r: Rect): [4]f32 {
    const mh = nonnegF32(minF32(r.w, r.h) * 0.5);
    return [minF32(nonnegF32(rads[0]), mh), minF32(nonnegF32(rads[1]), mh), minF32(nonnegF32(rads[2]), mh), minF32(nonnegF32(rads[3]), mh)];
}

@inline fn llPointIn(r: Rect, x: f32, y: f32): bool {
    return r.w > 0.0 && r.h > 0.0 && x >= r.x && x <= r.right() && y >= r.y && y <= r.bottom();
}

fn llCheckCanvasOverflow(alloc: std.mem.Allocator, d: &ViewDecl, s: &EncodeShown, out: *LintReport): void ! RaiiColError {
    const n = d.len();
    const pn = s.presented.len;
    const cs = d.canvases.asSlice();
    let i: usize = 0;
    while (i < cs.len) : (i += 1) {
        const rec = cs[i];
        const node: usize = rec.node as usize;
        if (rec.dropped == 0 || node >= n || node >= pn) continue;
        let det = OwnedStr.init(alloc);
        det.appendFmt("canvas dropped {} strokes or triangles past its limit ({} strokes, {} triangles)", .{ rec.dropped, CTX_STROKES, CTX_TRIS })?;
        const rect = s.presented.asSlice()[node];
        llPush(alloc, out, LayoutRule.CanvasOverflow, node, node, det.asSlice(), rect, rect, rec.dropped as f32, 0.0)?;
    }
}

fn llCheckSquircleClips(alloc: std.mem.Allocator, d: &ViewDecl, s: &EncodeShown, out: *LintReport): void ! RaiiColError {
    const n = d.len();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (!(effAlpha(s, i) > 0.02)) continue;
        const st = s.style.asSlice()[i];
        let clips = st.clip_children;
        switch (d.kind.asSlice()[i]) { .Scroll, .List => clips = true, else => {}, }
        if (!clips) continue;
        const r = s.presented.asSlice()[i];
        if (!finiteRect(r) || !(r.w > 0.0 && r.h > 0.0)) continue;
        const rc = resolveCorners(st, r);
        if (!rc.squircle) continue;
        const ib = innerClipBox(st, r);
        if (!finiteRect(ib.rect) || !(ib.rect.w > 0.0 && ib.rect.h > 0.0)) continue;
        const outer_mh = nonnegF32(minF32(r.w, r.h) * 0.5);
        const outer_clamped = llClampRadii(rc.radii, r);
        const clamped = llClampRadii(ib.radii, ib.rect);
        let worst: f32 = 0.0;
        let k: usize = 0;
        while (k < 4) : (k += 1) {
            if (clamped[k] > 1.5 && outer_clamped[k] < outer_mh * 0.95 && clamped[k] > worst) worst = clamped[k];
        }
        if (worst > 1.5) {
            llPush(alloc, out, LayoutRule.SquircleClip, i, i, "clipping container with squircle corners clips to a circular arc", r, ib.rect, worst, 1.5)?;
        }
    }
}

fn llCheckConcentricRadius(alloc: std.mem.Allocator, d: &ViewDecl, s: &EncodeShown, marks: []const u8, out: *LintReport): void ! RaiiColError {
    const n = d.len();
    let c: usize = 0;
    while (c < n) : (c += 1) {
        if (!(effAlpha(s, c) > 0.02) || (marks[c] & LL_DECORATIVE) != 0) continue;
        const p_u32 = d.parent.asSlice()[c];
        if (p_u32 == NO_NODE) continue;
        const p: usize = p_u32 as usize;
        if (p >= n || !(effAlpha(s, p) > 0.02)) continue;
        const cs = s.style.asSlice()[c];
        if (cs.corners == CornerShape.Capsule || cs.corners == CornerShape.Circle) continue;
        const pr = s.presented.asSlice()[p];
        const cr = s.presented.asSlice()[c];
        if (!finiteRect(pr) || !finiteRect(cr) || !(pr.w > 0.0 && pr.h > 0.0 && cr.w > 0.0 && cr.h > 0.0)) continue;
        const outer = llClampRadii(resolveCornerRadii(s.style.asSlice()[p], pr), pr);
        const inner = llClampRadii(resolveCornerRadii(cs, cr), cr);
        const dl = cr.x - pr.x;
        const dt = cr.y - pr.y;
        const dr = pr.right() - cr.right();
        const db = pr.bottom() - cr.bottom();
        let worst_diff: f32 = 0.0;
        let worst_inner: f32 = 0.0;
        let worst_exp: f32 = 0.0;
        let k: usize = 0;
        while (k < 4) : (k += 1) {
            const orad = outer[k];
            const irad = inner[k];
            if (!(orad > 0.5 && irad > 0.5)) continue;
            const dx = if (k == 0 || k == 3) dl else dr;
            const dy = if (k == 0 || k == 1) dt else db;
            if (!isFiniteF32(dx) || !isFiniteF32(dy) || !(dx >= -0.5 && dy >= -0.5)) continue;
            const ins = if (dx >= dy) dx else dy;
            if (!(ins <= orad)) continue;
            const expected = nonnegF32(orad - ins);
            const diff = absF32(irad - expected);
            if (diff > worst_diff) { worst_diff = diff; worst_inner = irad; worst_exp = expected; }
        }
        if (worst_diff > CONCENTRIC_TOL_PT) {
            llPush(alloc, out, LayoutRule.ConcentricRadius, c, p, "inner corner radius drifts from concentric outer_r - inset", cr, pr, worst_inner, worst_exp)?;
        }
    }
}

fn llCheckRedundantOverdraw(alloc: std.mem.Allocator, fb: &FrameBuffers, vp: Rect, out: *LintReport): void ! RaiiColError {
    if (!finiteRect(vp) || !(vp.w > 0.0 && vp.h > 0.0)) return;
    const skip_flags: u32 = QUAD_OVERLAY | QUAD_FROST | QUAD_FIELD_MARK;
    let band_alpha: [256]f32 = [1.0; 256];
    const quads = fb.quads.asSlice();
    const clips = fb.clips.asSlice();
    let i: usize = 0;
    while (i < quads.len) : (i += 1) {
        if (cb := decodeRotCardMarker(quads[i])) {
            if (!cb.overlay && cb.alpha < 1.0) {
                let b: usize = cb.first as usize;
                const hi: usize = (cb.last as usize) + 1;
                while (b < hi && b < 256) : (b += 1) { band_alpha[b] *= cb.alpha; }
            }
        }
    }
    let fills: u32 = 0;
    i = 0;
    while (i < quads.len) : (i += 1) {
        const q = quads[i];
        if (q.kind != QUAD_RECT && q.kind != QUAD_GRADIENT) continue;
        if ((q.flags & skip_flags) != 0) continue;
        const band: usize = ((q.flags & QUAD_DRAW_BAND_MASK) >> QUAD_DRAW_BAND_SHIFT) as usize;
        const ga = band_alpha[band];
        if (!(ga >= 0.995)) continue;
        const qf3: f32 = @floatCast(q.fill[3]);
        const fa: f32 = qf3 * ga;
        if (!(fa >= 0.995)) continue;
        if (q.kind == QUAD_GRADIENT) {
            const qs3: f32 = @floatCast(q.second_ink[3]);
            const sa: f32 = qs3 * ga;
            if (!(sa >= 0.995)) continue;
        }
        const r0: f32 = @floatCast(q.radii[0]);
        const r1: f32 = @floatCast(q.radii[1]);
        const r2: f32 = @floatCast(q.radii[2]);
        const r3: f32 = @floatCast(q.radii[3]);
        if (!(r0 <= 0.01 && r1 <= 0.01 && r2 <= 0.01 && r3 <= 0.01)) continue;
        const qr = Rect.init(q.rect[0], q.rect[1], q.rect[2], q.rect[3]);
        if (!finiteRect(qr) || !(qr.w > 0.0 && qr.h > 0.0)) continue;
        let qc = Rect.init(q.clip[0], q.clip[1], q.clip[2], q.clip[3]);
        if ((q.flags & QUAD_CLIP_INDEX) != 0) {
            const cix: usize = (q.flags >> 16) as usize;
            if (cix >= clips.len || cix >= MAX_CLIPS) continue;
            const cr = clips[cix];
            qc = Rect.init(cr.rect[0], cr.rect[1], cr.rect[2], cr.rect[3]);
            if (!isNoClip(qc)) {
                if (!(qc.w < 1.0e9 && qc.h < 1.0e9)) continue;
                if (!(cr.radii[0] <= 0.01 && cr.radii[1] <= 0.01 && cr.radii[2] <= 0.01 && cr.radii[3] <= 0.01)) continue;
            }
        }
        const vis = llVisibleRect(qr, qc);
        if (!finiteRect(vis) || !(vis.w > 0.0 && vis.h > 0.0)) continue;
        if (vis.x <= vp.x + 0.5 && vis.y <= vp.y + 0.5 && vis.right() >= vp.right() - 0.5 && vis.bottom() >= vp.bottom() - 0.5) {
            fills +%= 1;
        }
    }
    if (fills > MAX_FULLSCREEN_FILLS) {
        llPush(alloc, out, LayoutRule.RedundantOverdraw, 0, 0, "opaque non-overlay fullscreen quads exceed budget", vp, vp, fills as f32, MAX_FULLSCREEN_FILLS as f32)?;
    }
}

fn llCheckFocusNodeFade(alloc: std.mem.Allocator, d: &ViewDecl, s: &EncodeShown, id: Id, out: *LintReport): void ! RaiiColError {
    if (id.isNone()) return;
    const idx_u32 = d.find(id) ?? return;
    const i: usize = idx_u32 as usize;
    if (i >= s.alpha.len) return;
    const ai = effAlpha(s, i);
    if (!(ai <= 0.02)) return;
    const n = d.len();
    let cur = idx_u32;
    let steps: usize = 0;
    while (cur != NO_NODE && steps < n) : (steps += 1) {
        const ci: usize = cur as usize;
        if (ci < s.style.len && ci < s.alpha.len && s.style.asSlice()[ci].fade_enter && effAlpha(s, ci) <= 0.02) {
            llPush(alloc, out, LayoutRule.FocusInHiddenFade, i, ci, "focus sits inside a fade_enter subtree at alpha <= 0.02", s.presented.asSlice()[i], s.presented.asSlice()[ci], ai, 0.02)?;
            break;
        }
        cur = d.parent.asSlice()[ci];
    }
}

// --- WCAG 2.1 Contrast Engine (`lintContrast`, `lintContrastPixels`) ---

struct CardLayer { r: f32 = 0.0, g: f32 = 0.0, b: f32 = 0.0, a: f32 = 0.0, unknown: bool = false }
struct BlendedBg { r: f32 = 0.0, g: f32 = 0.0, b: f32 = 0.0, unknown: bool = false }

fn findCardBand(trace: &BandTrace, overlay: bool, band: u32): usize? {
    const nc: usize = trace.card_len as usize;
    let k: usize = 0;
    while (k < nc) : (k += 1) {
        const c = trace.cards[k];
        if (c.overlay == overlay && band >= (c.first as u32) && band <= (c.last as u32)) return k;
    }
    return null;
}

fn cardBandAlpha(trace: &BandTrace, card: usize?): f32 {
    if (k := card) return trace.cards[k].alpha;
    return 1.0;
}

fn optUsizeEq(a: usize?, b: usize?): bool {
    if (va := a) { if (vb := b) return va == vb; return false; }
    return b == null;
}

fn relCardAlpha(trace: &BandTrace, card_i: usize?, ov: bool, band: u32): f32 {
    const hc = findCardBand(trace, ov, band);
    return if (optUsizeEq(hc, card_i)) 1.0 else cardBandAlpha(trace, hc);
}

fn compositeCard(layer: CardLayer, ga: f32, br: f32, bg: f32, bb: f32, unknown_bg: bool): BlendedBg {
    if (layer.unknown) return BlendedBg{ r: br, g: bg, b: bb, unknown: true };
    const ca = clamp01(layer.a * ga);
    if (!(ca > 0.0)) return BlendedBg{ r: br, g: bg, b: bb, unknown: unknown_bg };
    const inv = 1.0 - ca;
    return BlendedBg{
        r: clamp01(clamp01(layer.r * ga) + br * inv),
        g: clamp01(clamp01(layer.g * ga) + bg * inv),
        b: clamp01(clamp01(layer.b * ga) + bb * inv),
        unknown: if (ca >= 0.995) false else unknown_bg,
    };
}

fn llHasComplexBg(st: Style, alpha: f32): bool {
    return st.vibrancy || st.gradient != null || isGlassStyle(st) || (st.overlay && st.frost * alpha > 0.0);
}

enum ContrastKind: u8 { Quad = 0, Paint = 1, Tri = 2, Image = 3, Stroke = 4 }
struct ContrastHit { key: u64 = 0, kind: ContrastKind = ContrastKind.Quad, idx: usize = 0 }

struct ContrastBands {
    trace: BandTrace,
    tris: ManagedVec<ResolvedTri>,
    fb: FrameBuffers,
    clip_n: usize = 0,

    fn deinit(*_) { _.trace.deinit(); _.tris.deinit(); _.fb.deinit(); }
    ~init() { _.deinit(); }
}

const LL_OCCLUDE_ALPHA: f32 = 0.05;

fn llHitKey(ov: bool, band: u32, rank: u8, order: usize): u64 {
    return ((if (ov) (1 as u64) else 0) << 60)
        | (((band as u64) & 0xFF) << 52)
        | (((rank as u64) & 0xF) << 48)
        | ((order as u64) & 0xFFFF_FFFF_FFFF);
}

fn llRecordHit(
    hits: *ManagedVec<ContrastHit>, ov_i: bool, band_i: u32,
    ov: bool, band: u32, alpha: f32, kind: ContrastKind, order: usize, idx: usize,
): bool ! RaiiColError {
    if ((ov && !ov_i) || (ov == ov_i && band > band_i)) return alpha >= LL_OCCLUDE_ALPHA;
    const rank: u8 = switch (kind) {
        .Quad, .Paint => RANK_QUAD,
        .Tri => RANK_TRI,
        .Image => RANK_IMAGE,
        .Stroke => RANK_STROKE,
    };
    hits.push(ContrastHit{ key: llHitKey(ov, band, rank, order), kind: kind, idx: idx })?;
    return false;
}

fn llSortHits(hits: *ManagedVec<ContrastHit>) {
    let s = hits.asMutSlice();
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const cur = s[i];
        let j = i;
        while (j > 0 && (s[j - 1].key > cur.key
            || (s[j - 1].key == cur.key && (@intFromEnum(s[j - 1].kind)) > (@intFromEnum(cur.kind)))
            || (s[j - 1].key == cur.key && s[j - 1].kind == cur.kind && s[j - 1].idx > cur.idx)))
        {
            s[j] = s[j - 1];
            j -= 1;
        }
        s[j] = cur;
    }
}

fn llInkColor(st: Style, s: &EncodeShown, idx: usize, fallback: Color): Color {
    const bits: u8 = if (idx < s.state.len) s.state.asSlice()[idx] else 0;
    if (c := resolveInkColor(st, paintState(bits, s.focus_visible))) return c;
    return fallback;
}

fn llPaintEffectiveAlpha(pt: PaintRect, nd: usize, s: &EncodeShown, cx: f32, cy: f32): f32 {
    if (!(nd < s.alpha.len && nd < s.presented.len && nd < s.clip.len && nd < s.style.len)) return 0.0;
    const alpha = s.alpha.asSlice()[nd];
    if (!(alpha > 0.02 && alpha <= 1.0)) return 0.0;
    const box = s.presented.asSlice()[nd];
    if (!(box.w > 0.0 && box.h > 0.0)) return 0.0;
    const prect = resolvePaintRect(pt, box, s.scaleAt(nd), s.scaleYAt(nd));
    const bp = pt.normalizedBorder();
    if (!pt.emits(bp.width) || !paintBoundsOk(box) || !paintBoundsOk(s.clip.asSlice()[nd]) || !paintBoundsOk(prect)) return 0.0;
    const clip = if (s.style.asSlice()[nd].clip_children) clipTo(safeClip(s.clip.asSlice()[nd]), innerClipBox(s.style.asSlice()[nd], box).rect) else safeClip(s.clip.asSlice()[nd]);
    const pvis = llVisibleRect(prect, clip);
    if (!(pvis.w > 0.0 && pvis.h > 0.0) || !llPointIn(pvis, cx, cy)) return 0.0;
    const pbw = halfBorderW(bp.width * s.scaleAt(nd));
    const in_border = pbw > 0.0 && (cx < prect.x + pbw || cx > prect.right() - pbw || cy < prect.y + pbw || cy > prect.bottom() - pbw);
    if (pt.material > 0 && pt.material <= MAX_MATERIALS) return alpha;
    const fa = clamp01(pt.fill.a * alpha);
    const ba = clamp01(bp.color.a * alpha);
    return if (in_border) clamp01(ba + fa * (1.0 - ba)) else fa;
}

fn sidecarClip(s: &EncodeShown, cix: u32, clip_n: usize): Rect? {
    if (cix == NO_CLIP) return Rect.zero();
    const ix: usize = cix as usize;
    return if (ix < clip_n) safeClip(s.clips.asSlice()[ix]) else null;
}

fn llComputeBands(alloc: std.mem.Allocator, enc_d: &EncodeDecl, s: &EncodeShown, theme: ThemeKind): ContrastBands ! RaiiColError {
    let fb = FrameBuffers.empty(alloc);
    ensureFrameBuffersFor(*fb, enc_d, s)?;
    const trace = encodeGpuBands(alloc, enc_d, s, theme, *fb)?;
    const clip_n = if (s.clips.len < MAX_CLIPS) s.clips.len else MAX_CLIPS;
    let tris = ManagedVec<ResolvedTri>.init(alloc);
    const ftris = fb.tris.asSlice();
    let i: usize = 0;
    while (i < ftris.len) : (i += 1) {
        const t = ftris[i];
        const bclip = sidecarClip(s, t.meta[0], clip_n) ?? continue;
        const aa = clamp01(@floatCast(t.ink_a[3]));
        const ab = clamp01(@floatCast(t.ink_b[3]));
        const ac = clamp01(@floatCast(t.ink_c[3]));
        if (!(aa > 0.02 || ab > 0.02 || ac > 0.02)) continue;
        const x0 = minF32(t.a[0], minF32(t.b[0], t.c[0]));
        const y0 = minF32(t.a[1], minF32(t.b[1], t.c[1]));
        const x1 = maxF32(t.a[0], maxF32(t.b[0], t.c[0]));
        const y1 = maxF32(t.a[1], maxF32(t.b[1], t.c[1]));
        const abox = clipAabb(x0, y0, x1, y1, bclip);
        if (!(abox.x1 > abox.x0 && abox.y1 > abox.y0)) continue;
        const band: u8 = ((t.meta[1] & TRI_BAND_MASK) >> TRI_BAND_SHIFT) as u8;
        tris.push(ResolvedTri{
            x0: abox.x0, y0: abox.y0, x1: abox.x1, y1: abox.y1,
            ax: t.a[0], ay: t.a[1], bx: t.b[0], by: t.b[1], cx: t.c[0], cy: t.c[1],
            aa: aa, ab: ab, ac: ac, band: band, overlay: triIsOverlay(t),
        })?;
    }
    return ContrastBands{ trace: move trace, tris: move tris, fb: move fb, clip_n: clip_n };
}

fn llNodeContrast(
    alloc: std.mem.Allocator, d: &ViewDecl, s: &EncodeShown, pal: Theme, theme: ThemeKind,
    bands: &ContrastBands, band_i: u32, i: usize, ov_i: bool, vis: Rect, fg: Color,
    min_ratio: f32, detail: []const u8, pixels: []const u8, grid: PixelGrid,
    hits: *ManagedVec<ContrastHit>, out: *LintReport,
): void ! RaiiColError {
    const cx = vis.x + vis.w * 0.5;
    const cy = vis.y + vis.h * 0.5;
    const n = d.len();
    let br = clamp01(pal.bg.r);
    let bg = clamp01(pal.bg.g);
    let bb = clamp01(pal.bg.b);
    let unknown_bg = false;
    const card_i = findCardBand(&bands.trace, ov_i, band_i);
    const ga_i = cardBandAlpha(&bands.trace, card_i);
    hits.clearRetainingCapacity();

    let j: usize = 0;
    while (j < n) : (j += 1) {
        if (!(j < s.alpha.len && j < s.style.len && j < s.presented.len && j < s.clip.len && j < s.state.len)) continue;
        if (!(s.alpha.asSlice()[j] > 0.02)) continue;
        const kj = d.kind.asSlice()[j];
        let skip_leaf = false;
        let is_surface = false;
        let is_btn = false;
        switch (kj) {
            .Text, .Spacer, .Icon => skip_leaf = true,
            .Surface => is_surface = true,
            .Button => is_btn = true,
            else => {},
        }
        if (skip_leaf) continue;
        const jvis = llVisibleRect(s.presented.asSlice()[j], safeClip(s.clip.asSlice()[j]));
        if (!llPointIn(jvis, cx, cy)) continue;
        const stj = s.style.asSlice()[j];
        const j_ov = stj.overlay;
        const j_band: u32 = if (j < bands.trace.quad_band.len) (bands.trace.quad_band.asSlice()[j] as u32) else 0;
        const rel_ga = relCardAlpha(&bands.trace, card_i, j_ov, j_band);
        if (!(s.alpha.asSlice()[j] * rel_ga > 0.02)) continue;
        const complex = is_surface || llHasComplexBg(stj, s.alpha.asSlice()[j]);
        const local_a: f32 = if (complex) clamp01(s.alpha.asSlice()[j]) else clamp01(resolveQuadFill(stj, is_btn, paintState(s.state.asSlice()[j], s.focus_visible), theme).a * s.alpha.asSlice()[j]);
        const fa = local_a * rel_ga;
        if (!complex && !(fa > 0.0)) continue;
        if (llRecordHit(hits, ov_i, band_i, j_ov, j_band, fa, ContrastKind.Quad, j * 2, j)?) return;
    }
    const paints = d.paints.asSlice();
    let pk: usize = 0;
    while (pk < paints.len) : (pk += 1) {
        const pt = paints[pk];
        const nd: usize = pt.node as usize;
        if (!(nd < s.id.len && nd < (s.exiting_from as usize) && nd < d.id.len && d.id.asSlice()[nd].eql(s.id.asSlice()[nd]))) continue;
        const p_ov = nd < s.style.len && s.style.asSlice()[nd].overlay;
        const p_band: u32 = if (pk < bands.trace.paint_band.len) (bands.trace.paint_band.asSlice()[pk] as u32) else 0;
        const rel_ga = relCardAlpha(&bands.trace, card_i, p_ov, p_band);
        if (!(nd < s.alpha.len && s.alpha.asSlice()[nd] * rel_ga > 0.02)) continue;
        const eff = llPaintEffectiveAlpha(pt.mark, nd, s, cx, cy) * rel_ga;
        if (!(eff > 0.0)) continue;
        if (llRecordHit(hits, ov_i, band_i, p_ov, p_band, eff, ContrastKind.Paint, nd * 2 + 1, pk)?) return;
    }
    const rtris = bands.tris.asSlice();
    let k: usize = 0;
    while (k < rtris.len) : (k += 1) {
        const tr = rtris[k];
        const rel_ga = relCardAlpha(&bands.trace, card_i, tr.overlay, tr.band as u32);
        const ta = triAlphaAt(tr, cx, cy) * rel_ga;
        if (!(ta > 0.02)) continue;
        if (llRecordHit(hits, ov_i, band_i, tr.overlay, tr.band as u32, ta, ContrastKind.Tri, k, k)?) return;
    }
    const imgs = d.images.asSlice();
    k = 0;
    while (k < imgs.len) : (k += 1) {
        const im = imgs[k];
        if (im.image.isNone()) continue;
        const nd: usize = im.node as usize;
        if (!(nd < n && nd < s.alpha.len && nd < s.style.len && nd < s.presented.len && nd < s.clip.len)) continue;
        const i_ov = s.style.asSlice()[nd].overlay;
        const i_band: u32 = if (k < bands.trace.img_band.len) (bands.trace.img_band.asSlice()[k] as u32) else 0;
        const rel_ga = relCardAlpha(&bands.trace, card_i, i_ov, i_band);
        const alpha = clamp01(s.alpha.asSlice()[nd]) * rel_ga;
        if (!(alpha > 0.02)) continue;
        const iclip = safeClip(s.clip.asSlice()[nd]);
        if (!touchesClip(s.presented.asSlice()[nd], iclip, 0.0)) continue;
        if (!llPointIn(llVisibleRect(s.presented.asSlice()[nd], iclip), cx, cy)) continue;
        if (llRecordHit(hits, ov_i, band_i, i_ov, i_band, alpha, ContrastKind.Image, k, k)?) return;
    }
    const fstrokes = bands.fb.strokes.asSlice();
    k = 0;
    while (k < fstrokes.len) : (k += 1) {
        const st = fstrokes[k];
        const s_ov = strokeIsOverlay(st);
        const s_band: u32 = (st.meta[2] & STROKE_BAND_MASK) >> STROKE_BAND_SHIFT;
        const rel_ga = relCardAlpha(&bands.trace, card_i, s_ov, s_band);
        const alpha = clamp01(@floatCast(st.ink[3])) * rel_ga;
        if (!(alpha > 0.02)) continue;
        const bclip = sidecarClip(s, st.meta[0], bands.clip_n) ?? continue;
        const sb = strokeBounds(st, 0.0, 0.0);
        const abox = clipAabb(sb.x0, sb.y0, sb.x1, sb.y1, bclip);
        if (!(abox.x1 > abox.x0 && abox.y1 > abox.y0) || !pointInAabb(abox.x0, abox.y0, abox.x1, abox.y1, cx, cy)) continue;
        const sa = strokeAlphaAt(st, 0.0, 0.0, alpha, cx, cy, grid.px_per_pt as f64);
        if (!(sa > 0.02)) continue;
        if (llRecordHit(hits, ov_i, band_i, s_ov, s_band, sa, ContrastKind.Stroke, k, k)?) return;
    }
    llSortHits(hits);
    const hs = hits.asSlice();
    let active_card: usize? = null;
    let layer = CardLayer{};
    let hk: usize = 0;
    while (hk < hs.len) : (hk += 1) {
        const hit = hs[hk];
        const h_ov = (hit.key >> 60) != 0;
        const h_band: u32 = ((hit.key >> 52) & 0xFF) as u32;
        const h_card = findCardBand(&bands.trace, h_ov, h_band);
        if (!optUsizeEq(h_card, active_card)) {
            if (ak := active_card) {
                const bl = compositeCard(layer, bands.trace.cards[ak].alpha, br, bg, bb, unknown_bg);
                br = bl.r; bg = bl.g; bb = bl.b; unknown_bg = bl.unknown;
            }
            active_card = h_card;
            layer = CardLayer{};
        }
        if (hit.kind == ContrastKind.Quad) {
            const idx_j = hit.idx;
            const kj = d.kind.asSlice()[idx_j];
            const stj = s.style.asSlice()[idx_j];
            let is_surface = false;
            let is_btn = false;
            switch (kj) { .Surface => is_surface = true, .Button => is_btn = true, else => {}, }
            if (is_surface || llHasComplexBg(stj, s.alpha.asSlice()[idx_j])) {
                if (active_card != null) { layer.unknown = true; } else { unknown_bg = true; }
            } else {
                const fc = resolveQuadFill(stj, is_btn, paintState(s.state.asSlice()[idx_j], s.focus_visible), theme);
                const raw_a = fc.a * s.alpha.asSlice()[idx_j];
                const a = clamp01(raw_a);
                if (a > 0.0) {
                    const inv = 1.0 - a;
                    const sr = clamp01(fc.r * raw_a);
                    const sg = clamp01(fc.g * raw_a);
                    const sb = clamp01(fc.b * raw_a);
                    if (active_card != null) {
                        layer.r = clamp01(sr + layer.r * inv);
                        layer.g = clamp01(sg + layer.g * inv);
                        layer.b = clamp01(sb + layer.b * inv);
                        layer.a = clamp01(a + layer.a * inv);
                        if (a >= 0.995) layer.unknown = false;
                    } else {
                        br = clamp01(sr + br * inv);
                        bg = clamp01(sg + bg * inv);
                        bb = clamp01(sb + bb * inv);
                        if (a >= 0.995) unknown_bg = false;
                    }
                }
            }
        } else {
            if (active_card != null) { layer.unknown = true; } else { unknown_bg = true; }
        }
    }
    let own_layer = CardLayer{};
    if (ak := active_card) {
        if (optUsizeEq(card_i, active_card)) {
            own_layer = layer;
        } else {
            const bl = compositeCard(layer, bands.trace.cards[ak].alpha, br, bg, bb, unknown_bg);
            br = bl.r; bg = bl.g; bb = bl.b; unknown_bg = bl.unknown;
        }
    }
    const fa_local = clamp01(fg.a * s.alpha.asSlice()[i]);
    if (fa_local * ga_i <= 0.02) return;
    const comp = if (card_i != null) compositeCard(own_layer, ga_i, br, bg, bb, unknown_bg) else BlendedBg{ r: br, g: bg, b: bb, unknown: unknown_bg };
    let pre_r = br; let pre_g = bg; let pre_b = bb;
    let bg_r = comp.r; let bg_g = comp.g; let bg_b = comp.b;
    if (comp.unknown) {
        if (own_layer.unknown && unknown_bg && ga_i < 0.995) return;
        if (!(grid.width > 0 && grid.height > 0)) return;
        const sp = sampleBgCorners(pixels, grid, vis, pal.bg) ?? return;
        bg_r = clamp01(sp.r); bg_g = clamp01(sp.g); bg_b = clamp01(sp.b);
        if (unknown_bg && ga_i < 0.995) {
            if ((own_layer.r > own_layer.a && bg_r >= 1.0) || (own_layer.g > own_layer.a && bg_g >= 1.0) || (own_layer.b > own_layer.a && bg_b >= 1.0)) return;
            const denom = 1.0 - clamp01(own_layer.a * ga_i);
            pre_r = clamp01((bg_r - clamp01(own_layer.r * ga_i)) / denom);
            pre_g = clamp01((bg_g - clamp01(own_layer.g * ga_i)) / denom);
            pre_b = clamp01((bg_b - clamp01(own_layer.b * ga_i)) / denom);
        }
    }
    let fr: f32 = 0.0; let fg_g: f32 = 0.0; let fb_c: f32 = 0.0;
    if (comp.unknown && ga_i >= 0.995) {
        const fa = clamp01(fa_local * ga_i);
        const inv_f = 1.0 - fa;
        fr = clamp01(fg.r) * fa + bg_r * inv_f;
        fg_g = clamp01(fg.g) * fa + bg_g * inv_f;
        fb_c = clamp01(fg.b) * fa + bg_b * inv_f;
    } else if (!comp.unknown && card_i != null) {
        const inv_l = 1.0 - fa_local;
        const fg_layer = CardLayer{
            r: clamp01(clamp01(fg.r) * fa_local + own_layer.r * inv_l),
            g: clamp01(clamp01(fg.g) * fa_local + own_layer.g * inv_l),
            b: clamp01(clamp01(fg.b) * fa_local + own_layer.b * inv_l),
            a: clamp01(fa_local + own_layer.a * inv_l),
        };
        const out_c = compositeCard(fg_layer, ga_i, pre_r, pre_g, pre_b, false);
        fr = out_c.r; fg_g = out_c.g; fb_c = out_c.b;
    } else {
        const inv_f = 1.0 - fa_local;
        const inv_g = 1.0 - ga_i;
        fr = clamp01(inv_f * bg_r + fa_local * (ga_i * clamp01(fg.r) + inv_g * pre_r));
        fg_g = clamp01(inv_f * bg_g + fa_local * (ga_i * clamp01(fg.g) + inv_g * pre_g));
        fb_c = clamp01(inv_f * bg_b + fa_local * (ga_i * clamp01(fg.b) + inv_g * pre_b));
    }
    const ratio = contrastRatioLinear(fr, fg_g, fb_c, bg_r, bg_g, bg_b);
    if (ratio < min_ratio) {
        llPush(alloc, out, LayoutRule.LowContrast, i, i, detail, vis, vis, ratio, min_ratio)?;
    }
}

/// Clip-, layer-, and draw-band-aware WCAG 2.1 contrast check with optional `PixelGrid` fallback.
pub fn lintContrastPixels(
    alloc: std.mem.Allocator, scene: auto,
    pixels: []const u8, grid: PixelGrid, config: ContrastConfig, out: *LintReport,
): void ! RaiiColError {
    const d = &scene.view.decl;
    const s = &scene.enc_shown;
    const n = d.len();
    if (n == 0) return;
    const marks = llInheritedMarks(alloc, d, n)?;
    const skip_mask: u8 = LL_DECORATIVE | LL_DISABLED;
    const pal = Theme.forKind(config.theme);
    const bands = llComputeBands(alloc, &scene.enc_decl, s, config.theme)?;
    let hits = ManagedVec<ContrastHit>.init(alloc);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const has_preedit = (s.field_preedit_node as usize) == i && s.field_text.len > 0;
        const skipped = !(s.alpha.asSlice()[i] > 0.02) || (marks.asSlice()[i] & skip_mask) != 0;
        if (skipped || (d.text_len.asSlice()[i] == 0 && !has_preedit)) continue;
        let is_tb = false;
        switch (d.kind.asSlice()[i]) { .Text, .Button => is_tb = true, else => {}, }
        if (!is_tb) continue;
        const size_pt = d.font.asSlice()[i].effectivePt();
        if (!isFiniteF32(size_pt) || !(size_pt > 0.0)) continue;
        const vis = if (i < bands.trace.text_vis.len) bands.trace.text_vis.asSlice()[i] else Rect.zero();
        if (!finiteRect(vis) || !(vis.w > 0.0 && vis.h > 0.0)) continue;
        const ov_i = s.style.asSlice()[i].overlay;
        const band_i: u32 = if (i < bands.trace.text_band.len) (bands.trace.text_band.asSlice()[i] as u32) else 0;
        if (!(s.alpha.asSlice()[i] * cardBandAlpha(&bands.trace, findCardBand(&bands.trace, ov_i, band_i)) > 0.02)) continue;
        const is_muted = i < bands.trace.text_muted.len && bands.trace.text_muted.asSlice()[i];
        const fg = llInkColor(s.style.asSlice()[i], s, i, if (is_muted) pal.muted else pal.text);
        llNodeContrast(alloc, d, s, pal, config.theme, &bands, band_i, i, ov_i, vis, fg, config.min_text, "text contrast below WCAG minimum", pixels, grid, *hits, out)?;
    }
    const ics = d.icons.asSlice();
    let ici: usize = 0;
    while (ici < ics.len) : (ici += 1) {
        const ic = ics[ici];
        if (ic.spec.kind != IconKind.Symbol) continue;
        if (!isFiniteF32(ic.spec.pt_size) || ic.spec.pt_size < 0.0) continue;
        const ni: usize = ic.node as usize;
        if (ni >= n || !(s.alpha.asSlice()[ni] > 0.02)) continue;
        if ((marks.asSlice()[ni] & skip_mask) != 0 || d.text_len.asSlice()[ni] == 0) continue;
        let fg = Color.clear();
        let skip_native = false;
        switch (ic.spec.tint) {
            .StyleInk => fg = llInkColor(s.style.asSlice()[ni], s, ni, pal.text),
            .ColorVal c => fg = c,
            .Native => skip_native = true,
        }
        if (skip_native) continue;
        const vis = llVisibleRect(s.presented.asSlice()[ni], safeClip(s.clip.asSlice()[ni]));
        if (!finiteRect(vis) || !(vis.w > 0.0 && vis.h > 0.0)) continue;
        const ov_i = ic.spec.overlay || s.style.asSlice()[ni].overlay;
        const band_i: u32 = if (ici < bands.trace.icon_band.len) (bands.trace.icon_band.asSlice()[ici] as u32) else 0;
        if (!(s.alpha.asSlice()[ni] * cardBandAlpha(&bands.trace, findCardBand(&bands.trace, ov_i, band_i)) > 0.02)) continue;
        llNodeContrast(alloc, d, s, pal, config.theme, &bands, band_i, ni, ov_i, vis, fg, config.min_ui, "icon contrast below WCAG minimum", pixels, grid, *hits, out)?;
    }
}

pub fn lintContrast(
    alloc: std.mem.Allocator, scene: auto, config: ContrastConfig, out: *LintReport,
): void ! RaiiColError {
    const empty: [0]u8 = [];
    lintContrastPixels(alloc, scene, empty[0..0], PixelGrid{}, config, out)?;
}

// --- Public Entry Points (`lintViewportRead`, `snapshotRects`, `lintLayoutInvariance`, `lintLayoutFrame`, `lintLayout`) ---

pub fn lintViewportRead(alloc: std.mem.Allocator, scene: auto): LayoutFinding? ! RaiiColError {
    if (!scene.readsViewport()) return null;
    const vp = scene.viewport();
    return LayoutFinding.init(alloc, LayoutRule.ViewportRead, 0, 0, VIEWPORT_READ_DETAIL, vp, vp, 1.0, 0.0)?;
}

pub fn snapshotRects(alloc: std.mem.Allocator, scene: auto, ids: []const Id): ManagedVec<RectSnapshot> ! RaiiColError {
    let out = ManagedVec<RectSnapshot>.init(alloc);
    out.reserve(ids.len)?;
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        const id = ids[i];
        if (id.isNone()) continue;
        let dup = false;
        let k: usize = 0;
        while (k < out.len) : (k += 1) { if (out.asSlice()[k].id.eql(id)) { dup = true; break; } }
        if (dup) continue;
        const ix = scene.view.decl.find(id) ?? continue;
        const u: usize = ix as usize;
        if (u >= scene.enc_shown.presented.len || u >= scene.enc_shown.id.len || !scene.enc_shown.id.asSlice()[u].eql(id)) continue;
        out.push(RectSnapshot{ id: id, node: ix, rect: scene.enc_shown.presented.asSlice()[u] })?;
    }
    return out;
}

pub fn lintLayoutInvariance(
    alloc: std.mem.Allocator, before: []const RectSnapshot, after: []const RectSnapshot,
    tol_pt: f32, out: *LintReport,
): void ! RaiiColError {
    const tol = nonnegF32(tol_pt);
    let used = ManagedVec<bool>.init(alloc);
    used.reserve(after.len)?;
    let u: usize = 0;
    while (u < after.len) : (u += 1) { used.appendAssumeCapacity(false); }
    let first_unused: usize = 0;
    let bi: usize = 0;
    while (bi < before.len) : (bi += 1) {
        const b = before[bi];
        let match_ix: usize? = null;
        let j = first_unused;
        while (j < after.len) : (j += 1) {
            if (!used.asSlice()[j] && after[j].id.eql(b.id)) { match_ix = j; break; }
        }
        const ai = match_ix ?? continue;
        used.asMutSlice()[ai] = true;
        while (first_unused < after.len && used.asSlice()[first_unused]) { first_unused += 1; }
        const a = after[ai];
        const rb = b.rect;
        const ra = a.rect;
        if (!finiteRect(rb) || !finiteRect(ra)) {
            llPush(alloc, out, LayoutRule.HoverLayoutShift, a.node as usize, b.node as usize, "presented rect contains non-finite coordinates", ra, rb, std.math.nan(f32), tol)?;
            continue;
        }
        const dx = absF32(ra.x - rb.x);
        const dy = absF32(ra.y - rb.y);
        const dw = absF32(ra.w - rb.w);
        const dh = absF32(ra.h - rb.h);
        if (!(dx <= tol && dy <= tol && dw <= tol && dh <= tol)) {
            const shift = maxF32(maxF32(dx, dy), maxF32(dw, dh));
            llPush(alloc, out, LayoutRule.HoverLayoutShift, a.node as usize, b.node as usize, "presented rect shifted beyond invariance tolerance", ra, rb, shift, tol)?;
        }
    }
}

/// Runs `auditFrame` against `fb` plus all slab layout caliper invariant checks.
pub fn lintLayoutFrame(
    alloc: std.mem.Allocator, scene: auto, fb: &FrameBuffers, cfg: LayoutLintConfig,
): LintReport ! RaiiColError {
    const d = &scene.view.decl;
    const l = &scene.laid;
    const s = &scene.enc_shown;
    const vp = if (cfg.viewport.w > 0.0 && cfg.viewport.h > 0.0) cfg.viewport else scene.viewport();
    const eff_cfg = LayoutLintConfig{
        viewport: vp, theme: cfg.theme, check_viewport_read: cfg.check_viewport_read,
        check_text_below_6pt: cfg.check_text_below_6pt, flags: cfg.flags,
        pad_tol_pt: cfg.pad_tol_pt, min_pill_edge_pt: cfg.min_pill_edge_pt,
        pill_min_pt: cfg.pill_min_pt, pill_max_w_pt: cfg.pill_max_w_pt, pill_max_h_pt: cfg.pill_max_h_pt,
        left_row_min_w_pt: cfg.left_row_min_w_pt, inline_row_max_h_pt: cfg.inline_row_max_h_pt,
        row_align_tol_pt: cfg.row_align_tol_pt, overflow_tol_pt: cfg.overflow_tol_pt,
        overlap_area_tol: cfg.overlap_area_tol, min_hit_pt: cfg.min_hit_pt,
    };
    let out = LintReport.init(alloc);
    if (eff_cfg.check_viewport_read && scene.readsViewport()) {
        llPush(alloc, *out, LayoutRule.ViewportRead, 0, 0, VIEWPORT_READ_DETAIL, vp, vp, 1.0, 0.0)?;
    }
    llCheckCanvasOverflow(alloc, d, s, *out)?;
    const n = d.len();
    let a: usize = 0;
    while (a < n) : (a += 1) {
        if (d.id.asSlice()[a].isNone()) continue;
        let b = a + 1;
        while (b < n) : (b += 1) {
            if (d.parent.asSlice()[a] == d.parent.asSlice()[b] && d.id.asSlice()[a].eql(d.id.asSlice()[b])) {
                llPush(alloc, *out, LayoutRule.DuplicateSiblingKey, a, b, "duplicate sibling key under the same parent container", s.presented.asSlice()[a], s.presented.asSlice()[b], 0.0, 0.0)?;
            }
        }
    }
    const marks = llInheritedMarks(alloc, d, n)?;
    let items = ManagedVec<AuditItem>.init(alloc);
    let ref_bufs = ManagedVec<OwnedStr>.init(alloc);
    let par_bufs = ManagedVec<OwnedStr>.init(alloc);
    items.reserve(n)?;
    ref_bufs.reserve(n)?;
    par_bufs.reserve(n)?;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        let rb = OwnedStr.init(alloc);
        rb.appendFmt("n:{}", .{i})?;
        ref_bufs.push(move rb)?;
        let pb = OwnedStr.init(alloc);
        const p = d.parent.asSlice()[i];
        if (p != NO_NODE) pb.appendFmt("n:{}", .{p})?;
        par_bufs.push(move pb)?;
    }
    i = 0;
    while (i < n) : (i += 1) {
        const vis_r = if (effAlpha(s, i) > 0.02) llVisibleRect(s.presented.asSlice()[i], s.clip.asSlice()[i]) else Rect.zero();
        const dis = (marks.asSlice()[i] & LL_DISABLED) != 0;
        const deco = (marks.asSlice()[i] & LL_DECORATIVE) != 0;
        let is_btn = false;
        switch (d.kind.asSlice()[i]) { .Button => is_btn = true, else => {}, }
        items.push(AuditItem{
            ref_id: ref_bufs.asSlice()[i].asSlice(),
            parent_ref: par_bufs.asSlice()[i].asSlice(),
            rect: vis_r,
            layer: if (s.style.asSlice()[i].overlay) 1 else 0,
            interactive: is_btn && !dis && !deco && vis_r.w > 0.0 && vis_r.h > 0.0,
        })?;
    }
    let audit_rep = AuditReport.init(alloc);
    const empty_adv: [0]f32 = [];
    auditFrame(alloc, fb, empty_adv[0..0], items.asSlice(), AuditConfig{
        viewport: vp, text_overflow_tol: eff_cfg.overflow_tol_pt, overlap_area_tol: eff_cfg.overlap_area_tol,
    }, *audit_rep)?;
    const aws = audit_rep.asSlice();
    let wi: usize = 0;
    while (wi < aws.len) : (wi += 1) {
        const aw = aws[wi];
        const r_id = aw.refIdSlice();
        const is_node_ref = r_id.len > 2 && r_id[0] == 'n' && r_id[1] == ':';
        const node = if (is_node_ref) llParseNodeRef(r_id) else 0;
        const rule = if (aw.kind == AuditKind.SiblingOverlap) LayoutRule.SiblingOverlap else LayoutRule{ .AuditDefect = aw.kind };
        if (is_node_ref) {
            llPush(alloc, *out, rule, node, node, aw.detailSlice(), aw.rect, aw.limit_rect, 0.0, 0.0)?;
        } else {
            let det = OwnedStr.init(alloc);
            det.appendSlice(r_id)?;
            det.appendSlice(": ")?;
            det.appendSlice(aw.detailSlice())?;
            llPush(alloc, *out, rule, node, node, det.asSlice(), aw.rect, aw.limit_rect, 0.0, 0.0)?;
        }
    }
    // Direct layout sibling overlap inside Row / Col / Grid containers
    let p: usize = 0;
    while (p < n) : (p += 1) {
        let is_rcg = false;
        switch (d.kind.asSlice()[p]) { .Row, .Col, .Grid => is_rcg = true, else => {}, }
        if (!is_rcg) continue;
        const end: usize = d.end_idx.asSlice()[p] as usize;
        let ia = p + 1;
        while (ia < end && ia < n) {
            const next_a_raw: usize = d.end_idx.asSlice()[ia] as usize;
            const next_a = if (next_a_raw > ia) next_a_raw else (ia + 1);
            const ra = items.asSlice()[ia].rect;
            if (ra.w > 0.0 && ra.h > 0.0 && (marks.asSlice()[ia] & LL_DECORATIVE) == 0) {
                let ib = next_a;
                while (ib < end && ib < n) {
                    const rb = items.asSlice()[ib].rect;
                    const same_layer = items.asSlice()[ia].layer == items.asSlice()[ib].layer;
                    const both_audit = items.asSlice()[ia].interactive && items.asSlice()[ib].interactive && same_layer;
                    if (!both_audit && same_layer && rb.w > 0.0 && rb.h > 0.0 && (marks.asSlice()[ib] & LL_DECORATIVE) == 0) {
                        const iv = rectIntersect(ra, rb);
                        if (iv.w * iv.h > eff_cfg.overlap_area_tol) {
                            llPush(alloc, *out, LayoutRule.SiblingOverlap, ia, ib, "direct layout siblings overlap", iv, rb, iv.w * iv.h, eff_cfg.overlap_area_tol)?;
                        }
                    }
                    const next_b_raw: usize = d.end_idx.asSlice()[ib] as usize;
                    ib = if (next_b_raw > ib) next_b_raw else (ib + 1);
                }
            }
            ia = next_a;
        }
    }
    llCheckPills(alloc, d, l, s, scene.view.fields.asSlice(), marks.asSlice(), eff_cfg, *out)?;
    llCheckRowsAndLeaves(alloc, d, l, s, scene.view.fields.asSlice(), marks.asSlice(), eff_cfg, *out)?;
    if ((eff_cfg.flags & LINT_NO_SQUIRCLE_CLIP) == 0) llCheckSquircleClips(alloc, d, s, *out)?;
    if ((eff_cfg.flags & LINT_CONCENTRIC_RADIUS) != 0) llCheckConcentricRadius(alloc, d, s, marks.asSlice(), *out)?;
    if ((eff_cfg.flags & LINT_REDUNDANT_OVERDRAW) != 0) llCheckRedundantOverdraw(alloc, fb, vp, *out)?;
    if ((eff_cfg.flags & LINT_FOCUS_IN_HIDDEN_FADE) != 0) llCheckFocusNodeFade(alloc, d, s, scene.focused, *out)?;
    // Cleanup temporary OwnedStr buffers before returning
    let ri: usize = 0;
    while (ri < ref_bufs.len) : (ri += 1) {
        ref_bufs.asMutSlice()[ri].deinit();
        par_bufs.asMutSlice()[ri].deinit();
    }
    return out;
}

/// Encodes `scene`'s current frame via `encodeGpu` and runs all `auditFrame` + slab layout caliper checks.
pub fn lintLayout(
    alloc: std.mem.Allocator, scene: auto, cfg: LayoutLintConfig,
): LintReport ! RaiiColError {
    let fb = FrameBuffers.empty(alloc);
    ensureFrameBuffersFor(*fb, &scene.enc_decl, &scene.enc_shown)?;
    encodeGpu(alloc, &scene.enc_decl, &scene.enc_shown, cfg.theme, *fb);
    return lintLayoutFrame(alloc, scene, &fb, cfg);
}
