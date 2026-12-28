// Origin: Ported from _ref/blood/pkg/ui/window/display.blood, _ref/blood/pkg/ui/window/live_box.blood, and _ref/blood/pkg/ui/window/surface.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Cross-platform 64-byte display geometry & notch-safe insets (`WindowDisplayMetrics`),
// paint-only live-box bindings & embedded external viewport tracking (`LiveBox`, `LiveBoxTracker`),
// and native hosted surface slots (`SurfaceMode`, `SurfacePlacement`, `SurfaceRegistry`) plus
// zero-alloc stable triangle resolution (`resolveTris`).

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import {
    Color, CornerRadii, CornerShape, FrameBuffers, LiveAt, LiveBox, LiveTarget, NO_CLIP, NO_NODE,
    PAINT_HALF_MAX, QUAD_RECT, QuadInst, Rect, TriInst, absF32, clamp01, clipTo, emptyClip,
    finiteRect, isFiniteF32, isNoClip, maxClipRadius, minF32, nonnegF32, sameRectBits,
} from "../gpu/abi.cp";
import {
    clipRoundedTo, innerClipBox, paintBoundsOk, resolveCornerRadii, resolveCorners, triInClip,
    triIsOverlay,
} from "../gpu/paint.cp";
import { NodeKind, isGlassStyle } from "../gpu/encodePrimitives.cp";
import { Insets, Size, Style } from "../style.cp";
import {
    Decl, SURFACE_DELTA_EPS, Shown, SurfaceAt, SurfacePlacement, TriAt, collectSurfaces,
    surfacesDiffer,
} from "../slab/slab.cp";
import {
    BackingScale, DisplayMetrics as HostDisplayMetrics, FloatingPanelSpec, HeadlessSurfaceSpec,
    OverlayHudSpec, PanelFocus, PointerCursor, StandardSurfaceSpec, SurfaceMode, WindowLevel,
} from "../host/fakeShell.cp";

export {
    LiveBox, LiveAt, LiveTarget,
    SurfaceAt, SurfacePlacement, TriAt, SURFACE_DELTA_EPS, surfacesDiffer, collectSurfaces,
    SurfaceMode, StandardSurfaceSpec, FloatingPanelSpec, OverlayHudSpec, HeadlessSurfaceSpec,
    PanelFocus, BackingScale, WindowLevel, PointerCursor,
};

// ============================================================================
// Display Geometry & Notch-Safe Insets (`display.blood`: 64 bytes, align 16)
// ============================================================================

/// `WindowDisplayMetrics.flags` bit 0: screen has a top housing notch (`safe_insets[1] > 0`).
pub const DISPLAY_HAS_NOTCH: u32 = 1;
/// `WindowDisplayMetrics.flags` bit 1: screen is the system primary display.
pub const DISPLAY_IS_PRIMARY: u32 = 2;
/// `WindowDisplayMetrics.flags` bit 2: `frame`/`visible` origin is top-left (Linux/Win); unset is bottom-left (macOS).
pub const DISPLAY_TOP_LEFT_ORIGIN: u32 = 4;

