// Origin: Ported from _ref/blood/pkg/ui/inspect/audit.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Pure layout auditor over encoded GPU `FrameBuffers`, external `IconRun` slices, pre-measured
// `TextRun` advances, scrollable `AuditPane` feather bands, and semantic `AuditItem` hit geometry.
// Zero host calls and zero heap allocations on clean frames.

import std from "std";
import { ManagedVec, OwnedStr, RaiiColError } from "cap:col";
import {
    CAP_DASH, CAP_ROUND, ClipRect, Color, FrameBuffers, ICON_CLIP_INDEX, ICON_KIND_MASK,
    ICON_OVERLAY, ICON_PREWARM, IMAGE_CLIP_INDEX, IconRun, NO_CLIP, QUAD_CLIP_INDEX, QUAD_FROST,
    QUAD_OVERLAY, QUAD_RECT, QUAD_VIBRANCY, QuadInst, RUN_BANDED, RUN_CLIP_INDEX, Rect,
    STROKE_ARC, StrokeInst, TextRun, absF32, clamp01, finiteRect, isFiniteF32, isNoClip, maxF32,
    minF32, nonnegF32, srgbU8ToLinearF32, textRunIsWrapped,
} from "../gpu/abi.cp";
import { isMaterialKind } from "../gpu/paint.cp";
import { Font } from "../style.cp";
import { OutlineText } from "../host/outlineText.cp";

// --- Audit Defect Taxonomy, Configuration & Descriptors ---

/// Layout defect categories detected from emitted GPU instances and semantic control geometry.
pub enum AuditKind: u8 {
    ClipViolation = 0,
    UnscrolledTopFade = 1,
    UnscrolledBottomFade = 2,
    ZeroSizeDraw = 3,
    TextOverflow = 4,
    OffscreenSelection = 5,
    SiblingOverlap = 6,
    NonFiniteDraw = 7,
    DuplicateRef = 8,

    fn slug(): string {
        switch (_) {
            .ClipViolation => return "clip_violation",
            .UnscrolledTopFade => return "unscrolled_top_fade",
            .UnscrolledBottomFade => return "unscrolled_bottom_fade",
            .ZeroSizeDraw => return "zero_size_draw",
            .TextOverflow => return "text_overflow",
            .OffscreenSelection => return "offscreen_selection",
            .SiblingOverlap => return "sibling_overlap",
            .NonFiniteDraw => return "non_finite_draw",
            .DuplicateRef => return "duplicate_ref",
        }
    }
}

/// One detected layout warning naming the offending element or draw buffer entry and its bounds.
pub struct AuditWarning {
    kind: AuditKind = AuditKind.ClipViolation,
    ref_id: OwnedStr,
    detail: OwnedStr,
    rect: Rect = Rect{},
    limit_rect: Rect = Rect{},

    static fn init(
        alloc: std.mem.Allocator, kind: AuditKind, ref_id: []const u8,
        detail: []const u8, rect: Rect, limit_rect: Rect,
    ): AuditWarning ! RaiiColError {
        let r_id = OwnedStr.init(alloc);
        r_id.appendSlice(ref_id)?;
        let det = OwnedStr.init(alloc);
        det.appendSlice(detail)?;
        return AuditWarning{
            kind: kind,
            ref_id: move r_id,
            detail: move det,
            rect: rect,
            limit_rect: limit_rect,
        };
    }

    fn refIdSlice(): []const u8 { return _.ref_id.asSlice(); }
    fn detailSlice(): []const u8 { return _.detail.asSlice(); }
    fn deinit(*_) { _.ref_id.deinit(); _.detail.deinit(); }
    ~init() { _.deinit(); }
}

/// Semantic element descriptor passed alongside GPU buffers for selection and overlap checks.
pub struct AuditItem {
    ref_id: []const u8 = "",
    parent_ref: []const u8 = "",
    rect: Rect = Rect{},
    layer: u8 = 0,
    interactive: bool = true,
    selected: bool = false,
}

/// Viewport and tolerance parameters for `auditFramePanes`.
pub struct AuditConfig {
    viewport: Rect = Rect{},
    clip_tol: f32 = 0.5,
    text_overflow_tol: f32 = 1.5,
    overlap_area_tol: f32 = 1.0,
    check_all_text_runs: bool = false,
}

/// Sentinel owner index marking a draw or item as unowned chrome in `auditFramePanes`.
pub const NO_AUDIT_PANE: i32 = -1;

/// One scrollable pane's presented bounds, offset, known scroll maximum, and feather bands.
pub struct AuditPane {
    id: u64 = 0,
    layer: u8 = 0,
    clip: Rect = Rect{},
    crisp: Rect = Rect{},
    scroll_y: f32 = 0.0,
    max_scroll_y: f32? = null,
    top_fade_h: f32 = 0.0,
    bottom_fade_h: f32 = 0.0,
}

/// Helper container holding `ManagedVec<AuditWarning>` with clean RAII element teardown.
pub struct AuditReport {
    items: ManagedVec<AuditWarning>,

    static fn init(alloc: std.mem.Allocator): AuditReport {
        return AuditReport{ items: ManagedVec<AuditWarning>.init(alloc) };
    }

    fn len(): usize { return _.items.len; }
    fn isEmpty(): bool { return _.items.len == 0; }
    fn asSlice(): []const AuditWarning { return _.items.asSlice(); }

    fn countKind(target: AuditKind): usize {
        let c: usize = 0;
        const s = _.items.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].kind == target) c += 1; }
        return c;
    }

    fn clear(*_) {
        let s = _.items.asMutSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { s[i].deinit(); }
        _.items.clearRetainingCapacity();
    }

    fn deinit(*_) {
        _.clear();
        _.items.deinit();
    }
    ~init() { _.deinit(); }
}

// --- Geometry, Visibility & Helper Predicates ---

const ALIGN_MASK: u8 = 3;
const ALIGN_OVERLAY: u8 = 128;
const VISIBLE_ALPHA_EPS: f32 = 0.004;
const SHADOW_BLUR_EPS: f32 = 0.01;
const SHADOW_ALPHA_EPS: f32 = 0.001;

