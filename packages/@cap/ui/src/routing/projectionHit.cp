// Origin: Ported from _ref/blood/pkg/ui/routing/projection.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Hit Projection, Clip/Backdrop Geometry, Modal Occlusion, and Phase 3c Projection (`projectFrame`,
// `projectControls`, `removeCovered`, `modalBackdropCover`, `focusOccluded`, `activeModalRange`,
// `ringVisible`). Pure Safe CP Strict-RAII, zero heap allocations on warm frames.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import {
    CornerRadii, Id, NO_KEY, NO_NODE, Rect, clipTo, emptyClip, finiteRect, hasClipRadii,
    isFiniteF32, isNoClip, nonnegF32,
} from "../gpu/abi.cp";
import { ClipBox, clampOwnRadii, clipRoundedTo, innerClipBox, } from "../gpu/paint.cp";
import { Decl, Hit, Mark, NO_SLOT, NodeKind, Projected, Quad, READ_ONLY, Run, Shown, } from "../slab/slab.cp";
import { fieldMarkInfo } from "../slab/layout.cp";
import { DISABLED, VIEW_READ_ONLY, ViewDecl } from "../view/node.cp";

// Re-export clip/geometry helpers so callers of `routing` have Blood-compatible entrypoints.
export { emptyClip, isNoClip, finiteRect, clipTo, clipRoundedTo, innerClipBox, clampOwnRadii };

// ============================================================================
// Card Limits & Route Node Metadata Sidecar (`RouteMeta`)
// ============================================================================

/// Maximum pixels in one offscreen card (`2^24`, exact in `f32`; matches `VK_CARD_MAX_PIXELS`).
pub const CARD_MAX_PIXELS: u64 = 16_777_216;

/// True when `r` is finite, positive, and fits within `CARD_MAX_PIXELS` both in logical extent
/// and in ceiled backing pixels at `pixel_scale`.
@inline
pub fn cardRectFits(r: Rect, pixel_scale: f32): bool {
    if (!finiteRect(r) || !(r.w > 0.0 && r.h > 0.0)) return false;
    const max_f: f32 = CARD_MAX_PIXELS as f32;
    const s: f32 = if (isFiniteF32(pixel_scale) && pixel_scale > 0.0) pixel_scale else 1.0;
    const cw: f32 = @ceil(r.w * s); const ch: f32 = @ceil(r.h * s);
    return r.w <= max_f && r.h <= max_f
        && cw >= 1.0 && cw <= max_f && ch >= 1.0 && ch <= max_f
        && ((cw as u64) * (ch as u64)) <= CARD_MAX_PIXELS;
}

/// Per-node routing metadata complementing `slab.Decl.marks` with `ViewMark`'s interaction bits
/// (`draggable`, `input_mask`, `right_click`, `disabled`, `read_only`, `has_field`).
/// Stored sorted by ascending `node` for O(log N) lookup and O(N) preorder scans.
pub struct RouteNodeMark {
    node: u32 = 0, flags: u8 = 0, draggable: bool = false, input_mask: u16 = 0, right_click: u32? = null,
    is_field: bool = false, read_only: bool = false,
}

/// Companion interaction mark table for `slab.Decl`, allowing full parity with Blood's `Decl.marks`
/// (draggable, `on_input` masks, secondary right-click messages, disabled flags, field marks)
/// without mutating `slab/slab.cp`.
pub struct RouteMeta {
    marks: ManagedVec<RouteNodeMark>,
    static fn init(alloc: std.mem.Allocator): RouteMeta {
        return RouteMeta{ marks: ManagedVec<RouteNodeMark>.init(alloc) };
    }
    static fn withCapacity(alloc: std.mem.Allocator, cap: usize): RouteMeta ! RaiiColError {
        let m = RouteMeta.init(alloc); let ok = false;
        defer if (!ok) m.~init();
        if (cap > 0) m.marks.reserve(cap)?;
        ok = true;
        return m;
    }