/// Bounds, usable work area, safe-area insets, notch ear widths, backing scale, and flags
/// matching `UiDisplayMetrics` in Blood `ui_host_abi.h`: 64 bytes, 16-byte aligned, zero padding.
pub @c struct WindowDisplayMetrics {
    /// `(x, y, w, h)` in logical points.
    frame: [4]f32 = [0.0, 0.0, 0.0, 0.0],
    /// Usable `(x, y, w, h)` excluding Dock, menu bar, or desktop panels.
    visible: [4]f32 = [0.0, 0.0, 0.0, 0.0],
    /// `(left, top, right, bottom)` safe-area insets in logical points (notch top inset on macOS 12+).
    safe_insets: [4]f32 = [0.0, 0.0, 0.0, 0.0],
    /// Left ear width next to a top notch in logical points (`0` when un-notched or on Linux).
    aux_top_left_w: f32 = 0.0,
    /// Right ear width next to a top notch in logical points (`0` when un-notched or on Linux).
    aux_top_right_w: f32 = 0.0,
    /// Backing pixel scale factor (`1.0`, `2.0`, ...).
    scale: f32 = 0.0,
    /// Bitmask of `DISPLAY_HAS_NOTCH`, `DISPLAY_IS_PRIMARY`, `DISPLAY_TOP_LEFT_ORIGIN`.
    flags: u32 = 0,

    /// All-zero `WindowDisplayMetrics` used as an output slot for native display queries.
    static fn zero(): WindowDisplayMetrics {
        return WindowDisplayMetrics{};
    }

    /// Constructs a display descriptor from frame/visible rects, safe insets, scale, and flags.
    static fn init(
        frame_r: Rect,
        visible_r: Rect,
        safe: Insets,
        aux_left_w: f32,
        aux_right_w: f32,
        backing_scale: f32,
        flags_bits: u32,
    ): WindowDisplayMetrics {
        return WindowDisplayMetrics{
            frame: [frame_r.x, frame_r.y, frame_r.w, frame_r.h],
            visible: [visible_r.x, visible_r.y, visible_r.w, visible_r.h],
            safe_insets: [nonnegF32(safe.left), nonnegF32(safe.top), nonnegF32(safe.right), nonnegF32(safe.bottom)],
            aux_top_left_w: nonnegF32(aux_left_w),
            aux_top_right_w: nonnegF32(aux_right_w),
            scale: if (isFiniteF32(backing_scale) && backing_scale > 0.0) backing_scale else 1.0,
            flags: flags_bits,
        };
    }

    /// Standard desktop display preset (`1920x1080` or custom size, top-left origin, primary).
    static fn desktop(w: f32, h: f32, backing_scale: f32, top_bar_h: f32, bottom_dock_h: f32): WindowDisplayMetrics {
        const fw = nonnegF32(w);
        const fh = nonnegF32(h);
        const tb = nonnegF32(top_bar_h);
        const db = nonnegF32(bottom_dock_h);
        const vis_h = nonnegF32(fh - tb - db);
        return WindowDisplayMetrics.init(
            Rect.init(0.0, 0.0, fw, fh),
            Rect.init(0.0, tb, fw, vis_h),
            Insets.zero(),
            0.0,
            0.0,
            backing_scale,
            DISPLAY_IS_PRIMARY | DISPLAY_TOP_LEFT_ORIGIN,
        );
    }

    /// Notched laptop display preset (e.g. MacBook Pro 14"/16" with top housing notch & ear regions).
    static fn notched(w: f32, h: f32, notch_h: f32, ear_w: f32, backing_scale: f32): WindowDisplayMetrics {
        const fw = nonnegF32(w);
        const fh = nonnegF32(h);
        const nh = nonnegF32(notch_h);
        const ew = nonnegF32(ear_w);
        return WindowDisplayMetrics.init(
            Rect.init(0.0, 0.0, fw, fh),
            Rect.init(0.0, nh, fw, nonnegF32(fh - nh)),
            Insets{ left: 0.0, top: nh, right: 0.0, bottom: 0.0, specified: true },
            ew,
            ew,
            backing_scale,
            DISPLAY_HAS_NOTCH | DISPLAY_IS_PRIMARY,
        );
    }

    /// Bridges from Phase 1 `host.DisplayMetrics` (48-byte snapshot).
    static fn fromHostDisplay(h: HostDisplayMetrics): WindowDisplayMetrics {
        return WindowDisplayMetrics{
            frame: [h.frame_x, h.frame_y, h.frame_w, h.frame_h],
            visible: [h.vis_x, h.vis_y, h.vis_w, h.vis_h],
            safe_insets: [0.0, 0.0, 0.0, 0.0],
            aux_top_left_w: 0.0,
            aux_top_right_w: 0.0,
            scale: if (isFiniteF32(h.scale) && h.scale > 0.0) h.scale else 1.0,
            flags: h.flags,
        };
    }

    /// Converts down to Phase 1 `host.DisplayMetrics` for FFI interop.
    fn toHostDisplay(display_id: u32, refresh_hz: f32): HostDisplayMetrics {
        return HostDisplayMetrics{
            frame_x: _.frame[0],
            frame_y: _.frame[1],
            frame_w: _.frame[2],
            frame_h: _.frame[3],
            vis_x: _.visible[0],
            vis_y: _.visible[1],
            vis_w: _.visible[2],
            vis_h: _.visible[3],
            scale: _.backingScale(),
            refresh_hz: if (isFiniteF32(refresh_hz) && refresh_hz > 0.0) refresh_hz else 60.0,
            display_id: display_id,
            flags: _.flags,
        };
    }

    fn hasNotch(): bool { return (_.flags & DISPLAY_HAS_NOTCH) != 0; }
    fn isPrimary(): bool { return (_.flags & DISPLAY_IS_PRIMARY) != 0; }
    fn topLeftOrigin(): bool { return (_.flags & DISPLAY_TOP_LEFT_ORIGIN) != 0; }

    fn frameRect(): Rect { return Rect.init(_.frame[0], _.frame[1], _.frame[2], _.frame[3]); }
    fn visibleRect(): Rect { return Rect.init(_.visible[0], _.visible[1], _.visible[2], _.visible[3]); }

    fn safeInsets(): Insets {
        return Insets{
            left: _.safe_insets[0],
            top: _.safe_insets[1],
            right: _.safe_insets[2],
            bottom: _.safe_insets[3],
            specified: true,
        };
    }

    /// Usable safe-area rect inside `frameRect()` after subtracting `safe_insets`.
    fn safeAreaRect(): Rect {
        const f = _.frameRect();
        const l = nonnegF32(_.safe_insets[0]);
        const t = nonnegF32(_.safe_insets[1]);
        const r = nonnegF32(_.safe_insets[2]);
        const b = nonnegF32(_.safe_insets[3]);
        return Rect.init(f.x + l, f.y + t, nonnegF32(f.w - l - r), nonnegF32(f.h - t - b));
    }

    /// Left ear region beside a top camera notch, or zero rect if un-notched.
    fn notchLeftEarRect(): Rect {
        if (!_.hasNotch() || !(_.aux_top_left_w > 0.0) || !(_.safe_insets[1] > 0.0)) return Rect.zero();
        return Rect.init(_.frame[0], _.frame[1], _.aux_top_left_w, _.safe_insets[1]);
    }

    /// Right ear region beside a top camera notch, or zero rect if un-notched.
    fn notchRightEarRect(): Rect {
        if (!_.hasNotch() || !(_.aux_top_right_w > 0.0) || !(_.safe_insets[1] > 0.0)) return Rect.zero();
        const x = _.frame[0] + nonnegF32(_.frame[2] - _.aux_top_right_w);
        return Rect.init(x, _.frame[1], _.aux_top_right_w, _.safe_insets[1]);
    }

    /// Effective positive backing pixel scale factor (defaults to `1.0`).
    fn backingScale(): f32 {
        return if (isFiniteF32(_.scale) && _.scale > 0.0) _.scale else 1.0;
    }

    /// Physical framebuffer dimensions `(w_px, h_px)` for `frameRect()`.
    fn physicalSize(): Size {
        const s = _.backingScale();
        return Size.init(@round(nonnegF32(_.frame[2]) * s), @round(nonnegF32(_.frame[3]) * s));
    }

    /// Converts logical points to physical pixels using this display's backing scale.
    fn pointsToPixels(pt: f32): f32 { return pt * _.backingScale(); }
    /// Converts physical pixels to logical points using this display's backing scale.
    fn pixelsToPoints(px: f32): f32 { return px / _.backingScale(); }

    /// Centers a window of size `(win_w, win_h)` inside `visibleRect()`.
    fn centerInVisible(win_w: f32, win_h: f32): Rect {
        const v = _.visibleRect();
        const cw = nonnegF32(win_w);
        const ch = nonnegF32(win_h);
        const x = v.x + (v.w - cw) * 0.5;
        const y = v.y + (v.h - ch) * 0.5;
        return Rect.init(@round(x), @round(y), cw, ch);
    }

    /// Clamps a proposed window origin `(x, y)` so a `(win_w, win_h)` rect stays inside `visibleRect()`.
    fn clampOriginInVisible(x: f32, y: f32, win_w: f32, win_h: f32): Rect {
        const v = _.visibleRect();
        const cw = nonnegF32(win_w);
        const ch = nonnegF32(win_h);
        const max_x = v.x + nonnegF32(v.w - cw);
        const max_y = v.y + nonnegF32(v.h - ch);
        const cx = if (!isFiniteF32(x) || x < v.x) v.x else if (x > max_x) max_x else x;
        const cy = if (!isFiniteF32(y) || y < v.y) v.y else if (y > max_y) max_y else y;
        return Rect.init(cx, cy, cw, ch);
    }

    /// True when `r` has positive intersection area with `frameRect()`.
    fn intersectsRect(r: Rect): bool {
        if (!finiteRect(r) || !(r.w > 0.0 && r.h > 0.0)) return false;
        const inter = clipTo(_.frameRect(), r);
        return inter.w > 0.0 && inter.h > 0.0;
    }

    fn eql(other: WindowDisplayMetrics): bool {
        return _.frame[0] == other.frame[0] && _.frame[1] == other.frame[1]
            && _.frame[2] == other.frame[2] && _.frame[3] == other.frame[3]
            && _.visible[0] == other.visible[0] && _.visible[1] == other.visible[1]
            && _.visible[2] == other.visible[2] && _.visible[3] == other.visible[3]
            && _.safe_insets[0] == other.safe_insets[0] && _.safe_insets[1] == other.safe_insets[1]
            && _.safe_insets[2] == other.safe_insets[2] && _.safe_insets[3] == other.safe_insets[3]
            && _.aux_top_left_w == other.aux_top_left_w && _.aux_top_right_w == other.aux_top_right_w
            && _.scale == other.scale && _.flags == other.flags;
    }
}