/// Returns the intersection of `a` and `b`, or `Rect.zero()` when disjoint or non-finite.
pub fn rectIntersect(a: Rect, b: Rect): Rect {
    if (!finiteRect(a) || !finiteRect(b) || !(a.w > 0.0 && a.h > 0.0 && b.w > 0.0 && b.h > 0.0)) {
        return Rect.zero();
    }
    const x0 = maxF32(a.x, b.x);
    const y0 = maxF32(a.y, b.y);
    const x1 = minF32(a.right(), b.right());
    const y1 = minF32(a.bottom(), b.bottom());
    const w = x1 - x0;
    const h = y1 - y0;
    return if (isFiniteF32(w) && isFiniteF32(h) && w > 0.0 && h > 0.0) Rect.init(x0, y0, w, h) else Rect.zero();
}

@inline fn auditRect4(v: [4]f32): Rect { return Rect.init(v[0], v[1], v[2], v[3]); }

fn auditResolveClip(raw: [4]f32, indexed: bool, cix: usize, clips: []const ClipRect): Rect? {
    if (!indexed) return auditRect4(raw);
    return if (cix < clips.len) auditRect4(clips[cix].rect) else null;
}

@inline fn auditClipLane0Usize(raw: [4]f32): usize {
    const bits: u32 = @bitCast(raw[0]);
    return bits as usize;
}

fn auditClipIsFull(c: Rect, vp: Rect): bool {
    return isNoClip(c)
        || (absF32(c.x - vp.x) <= 0.5 && absF32(c.y - vp.y) <= 0.5
            && absF32(c.w - vp.w) <= 1.0 && absF32(c.h - vp.h) <= 1.0);
}

fn auditViolates(r: Rect, lim: Rect, tol: f32): bool {
    if (!finiteRect(r)) return true;
    if (lim.w <= 0.0 || lim.h <= 0.0) return false;
    return r.x < lim.x - tol || r.y < lim.y - tol
        || r.right() > lim.right() + tol || r.bottom() > lim.bottom() + tol;
}

fn auditOwnerPane(ix: usize, owners: []const i32, pane_len: usize): usize? {
    if (ix >= owners.len) return null;
    const raw = owners[ix];
    if (raw < 0) return null;
    const pi: usize = raw as usize;
    return if (pi < pane_len) pi else null;
}

fn auditSpanInBounds(byte_off: u32, byte_len: u32, text_len: usize): bool {
    return text_len == 0 || ((byte_off as usize) + (byte_len as usize) <= text_len);
}

fn auditQuadVisible(q: QuadInst): bool {
    const fill_a: f32 = @floatCast(q.fill[3]);
    const rim_a: f32 = @floatCast(q.second_ink[3]);
    const frost_a: f32 = @floatCast(q.border[3]);
    const sh0: f32 = @floatCast(q.shadow[0]);
    const sh3: f32 = @floatCast(q.shadow[3]);
    const shadow_vis = q.kind == QUAD_RECT && sh0 > SHADOW_BLUR_EPS && sh3 > SHADOW_ALPHA_EPS;
    const mat_vis = isMaterialKind(q.kind);
    return q.kind != QUAD_VIBRANCY
        && (fill_a > VISIBLE_ALPHA_EPS || rim_a > VISIBLE_ALPHA_EPS
            || ((q.flags & QUAD_FROST) != 0 && frost_a > VISIBLE_ALPHA_EPS)
            || shadow_vis || mat_vis);
}

fn auditStrokeFinite(st: StrokeInst): bool {
    const a0: f32 = @floatCast(st.arc[0]);
    const a1: f32 = @floatCast(st.arc[1]);
    const a2: f32 = @floatCast(st.arc[2]);
    const a3: f32 = @floatCast(st.arc[3]);
    const k0: f32 = @floatCast(st.ink[0]);
    const k1: f32 = @floatCast(st.ink[1]);
    const k2: f32 = @floatCast(st.ink[2]);
    const k3: f32 = @floatCast(st.ink[3]);
    return isFiniteF32(st.ctrl[0]) && isFiniteF32(st.ctrl[1]) && isFiniteF32(st.ctrl[2]) && isFiniteF32(st.ctrl[3])
        && isFiniteF32(st.end_w[0]) && isFiniteF32(st.end_w[1]) && isFiniteF32(st.end_w[2]) && isFiniteF32(st.end_w[3])
        && isFiniteF32(a0) && isFiniteF32(a1) && isFiniteF32(a2) && isFiniteF32(a3)
        && isFiniteF32(k0) && isFiniteF32(k1) && isFiniteF32(k2) && isFiniteF32(k3);
}

fn auditIsAncestor(items: []const AuditItem, ancestor_id: []const u8, start_parent: []const u8): bool {
    if (ancestor_id.len == 0 || start_parent.len == 0) return false;
    let cur = start_parent;
    let steps: usize = 0;
    while (cur.len > 0 && steps <= items.len) : (steps += 1) {
        if (std.mem.eql(u8, cur, ancestor_id)) return true;
        let next: []const u8 = "";
        let k: usize = 0;
        while (k < items.len) : (k += 1) {
            if (std.mem.eql(u8, items[k].ref_id, cur)) {
                next = items[k].parent_ref;
                break;
            }
        }
        cur = next;
    }
    return false;
}

fn pushWarn(
    alloc: std.mem.Allocator, out: *AuditReport, kind: AuditKind,
    ref_id: []const u8, detail: []const u8, rect: Rect, limit_rect: Rect,
): void ! RaiiColError {
    const w = AuditWarning.init(alloc, kind, ref_id, detail, rect, limit_rect)?;
    out.items.push(move w)?;
}