    /// Populates `RouteMeta` from a `view/node.cp` `ViewDecl` in one linear pass.
    static fn fromViewDecl(alloc: std.mem.Allocator, vd: &ViewDecl): RouteMeta ! RaiiColError {
        let out = RouteMeta.withCapacity(alloc, vd.marks.len)?;
        let ok = false; defer if (!ok) out.~init();
        const ms = vd.marks.asSlice(); let i: usize = 0;
        while (i < ms.len) : (i += 1) {
            const vm = ms[i];
            const is_f = vm.multiline_field || vm.has_field_label;
            const ro = (vm.flags & VIEW_READ_ONLY) != 0;
            if ((vm.flags & DISABLED) != 0 || vm.draggable || vm.input_mask != 0
                || vm.right_click != null || is_f || ro) {
                out.insertSorted(RouteNodeMark{
                    node: vm.node, flags: vm.flags, draggable: vm.draggable, input_mask: vm.input_mask,
                    right_click: vm.right_click, is_field: is_f, read_only: ro,
                })?;
            }
        }
        ok = true;
        return out;
    }
    fn clear(*_) { _.marks.clearRetainingCapacity(); }
    fn len(): usize { return _.marks.len; }
    fn lowerBound(target_node: u32): usize {
        const ms = _.marks.asSlice(); let lo: usize = 0; let hi: usize = ms.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (ms[mid].node < target_node) lo = mid + 1 else hi = mid;
        }
        return lo;
    }
    fn insertSorted(*_, m: RouteNodeMark): void ! RaiiColError {
        if (_.marks.len == 0 || _.marks.buf[_.marks.len - 1].node <= m.node) { _.marks.push(m)?; return; }
        const pos = _.lowerBound(m.node); let ins = pos;
        while (ins < _.marks.len && _.marks.buf[ins].node == m.node) : (ins += 1) {} _.marks.insert(ins, m)?;
    }
    fn markDraggable(*_, node: u32): void ! RaiiColError {
        _.insertSorted(RouteNodeMark{ node: node, draggable: true })?;
    }
    fn markInputHandler(*_, node: u32, mask: u16): void ! RaiiColError {
        _.insertSorted(RouteNodeMark{ node: node, input_mask: mask })?;
    }
    fn markRightClick(*_, node: u32, msg_slot: u32): void ! RaiiColError {
        _.insertSorted(RouteNodeMark{ node: node, right_click: msg_slot })?;
    }
    fn markDisabled(*_, node: u32): void ! RaiiColError {
        _.insertSorted(RouteNodeMark{ node: node, flags: DISABLED })?;
    }
    fn markField(*_, node: u32, read_only: bool): void ! RaiiColError {
        _.insertSorted(RouteNodeMark{ node: node, is_field: true, read_only: read_only })?;
    }
    fn deinit(*_) { _.~init(); }
    ~init() { _.marks.~init(); }
}

/// Pair of `(is_multiline, is_field)` matching Blood's `field_flags(d, i)`.
pub struct NodeFieldFlags { multiline: bool = false, is_field: bool = false, read_only: bool = false, }

/// Inspects `decl` and `meta` for field metadata on node `i`.
pub fn nodeFieldFlags(decl: &Decl, meta: &RouteMeta, i: usize): NodeFieldFlags {
    const info = fieldMarkInfo(decl, i);
    let out = NodeFieldFlags{ multiline: info.multiline, is_field: info.any, read_only: false };
    const node_u32: u32 = i as u32;
    if (decl.marks.len > 0) {
        let q = decl.markLowerBound(node_u32);
        while (q < decl.marks.len && decl.marks.buf[q].node == node_u32) : (q += 1) {
            if ((decl.marks.buf[q].flags & READ_ONLY) != 0) out.read_only = true;
        }
    }
    if (meta.marks.len > 0) {
        let q = meta.lowerBound(node_u32);
        while (q < meta.marks.len && meta.marks.buf[q].node == node_u32) : (q += 1) {
            const mk = meta.marks.buf[q];
            if (mk.is_field) out.is_field = true;
            if (mk.read_only || (mk.flags & VIEW_READ_ONLY) != 0) out.read_only = true;
        }
    }
    return out;
}

pub fn isDraggableNode(meta: &RouteMeta, node: usize): bool {
    if (meta.marks.len == 0 || node > (std.math.maxInt(u32) as usize)) return false;
    const t: u32 = node as u32; let q = meta.lowerBound(t);
    while (q < meta.marks.len && meta.marks.buf[q].node == t) : (q += 1) {
        if (meta.marks.buf[q].draggable) return true;
    }
    return false;
}