// ============================================================================
// LiveBox Runtime & Embedded Native Viewport Tracking (`live_box.blood`)
// ============================================================================

/// True for group container kinds eligible for paint-only `LiveBox` backgrounds.
pub fn liveGroup(k: NodeKind): bool {
    switch (k) {
        .Row, .Col, .Stack => return true,
        else => return false,
    }
}

fn nodeKindEq(a: NodeKind, b: NodeKind): bool {
    switch (a) {
        .Row x => switch (b) { .Row y => return x == y, else => return false },
        .Col x => switch (b) { .Col y => return x == y, else => return false },
        .Stack => switch (b) { .Stack => return true, else => return false },
        .Grid x => switch (b) { .Grid y => return x.at == y.at && x.cols == y.cols, else => return false },
        .Scroll => switch (b) { .Scroll => return true, else => return false },
        .List x => switch (b) { .List y => return x == y, else => return false },
        .Text => switch (b) { .Text => return true, else => return false },
        .Button => switch (b) { .Button => return true, else => return false },
        .Spacer => switch (b) { .Spacer => return true, else => return false },
        .Icon => switch (b) { .Icon => return true, else => return false },
        .Surface x => switch (b) { .Surface y => return x == y, else => return false },
    }
}

/// Validates the final sampled styles of all declared `LiveAt` bindings in `Decl` against
/// `Shown`, including changes made after `live_box`. Rejects the whole binding set on an
/// incompatible surface (vibrancy, gradient, glass, frost), invalid bounds/alpha, or stale row.
pub fn liveBindingsOkSlab(d: &Decl, s: &Shown): bool {
    let next: usize = 0;
    const items = d.live_boxes.asSlice();
    let idx: usize = 0;
    while (idx < items.len) : (idx += 1) {
        const item = items[idx];
        const i: usize = item.node as usize;
        if (i < next || i >= d.len() || i >= s.id.len || item.node >= s.exiting_from) return false;
        if (!d.id.buf[i].eql(s.id.buf[i]) || !nodeKindEq(d.kind.buf[i], s.kind.buf[i]) || !liveGroup(s.kind.buf[i])) {
            return false;
        }
        const st = s.style.buf[i];
        if (st.vibrancy || st.gradient != null || isGlassStyle(st) || st.frost != 0.0) return false;
        const pres = s.presented.buf[i];
        const cl = s.clip.buf[i];
        const al = s.alpha.buf[i];
        if (!paintBoundsOk(pres) || !paintBoundsOk(cl) || !(al >= 0.0 && al <= 1.0)) return false;
        if (maxClipRadius(resolveCorners(st, pres).radii) > PAINT_HALF_MAX) return false;
        next = i + 1;
    }
    return true;
}