fn formatIndexedRef(buf: *[64]u8, prefix: []const u8, ix: usize): []const u8 {
    let n: usize = 0;
    let i: usize = 0;
    while (i < prefix.len && n < 40) : (i += 1) {
        buf.*[n] = prefix[i];
        n += 1;
    }
    buf.*[n] = ':';
    n += 1;
    if (ix == 0) {
        buf.*[n] = '0';
        return buf.*[0 .. n + 1];
    }
    let tmp: [24]u8 = [0; 24];
    let dn: usize = 0;
    let v = ix;
    while (v > 0) {
        tmp[dn] = ('0' as u8) + ((v % 10) as u8);
        v /= 10;
        dn += 1;
    }
    let k: usize = 0;
    while (k < dn && n < 64) : (k += 1) {
        buf.*[n] = tmp[dn - 1 - k];
        n += 1;
    }
    return buf.*[0..n];
}

fn pushIndexedWarn(
    alloc: std.mem.Allocator, out: *AuditReport, kind: AuditKind,
    prefix: []const u8, ix: usize, detail: []const u8, rect: Rect, limit_rect: Rect,
): void ! RaiiColError {
    let buf: [64]u8 = [0; 64];
    const ref_s = formatIndexedRef(*buf, prefix, ix);
    pushWarn(alloc, out, kind, ref_s, detail, rect, limit_rect)?;
}

fn auditCheckFade(
    alloc: std.mem.Allocator, r: Rect, vis: Rect, band: Rect, scroll_y: f32,
    max_scroll_y: f32?, top_fade_h: f32, bottom_fade_h: f32,
    prefix: []const u8, ix: usize, out: *AuditReport,
): void ! RaiiColError {
    if (!finiteRect(band) || !(band.w > 0.0 && band.h > 0.0) || !isFiniteF32(scroll_y)) return;
    const pv = rectIntersect(vis, band);
    if (!(pv.w > 0.0 && pv.h > 0.0)) return;
    if (isFiniteF32(top_fade_h) && top_fade_h > 0.0 && scroll_y <= 0.0) {
        if (pv.bottom() > band.y + 0.5 && pv.y < band.y + top_fade_h - 0.5) {
            const lim = Rect.init(band.x, band.y + top_fade_h, band.w, nonnegF32(band.h - top_fade_h));
            pushIndexedWarn(alloc, out, AuditKind.UnscrolledTopFade, prefix, ix, "top edge sits inside unscrolled top feather band", r, lim)?;
        }
    }
    if (isFiniteF32(bottom_fade_h) && bottom_fade_h > 0.0) {
        if (m := max_scroll_y) {
            if (isFiniteF32(m)) {
                const max_y = nonnegF32(m);
                if (scroll_y >= max_y && pv.y < band.bottom() - 0.5 && pv.bottom() > band.bottom() - bottom_fade_h + 0.5) {
                    const lim = Rect.init(band.x, band.y, band.w, nonnegF32(band.h - bottom_fade_h));
                    pushIndexedWarn(alloc, out, AuditKind.UnscrolledBottomFade, prefix, ix, "bottom edge sits inside bottom feather band at scroll end", r, lim)?;
                }
            }
        }
    }
}

fn auditCheckBox(
    alloc: std.mem.Allocator, r: Rect, c: Rect, overlay: bool,
    prefix: []const u8, ix: usize, panes: []const AuditPane, owner: usize?,
    cfg: AuditConfig, out: *AuditReport,
): void ! RaiiColError {
    if (!finiteRect(r) || !finiteRect(c)) {
        pushIndexedWarn(alloc, out, AuditKind.NonFiniteDraw, prefix, ix, "non-finite draw or clip coordinate", r, cfg.viewport)?;
        return;
    }
    if (!(r.w > 0.0 && r.h > 0.0)) {
        pushIndexedWarn(alloc, out, AuditKind.ZeroSizeDraw, prefix, ix, "degenerate zero-size draw instance", r, cfg.viewport)?;
        return;
    }
    let vis = Rect.zero();
    if (auditClipIsFull(c, cfg.viewport)) {
        if (auditViolates(r, cfg.viewport, cfg.clip_tol)) {
            pushIndexedWarn(alloc, out, AuditKind.ClipViolation, prefix, ix, "unclipped draw spills outside viewport", r, cfg.viewport)?;
        }
        vis = if (isNoClip(c)) r else rectIntersect(r, c);
    } else if (c.w > 0.0 && c.h > 0.0) {
        const iv = rectIntersect(r, c);
        if (iv.w > 0.0 && iv.h > 0.0 && auditViolates(iv, cfg.viewport, cfg.clip_tol)) {
            pushIndexedWarn(alloc, out, AuditKind.ClipViolation, prefix, ix, "clipped draw escapes viewport bounds", iv, cfg.viewport)?;
        }
        vis = iv;
    }
    if (!(vis.w > 0.0 && vis.h > 0.0)) return;
    const layer: u8 = if (overlay) 1 else 0;
    if (pi := owner) {
        const pane = panes[pi];
        if (pane.layer == layer) {
            auditCheckFade(alloc, r, vis, pane.clip, pane.scroll_y, pane.max_scroll_y, pane.top_fade_h, pane.bottom_fade_h, prefix, ix, out)?;
        }
    }
}

fn auditIcons(
    alloc: std.mem.Allocator, icons: []const IconRun, clips: []const ClipRect,
    text_len: usize, panes: []const AuditPane, owners: []const i32,
    cfg: AuditConfig, out: *AuditReport,
): void ! RaiiColError {
    let i: usize = 0;
    while (i < icons.len) : (i += 1) {
        const ic = icons[i];
        if ((ic.kind & ICON_KIND_MASK) != ICON_PREWARM && ic.byte_len > 0 && ic.rgba[3] > 0 && auditSpanInBounds(ic.byte_off, ic.byte_len, text_len)) {
            const c_opt = auditResolveClip(ic.clip, (ic.kind & ICON_CLIP_INDEX) != 0, auditClipLane0Usize(ic.clip), clips);
            if (c := c_opt) {
                auditCheckBox(alloc, auditRect4(ic.rect), c, (ic.kind & ICON_OVERLAY) != 0, "icon", i, panes, auditOwnerPane(i, owners, panes.len), cfg, out)?;
            }
        }
    }
}