pub fn nodeInputMask(meta: &RouteMeta, node: usize): u16 {
    if (meta.marks.len == 0 || node > (std.math.maxInt(u32) as usize)) return 0;
    const t: u32 = node as u32; let q = meta.lowerBound(t);
    while (q < meta.marks.len && meta.marks.buf[q].node == t) : (q += 1) {
        if (meta.marks.buf[q].input_mask != 0) return meta.marks.buf[q].input_mask;
    }
    return 0;
}

pub fn isInputHandlerNode(meta: &RouteMeta, node: usize): bool { return nodeInputMask(meta, node) != 0; }
pub fn findRightClickSlot(meta: &RouteMeta, node: usize): u32? {
    if (meta.marks.len == 0 || node > (std.math.maxInt(u32) as usize)) return null;
    const t: u32 = node as u32; let q = meta.lowerBound(t);
    while (q < meta.marks.len && meta.marks.buf[q].node == t) : (q += 1) {
        if (slot := meta.marks.buf[q].right_click) return slot;
    }
    return null;
}

pub fn isRightClickNode(meta: &RouteMeta, node: usize): bool { return findRightClickSlot(meta, node) != null; }
pub fn hasAnyDisabled(decl: &Decl, meta: &RouteMeta): bool {
    const dms = decl.marks.asSlice(); let i: usize = 0;
    while (i < dms.len) : (i += 1) { if ((dms[i].flags & DISABLED) != 0) return true; }
    const rms = meta.marks.asSlice();
    i = 0;
    while (i < rms.len) : (i += 1) { if ((rms[i].flags & DISABLED) != 0) return true; } return false;
}

pub fn hasAnyRightClick(meta: &RouteMeta): bool {
    const rms = meta.marks.asSlice(); let i: usize = 0;
    while (i < rms.len) : (i += 1) { if (rms[i].right_click != null) return true; } return false;
}

pub fn nodeHasDisabledMark(decl: &Decl, meta: &RouteMeta, node: usize): bool {
    if (node > (std.math.maxInt(u32) as usize)) return false;
    const t: u32 = node as u32;
    if (decl.marks.len > 0) {
        let q = decl.markLowerBound(t);
        while (q < decl.marks.len && decl.marks.buf[q].node == t) : (q += 1) {
            if ((decl.marks.buf[q].flags & DISABLED) != 0) return true;
        }
    }
    if (meta.marks.len > 0) {
        let q = meta.lowerBound(t);
        while (q < meta.marks.len && meta.marks.buf[q].node == t) : (q += 1) {
            if ((meta.marks.buf[q].flags & DISABLED) != 0) return true;
        }
    }
    return false;
}

pub fn isDisabledNode(decl: &Decl, meta: &RouteMeta, node: usize): bool {
    const n = decl.len(); let cur = node; let steps: usize = 0;
    while (cur < n && steps < n) : (steps += 1) {
        if (nodeHasDisabledMark(decl, meta, cur)) return true;
        const p = decl.parent.buf[cur];
        if (p == NO_NODE) return false;
        cur = p as usize;
    }
    return false;
}

pub fn nodeInDisabledSubtree(decl: &Decl, meta: &RouteMeta, node: usize): bool {
    if (!hasAnyDisabled(decl, meta)) return false;
    const dms = decl.marks.asSlice(); let i: usize = 0;
    while (i < dms.len) : (i += 1) {
        const start: usize = dms[i].node as usize;
        if (start > node) break;
        if ((dms[i].flags & DISABLED) != 0 && node < (decl.end_idx.buf[start] as usize)) return true;
    }
    const rms = meta.marks.asSlice();
    i = 0;
    while (i < rms.len) : (i += 1) {
        const start: usize = rms[i].node as usize;
        if (start > node) break;
        if ((rms[i].flags & DISABLED) != 0 && node < (decl.end_idx.buf[start] as usize)) return true;
    }
    return false;
}

// ============================================================================
// Node Kind & Interactivity Classification
// ============================================================================

@inline
pub fn isQuadKind(k: NodeKind): bool {
    switch (k) {
        .Text, .Spacer, .Icon, .Surface _ => return false,
        else => return true,
    }
}