/// Records the most recently emitted background quad in `fb.quads` as a `LiveTarget` for `item`.
pub fn recordLiveFromShown(fb: *FrameBuffers, item: LiveAt, s: &Shown): void ! RaiiColError {
    if (fb.quads.len == 0) return;
    const i: usize = item.node as usize;
    if (i >= s.presented.len || i >= s.alpha.len || i >= s.clip.len || i >= s.style.len) return;
    const q_idx = fb.quads.len - 1;
    const qinst = fb.quads.buf[q_idx];
    const st = s.style.buf[i];
    fb.live_targets.push(LiveTarget{
        slot: item.slot,
        quad_idx: q_idx as u32,
        at: s.presented.buf[i],
        alpha: s.alpha.buf[i],
        clip: s.clip.buf[i],
        flags: qinst.flags,
        capsule: st.corners == CornerShape.Capsule || st.corners == CornerShape.Circle,
        expected: qinst,
    })?;
}

/// Resolved external/native viewport slot attached to a `LiveBox` (e.g. CapSurf browser viewport).
pub struct LiveViewportSlot {
    slot_id: u32 = 0,
    node: u32 = NO_NODE,
    bounds: Rect = Rect{},
    clip: Rect = Rect{},
    fill: Color = Color.clear(),
    visible: bool = false,
    dirty: bool = false,