fn auditSelectionLimit(it: AuditItem, idx: usize, panes: []const AuditPane, item_pane: []const i32, cfg: AuditConfig): Rect {
    if (pi := auditOwnerPane(idx, item_pane, panes.len)) {
        const pane = panes[pi];
        if (pane.layer != it.layer) return cfg.viewport;
        if (pane.crisp.w > 0.0 && pane.crisp.h > 0.0) return pane.crisp;
        if (pane.clip.w > 0.0 && pane.clip.h > 0.0) return pane.clip;
        return cfg.viewport;
    }
    return cfg.viewport;
}

fn auditItemVisible(it: AuditItem, idx: usize, panes: []const AuditPane, item_pane: []const i32): Rect {
    if (pi := auditOwnerPane(idx, item_pane, panes.len)) {
        const pane = panes[pi];
        if (pane.layer != it.layer || isNoClip(pane.clip)) return it.rect;
        if (pane.clip.w > 0.0 && pane.clip.h > 0.0) return rectIntersect(it.rect, pane.clip);
        return Rect.zero();
    }
    return it.rect;
}

// --- Primary Single-Pass Frame & Pane Auditor (`auditFramePanes`) ---

/// Audits `fb` (`quads`, `runs`, `icons`, `images`, `strokes`), `extra_icons`, `run_advances`
/// (advance width in pt per `fb.runs` entry, or empty to skip `TextOverflow`), and `items`
/// in a single pass with explicit per-entry pane indices into `panes` (`NO_AUDIT_PANE` = unowned).
/// Performs zero heap allocations on clean frames.
pub fn auditFramePanes(
    alloc: std.mem.Allocator,
    fb: &FrameBuffers,
    extra_icons: []const IconRun,
    run_advances: []const f32,
    items: []const AuditItem,
    panes: []const AuditPane,
    quad_pane: []const i32,
    icon_pane: []const i32,
    extra_icon_pane: []const i32,
    image_pane: []const i32,
    run_pane: []const i32,
    item_pane: []const i32,
    cfg: AuditConfig,
    out: *AuditReport,
): void ! RaiiColError {
    const clips = fb.clips.asSlice();
    const text_len = fb.text.len;
    const quads = fb.quads.asSlice();
    let qi: usize = 0;
    while (qi < quads.len) : (qi += 1) {
        const q = quads[qi];
        if (auditQuadVisible(q)) {
            const c_opt = auditResolveClip(q.clip, (q.flags & QUAD_CLIP_INDEX) != 0, (q.flags >> 16) as usize, clips);
            if (c := c_opt) {
                auditCheckBox(alloc, auditRect4(q.rect), c, (q.flags & QUAD_OVERLAY) != 0, "quad", qi, panes, auditOwnerPane(qi, quad_pane, panes.len), cfg, out)?;
            }
        }
    }
    auditIcons(alloc, fb.icons.asSlice(), clips, text_len, panes, icon_pane, cfg, out)?;
    auditIcons(alloc, extra_icons, clips, 0, panes, extra_icon_pane, cfg, out)?;
    const images = fb.images.asSlice();
    let ii: usize = 0;
    while (ii < images.len) : (ii += 1) {
        const im = images[ii];
        const tint_a: f32 = @floatCast(im.tint[3]);
        if (tint_a > VISIBLE_ALPHA_EPS) {
            const c_opt = auditResolveClip(im.clip, (im.flags & IMAGE_CLIP_INDEX) != 0, (im.flags >> 16) as usize, clips);
            if (c := c_opt) {
                auditCheckBox(alloc, auditRect4(im.rect), c, (im.flags & QUAD_OVERLAY) != 0, "image", ii, panes, auditOwnerPane(ii, image_pane, panes.len), cfg, out)?;
            }
        }
    }
    const strokes = fb.strokes.asSlice();
    let si: usize = 0;
    while (si < strokes.len) : (si += 1) {
        const st = strokes[si];
        if (!auditStrokeFinite(st)) {
            pushIndexedWarn(alloc, out, AuditKind.NonFiniteDraw, "stroke", si, "non-finite stroke coordinate or ink", Rect.zero(), cfg.viewport)?;
        } else {
            const ink_a: f32 = @floatCast(st.ink[3]);
            const hw = st.end_w[2];
            if (ink_a > VISIBLE_ALPHA_EPS && !(hw > 0.0)) {
                pushIndexedWarn(alloc, out, AuditKind.ZeroSizeDraw, "stroke", si, "degenerate zero-width visible stroke", Rect.init(st.ctrl[0], st.ctrl[1], 0.0, 0.0), cfg.viewport)?;
            }
        }
    }
    const runs = fb.runs.asSlice();
    let ri: usize = 0;
    while (ri < runs.len) : (ri += 1) {
        const tr = runs[ri];
        if (tr.byte_len > 0 && tr.rgba[3] > 0 && auditSpanInBounds(tr.byte_off, tr.byte_len, text_len)) {
            const base = auditRect4(tr.rect);
            const r = Rect.init(base.x + tr.shift[0], base.y + tr.shift[1], base.w, base.h);
            const indexed = (tr.align_bits & RUN_CLIP_INDEX) != 0;
            const banded = indexed && (tr.align_bits & RUN_BANDED) != 0;
            const cix = auditClipLane0Usize(tr.clip);
            const c_opt: Rect? = if (banded && cix == (NO_CLIP as usize)) Rect.zero() else auditResolveClip(tr.clip, indexed, cix, clips);
            if (c := c_opt) {
                const ov = (tr.align_bits & ALIGN_OVERLAY) != 0;
                auditCheckBox(alloc, r, c, ov, "run", ri, panes, auditOwnerPane(ri, run_pane, panes.len), cfg, out)?;
                if (finiteRect(r) && r.w > 0.0 && r.h > 0.0 && ri < run_advances.len) {
                    const size_pt: f32 = (tr.size_milli as f32) / 64.0;
                    const single_line = !textRunIsWrapped(tr.align_bits, size_pt, r.h);
                    const align_base: u8 = tr.align_bits & ALIGN_MASK;
                    const hscroll_input = c.w > 0.0 && r.w > c.w + 4.0;
                    const check_overflow = single_line && !hscroll_input && (cfg.check_all_text_runs || align_base != 0 || r.w <= 20.0);
                    const adv = run_advances[ri];
                    if (!isFiniteF32(adv)) {
                        pushIndexedWarn(alloc, out, AuditKind.NonFiniteDraw, "run", ri, "non-finite text run advance", r, cfg.viewport)?;
                    } else if (check_overflow && adv > r.w + cfg.text_overflow_tol) {
                        pushIndexedWarn(alloc, out, AuditKind.TextOverflow, "run", ri, "single-line text advance exceeds run width", Rect.init(r.x, r.y, adv, r.h), r)?;
                    }
                }
            }
        }
    }
    let idx: usize = 0;
    while (idx < items.len) : (idx += 1) {
        const it = items[idx];
        if (it.selected) {
            const vp = auditSelectionLimit(it, idx, panes, item_pane, cfg);
            if (auditViolates(it.rect, vp, cfg.clip_tol)) {
                pushWarn(alloc, out, AuditKind.OffscreenSelection, it.ref_id, "selected item falls outside crisp viewport", it.rect, vp)?;
            }
        }
    }
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        const a = items[i];
        const ar = auditItemVisible(a, i, panes, item_pane);
        let j = i + 1;
        while (j < items.len) : (j += 1) {
            const b = items[j];
            if (a.layer == b.layer && a.ref_id.len > 0 && std.mem.eql(u8, a.ref_id, b.ref_id)) {
                pushWarn(alloc, out, AuditKind.DuplicateRef, a.ref_id, "duplicate semantic ref_id on same layer", a.rect, b.rect)?;
            }
            if (a.interactive && b.interactive && a.layer == b.layer && ar.w > 0.0 && ar.h > 0.0) {
                const br = auditItemVisible(b, j, panes, item_pane);
                if (br.w > 0.0 && br.h > 0.0 && ar.x < br.right() && br.x < ar.right() && ar.y < br.bottom() && br.y < ar.bottom()) {
                    const inter = rectIntersect(ar, br);
                    if (inter.w * inter.h > cfg.overlap_area_tol) {
                        const nested = auditIsAncestor(items, b.ref_id, a.parent_ref) || auditIsAncestor(items, a.ref_id, b.parent_ref);
                        if (!nested) {
                            let det = OwnedStr.init(alloc);
                            det.appendSlice("interactive control overlaps ")?;
                            det.appendSlice(b.ref_id)?;
                            pushWarn(alloc, out, AuditKind.SiblingOverlap, a.ref_id, det.asSlice(), inter, b.rect)?;
                        }
                    }
                }
            }
        }
    }
}