@inline
pub fn isContainerKind(k: NodeKind): bool {
    switch (k) {
        .Text, .Button, .Spacer, .Icon, .Surface _ => return false,
        else => return true,
    }
}

@inline
pub fn isScrollKind(k: NodeKind): bool {
    switch (k) {
        .Scroll => return true,
        else => return false,
    }
}

@inline
pub fn isButtonKind(k: NodeKind): bool {
    switch (k) {
        .Button => return true,
        else => return false,
    }
}

@inline
pub fn isListKind(k: NodeKind): bool {
    switch (k) {
        .List _ => return true,
        else => return false,
    }
}

/// True when node `i` only handles right-click (secondary) actions and no primary/scroll/field/drag/input.
pub fn isSecondaryOnlyNode(decl: &Decl, meta: &RouteMeta, i: usize): bool {
    const k = decl.kind.buf[i]; const ff = nodeFieldFlags(decl, meta, i);
    return decl.msg.buf[i] == null
        && isRightClickNode(meta, i)
        && !isScrollKind(k)
        && !(isButtonKind(k) && ff.is_field)
        && !isDraggableNode(meta, i)
        && !isInputHandlerNode(meta, i);
}

/// True when node `i` is clickable/focusable under primary pointer or keyboard interaction.
pub fn isClickableNode(decl: &Decl, meta: &RouteMeta, i: usize, k: NodeKind): bool {
    if (isScrollKind(k)) return false;
    const is_btn = isButtonKind(k) && !(decl.has_routes && isSecondaryOnlyNode(decl, meta, i));
    if (is_btn) return true;
    return decl.has_routes
        && (decl.msg.buf[i] != null || isDraggableNode(meta, i) || isInputHandlerNode(meta, i));
}

// ============================================================================
// Modal Backdrop Geometry, Occlusion & `activeModalRange`
// ============================================================================

/// Whether declared node `k` is a modal backdrop candidate: an overlay container that blocks input.
@inline
pub fn isModalBackdrop(d: &Decl, k: usize): bool {
    if (!d.has_overlay || k >= d.len()) return false;
    return d.isOverlay(k)
        && d.styles.buf[d.style.buf[k] as usize].blocks_input
        && isContainerKind(d.kind.buf[k]);
}

/// Effective screen bounds of an active modal backdrop at node `k` (finite positive alpha and
/// non-empty clipped area), or `null` when out of bounds, mismatched, or inactive.
@inline
pub fn modalBackdropCover(d: &Decl, s: &Shown, k: usize): Rect? {
    if (k >= d.len() || !isModalBackdrop(d, k)) return null;
    if (k >= s.liveRowLen() || !s.id.buf[k].eql(d.id.buf[k])) return null;
    const alpha_v = s.alpha.buf[k];
    if (!isFiniteF32(alpha_v) || !(alpha_v > 0.0)) return null;
    const cover = clipTo(s.clip.buf[k], s.presented.buf[k]);
    return if (cover.w > 0.0 && cover.h > 0.0) cover else null;
}

/// Effective screen footprint of node `i` for modal backdrop coverage: clips `area` to any
/// enclosing `Scroll`/`List`/`clip_children` viewport (`s.clip[i]`), falling back to that
/// viewport itself when `i` is an offscreen row inside a scroll/list.
pub fn backdropArea(s: &Shown, i: usize, area: Rect): Rect {
    const clip_r = s.clip.buf[i];
    if (isNoClip(clip_r)) return area;
    const vis = clipTo(clip_r, area);
    return if (vis.w > 0.0 && vis.h > 0.0) vis else clip_r;
}

/// Committed window viewport rect when finite and positive, or `Rect.zero()` (unclipped).
pub fn backdropViewport(s: &Shown): Rect {
    const w = s.viewport_w; const h = s.viewport_h;
    if (isFiniteF32(w) && isFiniteF32(h) && w > 0.0 && h > 0.0) { return Rect.init(0.0, 0.0, w, h); }
    return Rect.zero();
}

/// Cached `backdropFrame` for a subtree `[start_row, until_row)` whose root `start_row` is the
/// highest ancestor with an off-viewport `Shown.clip` (monotone under `commit`).
pub struct FrameSpan {
    start_row: usize = 0, until_row: usize = 0,
    frame: Rect = Rect{},
}