    fn eql(other: LiveViewportSlot): bool {
        return _.slot_id == other.slot_id && _.node == other.node
            && _.bounds.eql(other.bounds) && _.clip.eql(other.clip)
            && _.fill.eql(other.fill) && _.visible == other.visible;
    }
}

/// High-level `LiveBox` runtime manager coordinating paint-only live fills and embedded native
/// subview/viewport bindings on top of `FrameBuffers.applyLive`.
pub struct LiveBoxTracker {
    slots: ManagedVec<LiveViewportSlot>,
    values: ManagedVec<LiveBox>,
    apply_count: u64 = 0,
    reject_count: u64 = 0,
    retire_count: u64 = 0,

    static fn init(alloc: std.mem.Allocator): LiveBoxTracker {
        return LiveBoxTracker{
            slots: ManagedVec<LiveViewportSlot>.init(alloc),
            values: ManagedVec<LiveBox>.init(alloc),
        };
    }

    /// Registers or updates a live slot value (for paint-only fill or native viewport rect).
    fn setSlot(*_, slot_id: u32, box_val: LiveBox): void ! RaiiColError {
        const idx: usize = slot_id as usize;
        while (_.values.len <= idx) {
            _.values.push(LiveBox{ fill: Color.clear(), rect: null })?;
        }
        _.values.buf[idx] = box_val;
        let sl = _.slots.asMutSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].slot_id == slot_id) {
                sl[i].fill = box_val.fill;
                if (r := box_val.rect) {
                    sl[i].bounds = r;
                    sl[i].visible = r.w > 0.0 && r.h > 0.0;
                }
                sl[i].dirty = true;
                return;
            }
        }
        const b_rect = box_val.rect ?? Rect.zero();
        _.slots.push(LiveViewportSlot{
            slot_id: slot_id,
            bounds: b_rect,
            clip: Rect.zero(),
            fill: box_val.fill,
            visible: b_rect.w > 0.0 && b_rect.h > 0.0,
            dirty: true,
        })?;
    }

    /// Syncs declared live viewport geometry from `Shown` after Phase 3 commit.
    fn syncFromShown(*_, decl: &Decl, shown: &Shown): bool ! RaiiColError {
        if (!liveBindingsOkSlab(decl, shown)) return false;
        const items = decl.live_boxes.asSlice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            const item = items[i];
            const ni: usize = item.node as usize;
            const at = shown.presented.buf[ni];
            const cl = shown.clip.buf[ni];
            const al = shown.alpha.buf[ni];
            const vis = al > 0.0 && at.w > 0.0 && at.h > 0.0;
            let found = false;
            let j: usize = 0;
            let sl = _.slots.asMutSlice();
            while (j < sl.len) : (j += 1) {
                if (sl[j].slot_id == item.slot) {
                    sl[j].node = item.node;
                    sl[j].bounds = at;
                    sl[j].clip = cl;
                    sl[j].visible = vis;
                    sl[j].dirty = false;
                    found = true;
                    break;
                }
            }
            if (!found) {
                _.slots.push(LiveViewportSlot{
                    slot_id: item.slot,
                    node: item.node,
                    bounds: at,
                    clip: cl,
                    fill: Color.clear(),
                    visible: vis,
                    dirty: false,
                })?;
            }
        }
        return true;
    }

    /// Applies the current `values` batch to `fb` on an idle or active frame; tracks retries vs retires.
    fn applyTo(*_, fb: *FrameBuffers): bool {
        const was_valid = fb.isLiveValid();
        const ok = fb.applyLive(_.values.asSlice());
        if (ok) {
            _.apply_count += 1;
        } else {
            _.reject_count += 1;
            if (was_valid && !fb.isLiveValid()) _.retire_count += 1;
        }
        return ok;
    }

    fn slot(slot_id: u32): LiveViewportSlot? {
        const sl = _.slots.asSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].slot_id == slot_id) return sl[i];
        }
        return null;
    }

    fn clear(*_) {
        _.slots.clearRetainingCapacity();
        _.values.clearRetainingCapacity();
    }

    fn deinit(*_) { _.slots.deinit(); _.values.deinit(); }
    ~init() { _.deinit(); }
}