/// Computes single-line advance widths per `fb.runs` entry using deterministic `OutlineText`.
pub fn computeRunAdvances(alloc: std.mem.Allocator, fb: &FrameBuffers, text: OutlineText): ManagedVec<f32> ! RaiiColError {
    const runs = fb.runs.asSlice();
    const bytes = fb.text.asSlice();
    let out = ManagedVec<f32>.init(alloc);
    out.reserve(runs.len)?;
    let i: usize = 0;
    while (i < runs.len) : (i += 1) {
        const tr = runs[i];
        const size_pt: f32 = (tr.size_milli as f32) / 64.0;
        const font = Font.sized(size_pt, tr.face);
        const gm = text.measureLine(font, bytes, tr.byte_off, tr.byte_len);
        out.appendAssumeCapacity(gm.w);
    }
    return out;
}

/// Convenience wrapper auditing `fb` and `items` with no panes or extra icons.
pub fn auditFrame(
    alloc: std.mem.Allocator, fb: &FrameBuffers, run_advances: []const f32,
    items: []const AuditItem, cfg: AuditConfig, out: *AuditReport,
): void ! RaiiColError {
    const empty_icons: [0]IconRun = [];
    const empty_panes: [0]AuditPane = [];
    const empty_owners: [0]i32 = [];
    auditFramePanes(
        alloc, fb, empty_icons[0..0], run_advances, items, empty_panes[0..0],
        empty_owners[0..0], empty_owners[0..0], empty_owners[0..0], empty_owners[0..0],
        empty_owners[0..0], empty_owners[0..0], cfg, out,
    )?;
}

// --- Shared WCAG 2.1 Contrast, Pixel-Grid Sampling & Vector Hit-Coverage Math ---

/// Dimensions and format of an optional raw screenshot buffer passed to `lintContrastPixels`.
pub struct PixelGrid {
    width: u32 = 0,
    height: u32 = 0,
    stride: u32 = 0,
    px_per_pt: f32 = 1.0,
    bgra: bool = true,
}

/// Linear RGB sample averaged across sampled corner pixels.
pub struct RgbSample {
    r: f32 = 0.0,
    g: f32 = 0.0,
    b: f32 = 0.0,
}

/// Clipped, band-tagged triangle geometry for contrast occlusion evaluation.
pub struct ResolvedTri {
    x0: f32, y0: f32, x1: f32, y1: f32,
    ax: f32, ay: f32, bx: f32, by: f32, cx: f32, cy: f32,
    aa: f32, ab: f32, ac: f32, band: u8, overlay: bool,
}

/// WCAG 2.1 contrast ratio `(L_hi + 0.05) / (L_lo + 0.05)` from linear RGB values in `[0, 1]`.
pub fn contrastRatioLinear(a_r: f32, a_g: f32, a_b: f32, b_r: f32, b_g: f32, b_b: f32): f32 {
    const la: f64 = 0.2126 * (clamp01(a_r) as f64) + 0.7152 * (clamp01(a_g) as f64) + 0.0722 * (clamp01(a_b) as f64);
    const lb: f64 = 0.2126 * (clamp01(b_r) as f64) + 0.7152 * (clamp01(b_g) as f64) + 0.0722 * (clamp01(b_b) as f64);
    const hi = if (la >= lb) la else lb;
    const lo = if (la >= lb) lb else la;
    return @floatCast((hi + 0.05) / (lo + 0.05));
}