/// Nearest enclosing clip of node `i` that intersects `vp`, or `vp` when none does.
/// Reuses `cache` across preorder walks so nested off-viewport subtrees take O(N) amortized steps.
pub fn backdropFrame(d: &Decl, s: &Shown, i: usize, vp: Rect, cache: *FrameSpan): Rect {
    if (i >= cache.start_row && i < cache.until_row) return cache.frame;
    let cur = i; let top: usize = std.math.maxInt(usize); let frame = vp;
    while (cur < d.parent.len && cur < s.clip.len) {
        const clip_r = s.clip.buf[cur];
        if (isNoClip(clip_r)) break;
        const vc = clipTo(vp, clip_r);
        if (vc.w > 0.0 && vc.h > 0.0) { frame = vc; break; } top = cur;
        const p = d.parent.buf[cur];
        if (p == NO_NODE || (p as usize) >= cur) break;
        cur = p as usize;
    }
    if (top < d.end_idx.len) {
        cache.start_row = top; cache.until_row = d.end_idx.buf[top] as usize; cache.frame = frame;
    }
    return frame;
}

/// Effective finite positive backdrop footprint of node `i`: `backdropArea(s, i, area)` when
/// finite and non-empty, else `backdropFrame` (nearest visible enclosing clip, or `vp`) when `vp`
/// is committed. Returns `null` when clipped empty or non-finite without a committed `vp`.
pub fn backdropTestArea(
    d: &Decl, s: &Shown, i: usize, area: Rect, vp: Rect, span: *FrameSpan,
): Rect? {
    const test_area = backdropArea(s, i, area);
    if (finiteRect(test_area) && test_area.w > 0.0 && test_area.h > 0.0) { return test_area; }
        if (!isNoClip(vp)) { return backdropFrame(d, s, i, vp, span); } return null;
}

/// Whether modal backdrop `cover` covers `area` (node `i`) within the committed viewport `vp`.
/// Edge-crossing controls are tested on their visible slice; controls wholly outside `vp` are
/// covered when `cover` spans `area` directly or spans the nearest visible enclosing clip (else `vp`).
pub fn backdropCovers(
    d: &Decl, s: &Shown, i: usize, cover: Rect, area: Rect, vp: Rect, span: *FrameSpan,
): bool {
    if (isNoClip(vp)) return clipTo(cover, area).eql(area);
    const vis = clipTo(vp, area);
    if (vis.w > 0.0 && vis.h > 0.0) { return clipTo(cover, vis).eql(vis); }
        if (clipTo(cover, area).eql(area)) { return true; } const frame = backdropFrame(d, s, i, vp, span);
    return clipTo(cover, frame).eql(frame);
}

/// Validates aligned node `i` and returns its finite positive backdrop test area, falling back
/// to `backdropFrame` when clipped empty inside a committed viewport `vp`.
pub fn focusTestArea(
    d: &Decl, s: &Shown, i: usize, vp: Rect, span: *FrameSpan,
): Rect? {
    if (d.len() == 0 || i >= d.len() || d.len() != (s.exiting_from as usize)
        || i >= s.liveRowLen() || !s.id.buf[i].eql(d.id.buf[i]))
    { return null; }
    const area = s.presented.buf[i];
    if (!isFiniteF32(area.w) || !isFiniteF32(area.h) || !(area.w > 0.0 && area.h > 0.0)) { return null; }
    return backdropTestArea(d, s, i, area, vp, span);
}

/// Whether modal backdrop node `k` covers aligned node `i` (whose subtree ends at `i_end`)
/// over `test_area` under the shared occlusion rules.
pub fn backdropCoversNode(
    d: &Decl, s: &Shown, i: usize, i_end: usize, own_overlay: bool,
    test_area: Rect, vp: Rect, k: usize, span: *FrameSpan,
): bool {
    if (k >= d.len()) return false;
    const k_end: usize = d.end_idx.buf[k] as usize;
    if ((i >= k && i < k_end) || (i < k && k < i_end)) return false;
    if (own_overlay && k <= i) return false;
    if (cover := modalBackdropCover(d, s, k)) { return backdropCovers(d, s, i, cover, test_area, vp, span); }
    return false;
}