// ============================================================================
// Surface Registry & Zero-Alloc Stable Triangle Resolution (`surface.blood`)
// ============================================================================

/// Tracks committed `SurfacePlacement`s across frames to determine `PRESENT_SYNC_TX` lockstep.
pub struct SurfaceRegistry {
    prev: ManagedVec<SurfacePlacement>,
    curr: ManagedVec<SurfacePlacement>,
    dirty: bool = false,
    sync_transitions: u64 = 0,

    static fn init(alloc: std.mem.Allocator): SurfaceRegistry {
        return SurfaceRegistry{
            prev: ManagedVec<SurfacePlacement>.init(alloc),
            curr: ManagedVec<SurfacePlacement>.init(alloc),
        };
    }

    /// Collects placements from `decl`/`shown`, compares against previous frame, and updates `dirty`.
    fn commit(*_, decl: &Decl, shown: *Shown): bool ! RaiiColError {
        shown.surfaces.clearRetainingCapacity();
        collectSurfaces(decl, shown)?;
        return _.update(shown.surfaces.asSlice());
    }

    /// Updates registry from an already-collected slice of `SurfacePlacement`s.
    fn update(*_, next_surfaces: []const SurfacePlacement): bool ! RaiiColError {
        _.prev.clearRetainingCapacity();
        let i: usize = 0;
        const cs = _.curr.asSlice();
        while (i < cs.len) : (i += 1) { _.prev.push(cs[i])?; }
        _.curr.clearRetainingCapacity();
        i = 0;
        while (i < next_surfaces.len) : (i += 1) { _.curr.push(next_surfaces[i])?; }
        _.dirty = surfacesDiffer(_.prev.asSlice(), _.curr.asSlice());
        if (_.dirty) _.sync_transitions += 1;
        return _.dirty;
    }

    /// Resolved placement of native surface `slot_id` in the most recently committed frame.
    fn surface(slot_id: u32): SurfacePlacement? {
        const cs = _.curr.asSlice();
        let i: usize = 0;
        while (i < cs.len) : (i += 1) {
            if (cs[i].slot_id == slot_id) return cs[i];
        }
        return null;
    }

    fn surfaces(): []const SurfacePlacement { return _.curr.asSlice(); }
    fn surfacesChanged(): bool { return _.dirty; }

    fn visibleCount(): usize {
        let count: usize = 0;
        const cs = _.curr.asSlice();
        let i: usize = 0;
        while (i < cs.len) : (i += 1) {
            if (cs[i].visible) count += 1;
        }
        return count;
    }

    fn overlayCount(): usize {
        let count: usize = 0;
        const cs = _.curr.asSlice();
        let i: usize = 0;
        while (i < cs.len) : (i += 1) {
            if (cs[i].overlay) count += 1;
        }
        return count;
    }

    fn clear(*_) {
        _.prev.clearRetainingCapacity();
        _.curr.clearRetainingCapacity();
        _.dirty = false;
    }

    fn deinit(*_) { _.prev.deinit(); _.curr.deinit(); }
    ~init() { _.deinit(); }
}

struct TriClipCache {
    valid: bool = false,
    has_slot: bool = false,
    node: u32 = NO_NODE,
    local: Rect = Rect{},
    eff: Rect = Rect{},
    eff_r: [4]f32 = [0.0, 0.0, 0.0, 0.0],
    clip_ix: u32 = NO_CLIP,
}

fn scaleTri(t: TriInst, sx: f32, sy: f32): TriInst {
    if (sx == 1.0 && sy == 1.0) return t;
    return TriInst{
        a: [t.a[0] * sx, t.a[1] * sy],
        b: [t.b[0] * sx, t.b[1] * sy],
        c: [t.c[0] * sx, t.c[1] * sy],
        ink_a: t.ink_a,
        ink_b: t.ink_b,
        ink_c: t.ink_c,
        meta: t.meta,
    };
}

fn declClipsChildren(decl: &Decl, node: usize): bool {
    if (node >= decl.kind.len) return false;
    switch (decl.kind.buf[node]) {
        .Scroll, .List => return true,
        else => return false,
    }
}

fn clipLocalScaled(
    node_clip: Rect, node_r: [4]f32, local_clip: Rect, at: Rect, sx: f32, sy: f32,
): struct { rect: Rect, radii: [4]f32 } {
    if (isNoClip(local_clip)) return .{ rect: node_clip, radii: node_r };
    const world = Rect.init(
        at.x + local_clip.x * sx,
        at.y + local_clip.y * sy,
        nonnegF32(local_clip.w * sx),
        nonnegF32(local_clip.h * sy),
    );
    const cb = clipRoundedTo(node_clip, node_r, world, [0.0, 0.0, 0.0, 0.0]);
    return .{ rect: cb.rect, radii: cb.radii };
}