@inline pub fn pointInAabb(x0: f32, y0: f32, x1: f32, y1: f32, px: f32, py: f32): bool {
    return px >= x0 && px <= x1 && py >= y0 && py <= y1;
}

/// Evaluates barycentric interpolated alpha of `tr` at `(px, py)`.
pub fn triAlphaAt(tr: ResolvedTri, px: f32, py: f32): f32 {
    if (!pointInAabb(tr.x0, tr.y0, tr.x1, tr.y1, px, py)) return 0.0;
    if (tr.aa <= 0.02 && tr.ab <= 0.02 && tr.ac <= 0.02) return 0.0;
    const ax: f64 = tr.ax as f64; const ay: f64 = tr.ay as f64;
    const bx: f64 = tr.bx as f64; const by: f64 = tr.by as f64;
    const cx: f64 = tr.cx as f64; const cy: f64 = tr.cy as f64;
    const area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
    if (!(area > 0.0 || area < 0.0) || !std.math.isFinite(area)) return 0.0;
    const x: f64 = px as f64; const y: f64 = py as f64;
    const wa = (bx - x) * (cy - y) - (by - y) * (cx - x);
    const wb = (cx - x) * (ay - y) - (cy - y) * (ax - x);
    const wc = (ax - x) * (by - y) - (ay - y) * (bx - x);
    if (area > 0.0) { if (wa < 0.0 || wb < 0.0 || wc < 0.0) return 0.0; }
    else { if (wa > 0.0 || wb > 0.0 || wc > 0.0) return 0.0; }
    const u = wa / area; const v = wb / area; const w = wc / area;
    if (!std.math.isFinite(u) || !std.math.isFinite(v) || !std.math.isFinite(w)) return 0.0;
    return clamp01(@floatCast(u * (tr.aa as f64) + v * (tr.ab as f64) + w * (tr.ac as f64)));
}

@inline fn clamp01F64(v: f64): f64 {
    return if (v < 0.0 || !std.math.isFinite(v)) 0.0 else if (v > 1.0) 1.0 else v;
}

struct BezierPt2 { x: f64 = 0.0, y: f64 = 0.0 }

fn bezierPoint(p0x: f64, p0y: f64, p1x: f64, p1y: f64, p2x: f64, p2y: f64, t: f64): BezierPt2 {
    const u = 1.0 - t;
    const w0 = u * u; const w1 = 2.0 * u * t; const w2 = t * t;
    return BezierPt2{ x: w0 * p0x + w1 * p1x + w2 * p2x, y: w0 * p0y + w1 * p1y + w2 * p2y };
}

fn bezierClosestT(px: f64, py: f64, p0x: f64, p0y: f64, p1x: f64, p1y: f64, p2x: f64, p2y: f64): f64 {
    let t: f64 = 0.5;
    let it: usize = 0;
    while (it < 5) : (it += 1) {
        const m = 1.0 - t;
        const dbx = 2.0 * m * (p1x - p0x) + 2.0 * t * (p2x - p1x);
        const dby = 2.0 * m * (p1y - p0y) + 2.0 * t * (p2y - p1y);
        const pt = bezierPoint(p0x, p0y, p1x, p1y, p2x, p2y, t);
        const denom = dbx * dbx + dby * dby + 1.0e-5;
        t = clamp01F64(t - ((pt.x - px) * dbx + (pt.y - py) * dby) / denom);
    }
    return t;
}

fn bezierSpeedInt(x: f64, d2: f64, eps: f64): f64 {
    const r = @sqrt(x * x + d2);
    let lt: f64 = 0.0;
    if (d2 > eps) {
        const ax = if (x < 0.0) -x else x;
        const sx: f64 = if (x > 0.0) 1.0 else if (x < 0.0) -1.0 else 0.0;
        const ratio = (ax + r) / @sqrt(d2);
        const clamped = if (ratio > 1.0) ratio else 1.0;
        lt = d2 * sx * @log(clamped);
    }
    return 0.5 * (x * r + lt);
}

fn bezierArcLen(ax: f64, ay: f64, bx: f64, by: f64, t: f64): f64 {
    const c2 = ax * ax + ay * ay;
    const a2 = bx * bx + by * by;
    if (a2 <= 1.0e-4 * c2) {
        const vx = ax + 0.5 * t * bx;
        const vy = ay + 0.5 * t * by;
        return t * @sqrt(vx * vx + vy * vy);
    }
    const sa = @sqrt(a2);
    const u0 = (ax * bx + ay * by) / sa;
    const u1 = u0 + sa * t;
    const d2_raw = c2 - u0 * u0;
    const d2 = if (d2_raw > 0.0) d2_raw else 0.0;
    const eps = 1.0e-10 * (if (c2 > a2) c2 else a2);
    const out = (bezierSpeedInt(u1, d2, eps) - bezierSpeedInt(u0, d2, eps)) / sa;
    return if (out > 0.0) out else 0.0;
}

fn bezierTForS(ax: f64, ay: f64, bx: f64, by: f64, total: f64, target: f64): f64 {
    if (target <= 0.0 || target >= 1.0 || total <= 1.0e-6) return target;
    const goal = target * total;
    let lo: f64 = 0.0;
    let hi: f64 = 1.0;
    let t: f64 = target;
    let it: usize = 0;
    while (it < 6) : (it += 1) {
        const err_v = bezierArcLen(ax, ay, bx, by, t) - goal;
        const aerr = if (err_v < 0.0) -err_v else err_v;
        if (aerr <= 1.0e-5 * total) return t;
        if (err_v < 0.0) { lo = t; } else { hi = t; }
        const sx = ax + t * bx;
        const sy = ay + t * by;
        const spd = @sqrt(sx * sx + sy * sy);
        const mid = 0.5 * (lo + hi);
        const cand = if (spd > 1.0e-5) (t - err_v / spd) else mid;
        t = if (cand > lo && cand < hi) cand else mid;
    }
    return t;
}