/// Whether `id` is fully covered by an active modal backdrop (`style.overlay` container with
/// finite positive alpha and non-empty clipped bounds) strictly in front of it.
pub fn focusOccluded(d: &Decl, s: &Shown, id: Id): bool {
    if (!d.has_overlay || d.len() == 0 || d.len() != (s.exiting_from as usize)) return false;
    const node = d.find(id) ?? return false;
    const i: usize = node as usize; const vp = backdropViewport(s);
    let span = FrameSpan{};
    const test_area = focusTestArea(d, s, i, vp, *span) ?? return false;
    const own_overlay = s.style.buf[i].overlay;
    const i_end: usize = d.end_idx.buf[i] as usize;
    let k: usize = 0;
    while (k < d.len()) : (k += 1) {
        if (backdropCoversNode(d, s, i, i_end, own_overlay, test_area, vp, k, *span)) { return true; } } return false;
}

/// Same as `nodeOccludedBy`, reusing `span` across preorder scans.
pub fn nodeOccludedByCached(
    d: &Decl, s: &Shown, i: usize, backdrops: []const u32, span: *FrameSpan,
): bool {
    const vp = backdropViewport(s);
    const test_area = focusTestArea(d, s, i, vp, span) ?? return false;
    const own_overlay = s.style.buf[i].overlay;
    const i_end: usize = d.end_idx.buf[i] as usize;
    let idx: usize = 0;
    while (idx < backdrops.len) : (idx += 1) {
        const b: usize = backdrops[idx] as usize;
        if (backdropCoversNode(d, s, i, i_end, own_overlay, test_area, vp, b, span)) { return true; } } return false;
}

/// Whether aligned node `i` is fully covered by any pre-collected modal backdrop node index in `backdrops`.
pub fn nodeOccludedBy(d: &Decl, s: &Shown, i: usize, backdrops: []const u32): bool {
    let span = FrameSpan{};
    return nodeOccludedByCached(d, s, i, backdrops, *span);
}

/// Half-open node range `[start, end)` and nesting depth of the active modal subtree,
/// clamped to live `Shown` rows. `depth == 0` means no active modal, spanning `0..live`.
pub struct ModalRange {
    start: usize = 0, end: usize = 0, depth: u32 = 0,
    fn eql(other: ModalRange): bool { return _.start == other.start && _.end == other.end && _.depth == other.depth; }
}

/// Computes the active modal subtree `[start, end)` and nesting depth for reader projection
/// and reader-scoped actions, keeping an enclosing modal when a nested inner panel is smaller.
pub fn activeModalRange(d: &Decl, shown: &Shown): ModalRange {
    const d_len = d.len(); const s_live = shown.liveRowLen();
    const live: usize = if (d_len < s_live) d_len else s_live;
    let start: usize = 0; let end: usize = live; let depth: u32 = 0; let cover = Rect.zero();
    if (d.has_overlay) {
        let i: usize = 0;
        while (i < live) : (i += 1) {
            if (r := modalBackdropCover(d, shown, i)) {
                const nested_partial = depth > 0 && i < end
                    && (r.x > cover.x + 1.0 || r.y > cover.y + 1.0
                        || r.x + r.w < cover.x + cover.w - 1.0
                        || r.y + r.h < cover.y + cover.h - 1.0);
                if (!nested_partial) {
                    depth += 1;
                    start = i;
                    const e_i: usize = d.end_idx.buf[i] as usize;
                    end = if (e_i < live) e_i else live;
                    cover = r;
                }
            }
        }
    }
    return ModalRange{ start: start, end: end, depth: depth };
}

pub fn buttonCovered(d: &Decl, s: &Shown, i: usize, at: Rect): bool {
    if (!d.has_overlay) return false;
    const vp = backdropViewport(s);
    let span = FrameSpan{};
    let k: usize = 0;
    while (k < d.len()) : (k += 1) {
        if (s.style.buf[i].overlay && k <= i) continue;
        if (cover := modalBackdropCover(d, s, k)) { if (backdropCovers(d, s, i, cover, at, vp, *span)) return true; }
            } return false;
}