fn scaleHalf4(c: [4]f16, a_mul: f32): [4]f16 {
    const r: f32 = @floatCast(c[0]);
    const g: f32 = @floatCast(c[1]);
    const b: f32 = @floatCast(c[2]);
    const a: f32 = @floatCast(c[3]);
    return [@floatCast(r * a_mul), @floatCast(g * a_mul), @floatCast(b * a_mul), @floatCast(a * a_mul)];
}

fn triStyled(t: TriInst, clip_ix: u32, alpha: f32, overlay: bool): TriInst {
    const a_mul = clamp01(alpha);
    const next_flags: u32 = t.meta[1] | (if (overlay) 4 as u32 else 0 as u32);
    return TriInst{
        a: t.a,
        b: t.b,
        c: t.c,
        ink_a: scaleHalf4(t.ink_a, a_mul),
        ink_b: scaleHalf4(t.ink_b, a_mul),
        ink_c: scaleHalf4(t.ink_c, a_mul),
        meta: [clip_ix, next_flags, t.meta[2], t.meta[3]],
    };
}

fn pushShownRoundedClip(shown: *Shown, clip_r: Rect, radii: [4]f32): u32 ! RaiiColError {
    if (isNoClip(clip_r)) return NO_CLIP;
    const n = shown.clips.len;
    if (shown.clip_slot_radii.len > n) shown.clip_slot_radii.truncate(n);
    const zr: [4]f32 = [0.0, 0.0, 0.0, 0.0];
    while (shown.clip_slot_radii.len < n) { shown.clip_slot_radii.push(zr)?; }
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const cr = shown.clip_slot_radii.buf[i];
        if (sameRectBits(shown.clips.buf[i], clip_r) && cr[0] == radii[0] && cr[1] == radii[1] && cr[2] == radii[2] && cr[3] == radii[3]) {
            return i as u32;
        }
    }
    const ix: u32 = n as u32;
    shown.clips.push(clip_r)?;
    shown.clip_slot_radii.push(radii)?;
    return ix;
}

fn emitTriAt(decl: &Decl, ta: TriAt, cache: *TriClipCache, shown: *Shown): void ! RaiiColError {
    const node: usize = ta.node as usize;
    if (node >= shown.presented.len) return;
    const alpha = clamp01(shown.alpha.buf[node]);
    if (!(alpha > 0.0)) return;
    const at = shown.presented.buf[node];
    const st = shown.style.buf[node];
    const sx = shown.scaleAt(node);
    const sy = shown.scaleYAt(node);
    if (!(cache.valid && cache.node == ta.node && sameRectBits(cache.local, ta.clip))) {
        if (!isNoClip(ta.clip) && (!finiteRect(ta.clip) || !(ta.clip.w > 0.0 && ta.clip.h > 0.0))) {
            return;
        }
        const base_r = shown.clipRadiiAt(node);
        let node_clip = shown.clip.buf[node];
        let node_r = base_r;
        if (st.clip_children || declClipsChildren(decl, node)) {
            const ib = innerClipBox(st, at);
            const cb = clipRoundedTo(node_clip, node_r, ib.rect, ib.radii);
            node_clip = cb.rect;
            node_r = cb.radii;
        }
        const eff_res = clipLocalScaled(node_clip, node_r, ta.clip, at, sx, sy);
        cache.valid = true;
        cache.has_slot = false;
        cache.node = ta.node;
        cache.local = ta.clip;
        cache.eff = eff_res.rect;
        cache.eff_r = eff_res.radii;
        cache.clip_ix = NO_CLIP;
    }
    const tri = scaleTri(ta.tri, sx, sy);
    if (!triInClip(tri, at.x, at.y, cache.eff)) return;
    let clip_ix: u32 = NO_CLIP;
    if (cache.has_slot) {
        clip_ix = cache.clip_ix;
    } else {
        if (isNoClip(cache.eff) || (cache.eff.w > 0.0 && cache.eff.h > 0.0)) {
            clip_ix = pushShownRoundedClip(shown, cache.eff, cache.eff_r)?;
        }
        cache.clip_ix = clip_ix;
        cache.has_slot = true;
    }
    shown.tris.push(triStyled(tri, clip_ix, alpha, st.overlay))?;
    shown.tri_nodes.push(ta.node)?;
}