/// Evaluates anti-aliased stroke coverage alpha at `(px, py)` matching GPU SDF stroke shader.
pub fn strokeAlphaAt(st: StrokeInst, ox: f32, oy: f32, base_alpha: f32, px: f32, py: f32, scale: f64): f32 {
    const duty_q8 = st.meta[1];
    const caps = st.meta[2];
    const kind = st.meta[3];
    const round_cap = (caps & CAP_ROUND) != 0;
    const hw: f64 = st.end_w[2] as f64;
    const len: f64 = st.end_w[3] as f64;
    const s0: f64 = @floatCast(st.arc[0]);
    const s1: f64 = @floatCast(st.arc[1]);
    const feather: f64 = @floatCast(st.arc[2]);
    const period: f64 = @floatCast(st.arc[3]);
    const dashed = (caps & CAP_DASH) != 0 && std.math.isFinite(period) && period > 0.01;
    const lx: f64 = (px as f64) - (ox as f64);
    const ly: f64 = (py as f64) - (oy as f64);
    if (!std.math.isFinite(hw) || hw < 0.0 || !std.math.isFinite(s0) || !std.math.isFinite(s1) || !std.math.isFinite(lx) || !std.math.isFinite(ly)) return 0.0;
    const raw_scale: f64 = if (std.math.isFinite(scale) && scale > 0.0) scale else 1.0;
    const aa_scale: f64 = if (raw_scale > 1.0) raw_scale else 1.0;
    const aa: f64 = 0.75 / aa_scale;
    const is_arc = kind == STROKE_ARC;
    let d: f64 = 0.0; let t: f64 = 0.0;
    let arc_cx: f64 = 0.0; let arc_cy: f64 = 0.0; let arc_a0: f64 = 0.0; let arc_sweep: f64 = 0.0; let arc_r: f64 = 0.0;
    let p0x: f64 = 0.0; let p0y: f64 = 0.0; let p1x: f64 = 0.0; let p1y: f64 = 0.0; let p2x: f64 = 0.0; let p2y: f64 = 0.0;
    if (is_arc) {
        arc_cx = st.ctrl[0] as f64; arc_cy = st.ctrl[1] as f64;
        arc_a0 = st.ctrl[2] as f64; const a1: f64 = st.ctrl[3] as f64;
        arc_r = st.end_w[0] as f64;
        if (!std.math.isFinite(arc_cx) || !std.math.isFinite(arc_cy) || !std.math.isFinite(arc_a0) || !std.math.isFinite(a1) || !std.math.isFinite(arc_r) || arc_r < 0.0) return 0.0;
        const vx = lx - arc_cx; const vy = ly - arc_cy;
        const v2 = vx * vx + vy * vy;
        if (!std.math.isFinite(v2)) return 0.0;
        const dist_r = @sqrt(v2) - arc_r;
        d = if (dist_r < 0.0) -dist_r else dist_r;
        arc_sweep = a1 - arc_a0;
        const tau: f64 = 6.283185307179586;
        const ang = if (v2 >= 1.0e-12) std.math.atan2(vy, vx) else arc_a0;
        const diff = ang - arc_a0;
        const rel0 = diff - tau * @floor(diff / tau);
        const rel = if (arc_sweep < 0.0 && rel0 > 0.0) (rel0 - tau) else rel0;
        t = if (arc_sweep == 0.0) 0.0 else (rel / arc_sweep);
    } else {
        p0x = st.ctrl[0] as f64; p0y = st.ctrl[1] as f64;
        p1x = st.ctrl[2] as f64; p1y = st.ctrl[3] as f64;
        p2x = st.end_w[0] as f64; p2y = st.end_w[1] as f64;
        if (!std.math.isFinite(p0x) || !std.math.isFinite(p0y) || !std.math.isFinite(p1x) || !std.math.isFinite(p1y) || !std.math.isFinite(p2x) || !std.math.isFinite(p2y)) return 0.0;
        t = bezierClosestT(lx, ly, p0x, p0y, p1x, p1y, p2x, p2y);
        const bp = bezierPoint(p0x, p0y, p1x, p1y, p2x, p2y, t);
        d = @sqrt((lx - bp.x) * (lx - bp.x) + (ly - bp.y) * (ly - bp.y));
    }
    const t_raw = t;
    let use_arc_len = false;
    let bax: f64 = 0.0; let bay: f64 = 0.0; let bbx: f64 = 0.0; let bby: f64 = 0.0; let bez_total: f64 = 0.0;
    if (!is_arc && (s0 > 0.0 || s1 < 1.0 || (std.math.isFinite(feather) && feather > 0.01) || dashed)) {
        bax = p1x - p0x; bay = p1y - p0y;
        bbx = p0x - 2.0 * p1x + p2x; bby = p0y - 2.0 * p1y + p2y;
        if (bbx * bbx + bby * bby > 1.0e-4 * (bax * bax + bay * bay)) {
            bez_total = bezierArcLen(bax, bay, bbx, bby, 1.0);
            if (std.math.isFinite(bez_total) && bez_total > 1.0e-6) {
                use_arc_len = true;
                t = if (t_raw <= 0.0) 0.0 else if (t_raw >= 1.0) 1.0 else clamp01F64(bezierArcLen(bax, bay, bbx, bby, t_raw) / bez_total);
            }
        }
    }
    if (round_cap) {
        let e0x: f64 = 0.0; let e0y: f64 = 0.0; let e1x: f64 = 0.0; let e1y: f64 = 0.0;
        if (is_arc) {
            const ang0 = arc_a0 + arc_sweep * s0; const ang1 = arc_a0 + arc_sweep * s1;
            e0x = arc_cx + arc_r * @cos(ang0); e0y = arc_cy + arc_r * @sin(ang0);
            e1x = arc_cx + arc_r * @cos(ang1); e1y = arc_cy + arc_r * @sin(ang1);
        } else {
            const t0 = if (use_arc_len) bezierTForS(bax, bay, bbx, bby, bez_total, s0) else s0;
            const t1 = if (use_arc_len) bezierTForS(bax, bay, bbx, bby, bez_total, s1) else s1;
            const b0 = bezierPoint(p0x, p0y, p1x, p1y, p2x, p2y, t0);
            const b1 = bezierPoint(p0x, p0y, p1x, p1y, p2x, p2y, t1);
            e0x = b0.x; e0y = b0.y; e1x = b1.x; e1y = b1.y;
        }
        const d0 = @sqrt((lx - e0x) * (lx - e0x) + (ly - e0y) * (ly - e0y));
        const d1 = @sqrt((lx - e1x) * (lx - e1x) + (ly - e1y) * (ly - e1y));
        const cap_d = if (d0 < d1) d0 else d1;
        if (t < s0 || t > s1) {
            if (cap_d > hw + aa) return 0.0;
            d = cap_d;
            t = if (d0 <= d1) s0 else s1;
        } else if (cap_d < d) { d = cap_d; }
    } else {
        if (t < s0 || t > s1) return 0.0;
        if (!is_arc) {
            if (s0 <= 0.0 && t_raw <= 0.0) {
                let tg0x = p1x - p0x; let tg0y = p1y - p0y;
                if (tg0x * tg0x + tg0y * tg0y < 1.0e-8) { tg0x = p2x - p0x; tg0y = p2y - p0y; }
                if ((lx - p0x) * tg0x + (ly - p0y) * tg0y < 0.0) return 0.0;
            }
            if (s1 >= 1.0 && t_raw >= 1.0) {
                let tg1x = p2x - p1x; let tg1y = p2y - p1y;
                if (tg1x * tg1x + tg1y * tg1y < 1.0e-8) { tg1x = p2x - p0x; tg1y = p2y - p0y; }
                if ((lx - p2x) * tg1x + (ly - p2y) * tg1y > 0.0) return 0.0;
            }
        }
    }
    const aa_denom: f64 = if (aa > 1.0e-4) aa else 1.0e-4;
    const cov = clamp01F64((hw + 0.5 * aa - d) / aa_denom);
    if (cov <= 0.002) return 0.0;
    let fade: f64 = 1.0;
    if (std.math.isFinite(feather) && feather > 0.01) {
        const scaled_len = len * raw_scale;
        const span = if (std.math.isFinite(scaled_len) && scaled_len > 1.0e-3) scaled_len else 1.0e-3;
        const f = clamp01F64((t - s0) * span / feather);
        fade = f * f;
    }
    if (dashed) {
        const duty = (duty_q8 as f64) / 255.0;
        const use_len = if (std.math.isFinite(len)) len else 0.0;
        const ph_raw = t * use_len / period;
        if (!std.math.isFinite(ph_raw)) return 0.0;
        if (ph_raw - @floor(ph_raw) > duty) return 0.0;
    }
    const eff = (base_alpha as f64) * cov * fade;
    return if (eff <= 0.0005) 0.0 else clamp01(@floatCast(eff));
}