/// Choose a focus ring against the same clipped button and modal rules as projection.
pub fn ringVisible(d: &Decl, s: &Shown, meta: &RouteMeta, focus: Id): bool {
    const node = d.find(focus) ?? return false;
    const i: usize = node as usize;
    if (i >= s.liveRowLen()) return false;
    if (!isClickableNode(d, meta, i, d.kind.buf[i])
        || !(s.alpha.buf[i] > 0.0)
        || !isFiniteF32(s.alpha.buf[i]))
    { return false; }
    if (hasAnyDisabled(d, meta) && isDisabledNode(d, meta, i)) return false;
    const at = clipTo(s.clip.buf[i], s.presented.buf[i]);
    if (!(at.w > 0.0 && at.h > 0.0)) return false;
    return !buttonCovered(d, s, i, at);
}

/// Returns `node` when `focus` is a live, enabled, unclipped, non-occluded focusable node
/// currently hidden only by zero alpha (for example on the first frame of `fade_enter`).
pub fn focusZeroAlphaNode(d: &Decl, s: &Shown, meta: &RouteMeta, focus: Id): usize? {
    const node = d.find(focus) ?? return null;
    const i: usize = node as usize;
    if (i >= s.liveRowLen()) return null;
    if (!isClickableNode(d, meta, i, d.kind.buf[i]) || s.alpha.buf[i] != 0.0) return null;
    if (hasAnyDisabled(d, meta) && isDisabledNode(d, meta, i)) return null;
    const at = clipTo(s.clip.buf[i], s.presented.buf[i]);
    if (!(at.w > 0.0 && at.h > 0.0) || buttonCovered(d, s, i, at)) return null;
    return i;
}

// ============================================================================
// Phase 3c Hit, Quad & Run Projection (`project`, `projectFrame`, `removeCovered`)
// ============================================================================

/// Controls which columns and filters `projectFrame` applies.
pub enum ProjectionMode: u8 {
    Paint = 0, Input = 1, Accessibility = 2,
}

/// Point hits already stop at backdrops. Remove buttons hidden entirely behind one as well,
/// so Tab, direct activation, and host targets see the same scene. Partly visible buttons stay.
pub fn removeCovered(d: &Decl, s: &Shown, hits: *ManagedVec<Hit>, vp: Rect) {
    let span = FrameSpan{};
    const n = hits.len; let i: usize = 0;
    while (i < n) : (i += 1) {
        const block = hits.buf[i];
        if (!block.blocks) continue;
        let j: usize = 0;
        while (j < n) : (j += 1) {
            const h = hits.buf[j];
            const covered = isButtonKind(h.kind)
                && (!h.overlay || i > j)
                && backdropCovers(d, s, h.node as usize, block.at, h.at, vp, *span);
            if (covered) { hits.buf[j].at = emptyClip(); } } } let kept: usize = 0;
    i = 0;
    while (i < n) : (i += 1) {
        const h = hits.buf[i];
        if (h.at.w > 0.0) { if (kept != i) hits.buf[kept] = h; kept += 1; } } hits.truncate(kept);
}