fn reverseTriPair(tris: []TriInst, nodes: []u32, lo_in: usize, hi_in: usize) {
    let l = lo_in;
    let r = hi_in;
    while (l + 1 < r) {
        r -= 1;
        const tt = tris[l];
        tris[l] = tris[r];
        tris[r] = tt;
        const tn = nodes[l];
        nodes[l] = nodes[r];
        nodes[r] = tn;
        l += 1;
    }
}

fn rotateTriPair(tris: []TriInst, nodes: []u32, lo: usize, mid: usize, hi: usize) {
    if (lo < mid && mid < hi) {
        reverseTriPair(tris, nodes, lo, mid);
        reverseTriPair(tris, nodes, mid, hi);
        reverseTriPair(tris, nodes, lo, hi);
    }
}

/// Stably sorts `tris[from_ix..to_ix]` and parallel `nodes[from_ix..to_ix]` in-place by ascending
/// owning node with zero heap allocations, preserving submission order for equal-node triangles.
pub fn stableSortTrisByNode(tris: []TriInst, nodes: []u32, from_ix: usize, to_ix: usize) {
    if (to_ix <= from_ix + 1) return;
    const n = to_ix - from_ix;
    let width: usize = 1;
    while (width < n) {
        let lo = from_ix;
        while (lo + width < to_ix) {
            const mid = lo + width;
            const hi = if (to_ix - mid > width) mid + width else to_ix;
            let i = lo;
            let j = mid;
            while (i < j && j < hi) {
                if (nodes[i] <= nodes[j]) {
                    i += 1;
                } else {
                    let k = j + 1;
                    while (k < hi && nodes[k] < nodes[i]) : (k += 1) {}
                    rotateTriPair(tris, nodes, i, j, k);
                    i += k - j;
                    j = k;
                }
            }
            lo = hi;
        }
        if (width > n / 2) break;
        width *= 2;
    }
}

/// Phase 3 helper: resolves every declared `TriInst` in `decl.tris` into `shown.tris` (and
/// parallel `shown.tri_nodes`) in node-local coordinates, ordered base-before-overlay and stably
/// sorted by ascending owning node within each layer so draw-band interleaving is culling-invariant.
pub fn resolveTris(decl: &Decl, shown: *Shown): void ! RaiiColError {
    if (decl.tris.len == 0) return;
    const n = shown.presented.len;
    let any_ov = false;
    let cache = TriClipCache{};
    const base_from = shown.tris.len;
    let base_sorted = true;
    let prev_base: u32 = 0;
    let has_base = false;
    const decl_tris = decl.tris.asSlice();
    let idx: usize = 0;
    while (idx < decl_tris.len) : (idx += 1) {
        const ta = decl_tris[idx];
        const node: usize = ta.node as usize;
        if (node >= n) continue;
        if (shown.style.buf[node].overlay || triIsOverlay(ta.tri)) {
            any_ov = true;
        } else {
            const before = shown.tris.len;
            emitTriAt(decl, ta, *cache, shown)?;
            if (shown.tris.len > before) {
                if (has_base && ta.node < prev_base) base_sorted = false;
                prev_base = ta.node;
                has_base = true;
            }
        }
    }
    const base_to = shown.tris.len;
    if (!base_sorted && shown.tri_nodes.len == base_to) {
        stableSortTrisByNode(shown.tris.asMutSlice(), shown.tri_nodes.asMutSlice(), base_from, base_to);
    }
    if (any_ov) {
        const ov_from = base_to;
        let ov_sorted = true;
        let prev_ov: u32 = 0;
        let has_ov = false;
        idx = 0;
        while (idx < decl_tris.len) : (idx += 1) {
            const ta = decl_tris[idx];
            const node: usize = ta.node as usize;
            if (node >= n) continue;
            if (shown.style.buf[node].overlay || triIsOverlay(ta.tri)) {
                const before = shown.tris.len;
                emitTriAt(decl, ta, *cache, shown)?;
                if (shown.tris.len > before) {
                    if (has_ov && ta.node < prev_ov) ov_sorted = false;
                    prev_ov = ta.node;
                    has_ov = true;
                }
            }
        }
        const ov_to = shown.tris.len;
        if (!ov_sorted && shown.tri_nodes.len == ov_to) {
            stableSortTrisByNode(shown.tris.asMutSlice(), shown.tri_nodes.asMutSlice(), ov_from, ov_to);
        }
    }
}