fn samplePx(pixels: []const u8, grid: PixelGrid, px: u32, py: u32, bg: Color): RgbSample? {
    if (px >= grid.width || py >= grid.height) return null;
    const min_stride: usize = (grid.width as usize) * 4;
    if (grid.stride != 0 && (grid.stride as usize) < min_stride) return null;
    const stride: usize = if (grid.stride == 0) min_stride else (grid.stride as usize);
    const px_off: usize = (px as usize) * 4;
    if (px_off > pixels.len || pixels.len - px_off < 4) return null;
    const py64: usize = py as usize;
    if (py64 > 0 && stride > (pixels.len - px_off - 4) / py64) return null;
    const off = py64 * stride + px_off;
    const c0 = srgbU8ToLinearF32(pixels[off]);
    const c1 = srgbU8ToLinearF32(pixels[off + 1]);
    const c2 = srgbU8ToLinearF32(pixels[off + 2]);
    const a: f32 = (pixels[off + 3] as f32) / 255.0;
    const pr = if (grid.bgra) c2 else c0;
    const pg = c1;
    const pb = if (grid.bgra) c0 else c2;
    const inv = 1.0 - a;
    return RgbSample{ r: pr + bg.r * inv, g: pg + bg.g * inv, b: pb + bg.b * inv };
}

fn inBoundsPx(v: f64, dim: u32): u32? {
    if (!std.math.isFinite(v)) return null;
    const fl = @floor(v);
    if (!(fl >= 0.0) || !(fl < (dim as f64))) return null;
    return fl as u32;
}

/// Samples the four corners of `vis` in `pixels` and returns the mean linear RGB over `bg`.
pub fn sampleBgCorners(pixels: []const u8, grid: PixelGrid, vis: Rect, bg: Color): RgbSample? {
    if (grid.width == 0 || grid.height == 0 || !finiteRect(vis) || !isFiniteF32(grid.px_per_pt) || !(grid.px_per_pt > 0.0)) return null;
    const sc: f64 = grid.px_per_pt as f64;
    const x0 = inBoundsPx((vis.x as f64) * sc, grid.width) ?? return null;
    const y0 = inBoundsPx((vis.y as f64) * sc, grid.height) ?? return null;
    const x1_raw = inBoundsPx(((vis.x as f64) + (vis.w as f64) - 0.001) * sc, grid.width) ?? return null;
    const y1_raw = inBoundsPx(((vis.y as f64) + (vis.h as f64) - 0.001) * sc, grid.height) ?? return null;
    const x1 = if (x1_raw >= x0) x1_raw else x0;
    const y1 = if (y1_raw >= y0) y1_raw else y0;
    const p0 = samplePx(pixels, grid, x0, y0, bg) ?? return null;
    const p1 = samplePx(pixels, grid, x1, y0, bg) ?? return null;
    const p2 = samplePx(pixels, grid, x0, y1, bg) ?? return null;
    const p3 = samplePx(pixels, grid, x1, y1, bg) ?? return null;
    return RgbSample{
        r: (p0.r + p1.r + p2.r + p3.r) * 0.25,
        g: (p0.g + p1.g + p2.g + p3.g) * 0.25,
        b: (p0.b + p1.b + p2.b + p3.b) * 0.25,
    };
}