/// Phase 3c: projects `decl` + `shown` into `out` (`hits`, and optionally `quads` + `runs`).
/// Ghosts draw their quads only and are excluded from hit testing. Hit targets are cut to their
/// accumulated clip so widgets hidden by a scroll view or clipping ancestor keep no click.
pub fn projectFrame(
    decl: &Decl, shown: &Shown, meta: &RouteMeta, mode: ProjectionMode, out: *Projected,
): void ! RaiiColError {
    const paint = mode == ProjectionMode.Paint;
    out.clear();
    const n = decl.len(); const any_overlay = decl.has_overlay; let has_backdrop = false;
    const filter = mode != ProjectionMode.Accessibility && hasAnyDisabled(decl, meta);
    const any_right_click = decl.has_routes && hasAnyRightClick(meta);
    let disabled_until: usize = 0; let d_mark: usize = 0; let r_mark: usize = 0;
    let i: usize = 0;
    while (i < shown.id.len) : (i += 1) {
        const at = shown.presented.buf[i]; const clip_r = shown.clip.buf[i]; const alpha_v = shown.alpha.buf[i];
        const k = shown.kind.buf[i]; const live = i < n;
        if (filter && live) {
            while (d_mark < decl.marks.len && (decl.marks.buf[d_mark].node as usize) == i) : (d_mark += 1) {
                if (i >= disabled_until && (decl.marks.buf[d_mark].flags & DISABLED) != 0) {
                    disabled_until = decl.end_idx.buf[i] as usize;
                }
            }
            while (r_mark < meta.marks.len && (meta.marks.buf[r_mark].node as usize) == i) : (r_mark += 1) {
                if (i >= disabled_until && (meta.marks.buf[r_mark].flags & DISABLED) != 0) {
                    disabled_until = decl.end_idx.buf[i] as usize;
                }
            }
        }
        const quad = isQuadKind(k);
        const run = live && (switch (k) { .Text, .Button => true, else => false });
        if (live && isFiniteF32(alpha_v) && alpha_v > 0.0) {
            const secondary_only = any_right_click && isSecondaryOnlyNode(decl, meta, i);
            const clickable = !secondary_only && (isButtonKind(k) || isClickableNode(decl, meta, i, k));
            const right_only = mode != ProjectionMode.Accessibility && secondary_only;
            const interactive = clickable || right_only || isScrollKind(k);
            const backdrop = any_overlay && isModalBackdrop(decl, i);
            if (interactive || backdrop) {
                const clipped = clipTo(clip_r, at);
                if (clipped.w > 0.0 && clipped.h > 0.0) {
                    const disabled = i < disabled_until;
                    const overlay = any_overlay && shown.style.buf[i].overlay;
                    if (backdrop) has_backdrop = true;
                    const cr = shown.clipRadiiAt(i); const has_rr = hasClipRadii(cr);
                    const hit_clip = if (has_rr) clip_r else Rect.zero();
                    const hit_radii = if (has_rr) CornerRadii{ tl: cr[0], tr: cr[1], br: cr[2], bl: cr[3] } else CornerRadii{};
                    if (interactive && !disabled) {
                        const hit_kind: NodeKind = if (clickable || right_only) NodeKind.Button else k;
                        out.hits.push(Hit{
                            id: shown.id.buf[i], node: i as u32, at: clipped, kind: hit_kind, overlay: overlay,
                            blocks: backdrop, clip: hit_clip, clip_radii: hit_radii,
                        })?;
                    } else if (backdrop) {
                        out.hits.push(Hit{
                            id: shown.id.buf[i], node: i as u32, at: clipped,
                            kind: NodeKind{ .Col = .Start },
                            overlay: true, blocks: true, clip: hit_clip, clip_radii: hit_radii,
                        })?;
                    }
                }
            }
        }
        if (paint && quad) {
            out.quads.push(Quad{ at: at, clip: clip_r, state: shown.state.buf[i], alpha: alpha_v })?;
        }
        if (paint && run) {
            out.runs.push(Run{
                at: at, clip: clip_r, text_at: decl.text_at.buf[i], text_len: decl.text_len.buf[i],
                alpha: alpha_v,
            })?;
        }
    }
    if (has_backdrop) { removeCovered(decl, shown, *out.hits, backdropViewport(shown)); }
}

/// Convenience Phase 3c entry choosing `ProjectionMode.Paint` vs `ProjectionMode.Input`.
pub fn project(
    decl: &Decl, shown: &Shown, meta: &RouteMeta, paint: bool, out: *Projected,
): void ! RaiiColError {
    const mode: ProjectionMode = if (paint) ProjectionMode.Paint else ProjectionMode.Input;
    projectFrame(decl, shown, meta, mode, out)?;
}

/// Accessibility control projection: reuses committed hits when no disabled or right-click
/// controls exist; otherwise projects under `ProjectionMode.Accessibility` (lifting enablement
/// filter while still excluding secondary-only right-click hits).
pub fn projectControls(
    decl: &Decl, shown: &Shown, meta: &RouteMeta, committed: &Projected, out: *Projected,
): void ! RaiiColError {
    if (hasAnyDisabled(decl, meta) || (decl.has_routes && hasAnyRightClick(meta))) {
        projectFrame(decl, shown, meta, ProjectionMode.Accessibility, out)?;
    } else { out.clear(); out.hits.appendSlice(committed.hits.asSlice())?; }
}
