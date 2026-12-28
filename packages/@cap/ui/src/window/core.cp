// Origin: Ported from _ref/blood/pkg/ui/window/core.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Host-independent window core (`WindowCore`): GPU `FrameBuffers` & `RenderQueue` ownership,
// onscreen/offscreen `PendingSubmit` coalescing, `SurfacePlacement` diff tracking for automatic
// `PRESENT_SYNC_TX`, moving `TextRun` auto-loosening (`syncMovingRunLoose` / `restoreAutoLoose`),
// per-slot ghost-image invalidation watermark ledger, IME cursor/cancel staging, and integrated
// `WindowInputMachine` state transitions.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    ExternalSlot, FrameBuffers, HostEvent, Id, ImageId, ImageInst, NO_KEY, RUN_TRIM_CAP,
    RUN_WRAP_HEIGHT_RATIO, Rect, TextRun, ThemeKind, absF32, isFiniteF32, nonnegF32,
} from "../gpu/abi.cp";
import { Fence, PlanError, RenderQueue, ResourceId } from "../gpu/renderQueue.cp";
import { EncodeDecl, EncodeShown } from "../gpu/encodePrimitives.cp";
import { encodeGpuFiltered, ensureFrameBuffersFor } from "../gpu/encode.cp";
import {
    A11yUpdate, HostImeCursor, PRESENT_OFFSCREEN, PRESENT_SYNC_TX, WINDOW_LIGHT,
} from "../host/fakeShell.cp";
import {
    Cause, FrameKind, SurfacePlacement, nextImageStamp, surfacesDiffer,
} from "../slab/slab.cp";
import { growVec } from "./reserve.cp";
import {
    WindowInputMachine, WindowInputTransition,
} from "./coreEvents.cp";

// ============================================================================
// Constants & Value Records (`core.blood`)
// ============================================================================

/// Non-zero rejection code returned by `WindowHost.close` when a windowed surface is closed
/// off its owning UI thread (`UI_CLOSE_WRONG_THREAD` in `ui_host_abi.h`).
pub const CLOSE_WRONG_THREAD: u64 = 1;

/// Sentinel stored in `WindowCore.image_invalid_seq` for a released tracked slot until reused.
pub const IMAGE_INVALID_RELEASED: u64 = std.math.maxInt(u64);

/// Per-slot tracking ceiling matching the 256-slot limit on Metal/wgpu/D3D12 backends.
pub const MAX_TRACKED_IMAGE_SLOTS: usize = 256;

/// Converts a boolean into a `0`/`1` ABI flag word.
pub fn shellFlag(b: bool): u64 { return if (b) 1 else 0; }

/// Copies `s` into an owned `OwnedBytes` buffer for host ABI calls.
pub fn shellBytes(alloc: std.mem.Allocator, s: []const u8): OwnedBytes ! RaiiColError {
    let b = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) b.~init();
    if (s.len > 0) b.appendSlice(s)?;
    ok = true;
    return b;
}

/// Coalesced unsubmitted encoded frame state (joined `FrameKind` and OR'd surface sync).
pub struct PendingSubmit {
    pending: bool = false,
    kind: FrameKind = FrameKind.Idle,
    sync_surfaces: bool = false,

    static fn none(): PendingSubmit { return PendingSubmit{}; }

    fn record(*_, kind: FrameKind, surf_changed: bool) {
        _.kind = if (_.pending) FrameKind.join(_.kind, kind) else kind;
        _.sync_surfaces = _.sync_surfaces || surf_changed;
        _.pending = true;
    }

    fn clear(*_) {
        _.pending = false;
        _.kind = FrameKind.Idle;
        _.sync_surfaces = false;
    }

    fn eql(other: PendingSubmit): bool {
        return _.pending == other.pending
            && _.kind.eql(other.kind)
            && _.sync_surfaces == other.sync_surfaces;
    }
}

/// The two numbers every `present` sends: `flags` (bit 0 = active, bits 1..2 = frame kind)
/// and `sidebar_w_milli` (unified-toolbar sidebar width in 1/256 logical points).
pub struct PresentArgs {
    flags: u64 = 0,
    sidebar_w_milli: u64 = 0,

    fn eql(other: PresentArgs): bool {
        return _.flags == other.flags && _.sidebar_w_milli == other.sidebar_w_milli;
    }
}

/// Resolved `(FrameKind, extra_flags)` for an onscreen or offscreen present flush.
pub struct ResolvedSubmit {
    kind: FrameKind = FrameKind.Idle,
    extra_flags: u64 = 0,
}

/// Snapshot of a window's logical size, backing pixel scale, and key-focus state.
pub struct WindowInfo {
    w: f32 = 0.0,
    h: f32 = 0.0,
    scale: f32 = 1.0,
    focused: bool = false,

    fn eql(other: WindowInfo): bool {
        return _.w == other.w && _.h == other.h && _.scale == other.scale && _.focused == other.focused;
    }
}

/// Previous onscreen `TextRun` layout anchor used to auto-loosen moving runs during active frames.
pub struct RunMotion {
    x: f32 = 0.0,
    y: f32 = 0.0,
    byte_len: u32 = 0,
    size_milli: u16 = 0,
    face: u8 = 0,
    auto_loose: bool = false,
}

/// Effective glyph anchor matching native text backends: centered/right-aligned runs track their
/// horizontal flush anchor, and single-line runs track their vertical midpoint.
pub struct RunAnchor {
    ax: f32 = 0.0,
    ay: f32 = 0.0,
}

pub fn runAnchor(r: TextRun): RunAnchor {
    const al: u8 = r.align_bits & 3;
    const ax: f32 = if (al == 1) (r.rect[0] + r.rect[2] * 0.5)
        else if (al == 2) (r.rect[0] + r.rect[2])
        else r.rect[0];
    const size_pt: f32 = (r.size_milli as f32) / 64.0;
    const single_line = (r.align_bits & RUN_TRIM_CAP) != 0 || r.rect[3] <= size_pt * RUN_WRAP_HEIGHT_RATIO;
    const ay: f32 = if (single_line) (r.rect[1] + r.rect[3] * 0.5) else r.rect[1];
    return RunAnchor{ ax: ax, ay: ay };
}

// ============================================================================
// `WindowCore` (Ported from `ui.engine.ShellCore`)
// ============================================================================

/// Host-independent core state of an in-process window: GPU `FrameBuffers` & `RenderQueue`,
/// coalesced onscreen/offscreen submission state, ghost-image invalidation watermark ledger,
/// moving-text auto-loosening tracker, IME/a11y/fullscreen latches, and `WindowInputMachine`.
pub struct WindowCore {
    alloc: std.mem.Allocator,
    handle: u64 = 0,
    theme: ThemeKind = ThemeKind.Dark,
    fb: FrameBuffers,
    gpu: RenderQueue,
    input: WindowInputMachine,
    info: WindowInfo = WindowInfo{},
    /// Unified-toolbar sidebar width in logical points.
    sidebar_w: f32 = 0.0,
    /// Number of frames encoded; not a receipt from the display.
    presented: u64 = 0,
    /// Sticky until consumed by the host, even if frames are coalesced.
    cancel_ime: bool = false,
    /// Committed IME cursor snapshot from the latest encoded frame.
    ime_cursor: HostImeCursor = HostImeCursor{},
    ime_dirty: bool = false,
    a11y_updates: u64 = 0,
    last_kind: FrameKind = FrameKind.Idle,
    /// Flags passed to the most recent `present_frame` submission.
    last_present_flags: u64 = 0,
    /// Deferred fullscreen toggle sent with the next flush.
    fullscreen: bool = false,
    /// Coalesced onscreen submission awaiting `present_frame`.
    pending_onscreen: PendingSubmit = PendingSubmit{},
    /// Coalesced offscreen submission awaiting `present_frame(..., PRESENT_OFFSCREEN)`.
    pending_offscreen: PendingSubmit = PendingSubmit{},
    /// Surface placements from the most recently encoded frame, used to OR `sync_surfaces`.
    last_surfaces: ManagedVec<SurfacePlacement>,
    /// Previous onscreen `TextRun` positions used to auto-loosen moving runs during active frames.
    last_runs: ManagedVec<RunMotion>,
    /// True after `encode` rebuilds `fb.runs` and before the next onscreen `syncMovingRunLoose`.
    runs_fresh: bool = false,
    /// True when at least one entry in `last_runs` is remembered as auto-loosened for re-presents.
    has_auto_loose: bool = false,
    /// True while `syncMovingRunLoose` has stamped `1.0` into `fb.runs` awaiting `restoreAutoLoose`.
    loose_applied: bool = false,
    /// Per-slot (`ImageId.raw - 1`) ghost-image invalidation watermark on `nextImageStamp()`.
    image_invalid_seq: ManagedVec<u64>,
    /// Conservative invalidation watermark for slots at or beyond `image_invalid_seq.len`.
    image_invalid_overflow: u64 = 0,

    /// Constructs a headless `WindowCore` (`handle == 0`, `device_gen == 1`).
    static fn init(alloc: std.mem.Allocator, theme: ThemeKind): WindowCore ! RaiiColError {
        let fb = FrameBuffers.init(alloc)?;
        let ok_fb = false;
        defer if (!ok_fb) fb.~init();
        let gpu = RenderQueue.init(alloc, 1)?;
        let ok_gpu = false;
        defer if (!ok_gpu) gpu.~init();
        ok_fb = true;
        ok_gpu = true;
        return WindowCore{
            alloc: alloc,
            handle: 0,
            theme: theme,
            fb: move fb,
            gpu: move gpu,
            input: WindowInputMachine.init(alloc),
            last_surfaces: ManagedVec<SurfacePlacement>.init(alloc),
            last_runs: ManagedVec<RunMotion>.init(alloc),
            image_invalid_seq: ManagedVec<u64>.init(alloc),
        };
    }

    /// Constructs a minimal headless `WindowCore` with empty `FrameBuffers` (used for pool spares).
    static fn empty(alloc: std.mem.Allocator, theme: ThemeKind): WindowCore ! RaiiColError {
        let gpu = RenderQueue.init(alloc, 1)?;
        let ok_gpu = false;
        defer if (!ok_gpu) gpu.~init();
        ok_gpu = true;
        return WindowCore{
            alloc: alloc,
            handle: 0,
            theme: theme,
            fb: FrameBuffers.empty(alloc),
            gpu: move gpu,
            input: WindowInputMachine.init(alloc),
            last_surfaces: ManagedVec<SurfacePlacement>.init(alloc),
            last_runs: ManagedVec<RunMotion>.init(alloc),
            image_invalid_seq: ManagedVec<u64>.init(alloc),
        };
    }

    /// Attaches a newly opened native host handle (setting `gpu.plan.device_gen = handle`).
    fn attachOpenedHandle(*_, handle: u64, w: f32, h: f32) {
        _.handle = handle;
        if (handle != 0) _.gpu.plan.device_gen = handle;
        _.info.w = nonnegF32(w);
        _.info.h = nonnegF32(h);
    }

    /// Attaches an adopted live native host handle and invalidates pre-adoption ghost images.
    fn attachAdoptedHandle(*_, adopted: u64): void ! RaiiColError {
        _.handle = adopted;
        if (adopted != 0) {
            _.gpu.plan.device_gen = adopted;
            _.noteHostAdopted()?;
        }
    }

    /// Whether this core holds a live non-zero native host handle.
    fn isOpen(): bool { return _.handle != 0; }

    /// Read-only view of the opaque generation-tagged host handle (`0` when headless or closed).
    fn hostHandle(): u64 { return _.handle; }

    /// Detaches the live host handle without closing it, clearing pending submissions and
    /// moving-run history so the caller can reopen or adopt it again. Returns `0` when headless.
    fn detachHost(*_): u64 {
        const h = _.handle;
        if (h == 0) return 0;
        _.handle = 0;
        _.pending_onscreen.clear();
        _.pending_offscreen.clear();
        _.last_runs.clearRetainingCapacity();
        _.runs_fresh = false;
        _.has_auto_loose = false;
        _.loose_applied = false;
        return h;
    }

    /// Finalizes a host close given the host's return code (`0` = closed, `CLOSE_WRONG_THREAD` = rejected).
    /// Leaves the handle and pending submissions intact on non-zero rejection for UI-thread retry.
    fn completeClose(*_, host_rc: u64): bool {
        if (_.handle == 0) return false;
        if (host_rc != 0) return false;
        * = _.detachHost();
        return true;
    }

    /// Encodes `decl` + `shown` into `fb` with ghost-image filtering, updates `RenderQueue`,
    /// checks `surfacesDiffer`, and coalesces onscreen & offscreen `PendingSubmit` records.
    fn encode(
        *_,
        decl: &EncodeDecl,
        shown: &EncodeShown,
        surfaces: []const SurfacePlacement,
        cancel_ime_flag: bool,
        next_ime_cursor: HostImeCursor,
        kind: FrameKind,
    ): void ! RaiiColError {
        _.cancel_ime = _.cancel_ime || cancel_ime_flag;
        if (!imeCursorEql(_.ime_cursor, next_ime_cursor)) {
            _.ime_cursor = next_ime_cursor;
            _.ime_dirty = true;
        }
        ensureFrameBuffersFor(*_.fb, decl, shown)?;
        encodeGpuFiltered(
            _.alloc,
            decl,
            shown,
            _.theme,
            _.image_invalid_seq.asSlice(),
            _.image_invalid_overflow,
            *_.fb,
        );
        growVec(*_.last_runs, _.fb.runs.capacity())?;
        _.runs_fresh = true;
        _.loose_applied = false;
        _.gpu.planFrom(&_.fb);
        _.presented += 1;
        _.last_kind = kind;

        const surf_changed = surfacesDiffer(_.last_surfaces.asSlice(), surfaces);
        if (surf_changed) {
            _.last_surfaces.clearRetainingCapacity();
            let i: usize = 0;
            while (i < surfaces.len) : (i += 1) {
                _.last_surfaces.push(surfaces[i])?;
            }
        }
        _.pending_onscreen.record(kind, surf_changed);
        _.pending_offscreen.record(kind, surf_changed);
    }

    /// Marks an already-populated `fb` as encoded (useful for headless / custom direct encoders).
    fn markEncoded(*_, surfaces: []const SurfacePlacement, kind: FrameKind): void ! RaiiColError {
        growVec(*_.last_runs, _.fb.runs.capacity())?;
        _.runs_fresh = true;
        _.loose_applied = false;
        _.gpu.planFrom(&_.fb);
        _.presented += 1;
        _.last_kind = kind;
        const surf_changed = surfacesDiffer(_.last_surfaces.asSlice(), surfaces);
        if (surf_changed) {
            _.last_surfaces.clearRetainingCapacity();
            let i: usize = 0;
            while (i < surfaces.len) : (i += 1) {
                _.last_surfaces.push(surfaces[i])?;
            }
        }
        _.pending_onscreen.record(kind, surf_changed);
        _.pending_offscreen.record(kind, surf_changed);
    }

    fn hasPendingSubmit(): bool { return _.pending_onscreen.pending; }
    fn hasPendingOffscreen(): bool { return _.pending_offscreen.pending; }

    /// Computes effective `(FrameKind, extra_flags)` for an onscreen or offscreen flush without
    /// consuming the pending record (so pre-call failures leave it intact).
    fn resolveSubmit(kind: FrameKind, extra_flags: u64): ResolvedSubmit {
        const offscreen = (extra_flags & PRESENT_OFFSCREEN) != 0;
        const eff_kind: FrameKind = if (offscreen) (
            if (_.pending_offscreen.pending) FrameKind.join(_.pending_offscreen.kind, kind) else kind
        ) else (
            if (_.pending_onscreen.pending) FrameKind.join(_.pending_onscreen.kind, kind) else kind
        );
        const eff_extra: u64 = if (!offscreen && _.pending_onscreen.pending && _.pending_onscreen.sync_surfaces)
            (extra_flags | PRESENT_SYNC_TX)
        else
            extra_flags;
        return ResolvedSubmit{ kind: eff_kind, extra_flags: eff_extra };
    }

    /// Clears only the drained onscreen or offscreen pending-submission slot after calling the host.
    fn clearSubmit(*_, extra_flags: u64) {
        if ((extra_flags & PRESENT_OFFSCREEN) != 0) {
            _.pending_offscreen.clear();
        } else {
            _.pending_onscreen.clear();
        }
    }

    // --- Ghost Image Invalidation Ledger ---

    /// Drops already-encoded ghost `ImageInst` entries naming `id` from `fb.images` in place
    /// without allocating, leaving live images (`0..ghost_images_from`) and any tail intact.
    fn scrubEncodedGhostImage(*_, id: ImageId) {
        const total = _.fb.images.len;
        const start = if (_.fb.ghost_images_from < total) _.fb.ghost_images_from else total;
        const end = if (_.fb.ghost_images_end < total) _.fb.ghost_images_end else total;
        if (start >= end) {
            _.fb.ghost_images_from = 0;
            _.fb.ghost_images_end = 0;
            return;
        }
        const raw = id.raw;
        let imgs = _.fb.images.asMutSlice();
        let dst = start;
        let src = start;
        while (src < end) : (src += 1) {
            const inst = imgs[src];
            if (inst.image != raw) {
                if (dst != src) imgs[dst] = inst;
                dst += 1;
            }
        }
        if (dst == end) {
            _.fb.ghost_images_end = end;
            return;
        }
        const new_end = dst;
        src = end;
        while (src < total) : (src += 1) {
            imgs[dst] = imgs[src];
            dst += 1;
        }
        _.fb.images.truncate(dst);
        if (new_end <= start) {
            _.fb.ghost_images_from = 0;
            _.fb.ghost_images_end = 0;
        } else {
            _.fb.ghost_images_end = new_end;
        }
    }

    fn growImageTracking(*_, target_len: usize): void ! RaiiColError {
        const target = if (target_len < MAX_TRACKED_IMAGE_SLOTS) target_len else MAX_TRACKED_IMAGE_SLOTS;
        if (target <= _.image_invalid_seq.len) return;
        const fill = _.image_invalid_overflow;
        _.image_invalid_seq.reserve(target - _.image_invalid_seq.len)?;
        while (_.image_invalid_seq.len < target) {
            _.image_invalid_seq.appendAssumeCapacity(fill);
        }
    }

    /// Conservatively invalidates all pre-adoption ghost image snapshots on an adopted core
    /// and pre-populates `MAX_TRACKED_IMAGE_SLOTS` entries so later releases stay zero-alloc.
    fn noteHostAdopted(*_): void ! RaiiColError {
        _.image_invalid_overflow = nextImageStamp();
        _.growImageTracking(MAX_TRACKED_IMAGE_SLOTS)?;
    }

    /// Marks tracked slot `id` released (pinned until reused) and scrubs queued ghosts without allocating.
    fn noteImageRelease(*_, id: ImageId) {
        if (id.isNone() || id.isExternal()) return;
        const idx: usize = (id.raw as usize) - 1;
        if (idx < _.image_invalid_seq.len) {
            _.image_invalid_seq.buf[idx] = IMAGE_INVALID_RELEASED;
        } else {
            _.image_invalid_overflow = nextImageStamp();
        }
        _.scrubEncodedGhostImage(id);
    }

    fn trackAndInvalidateImage(*_, id: ImageId): void ! RaiiColError {
        const idx: usize = (id.raw as usize) - 1;
        const stamp = nextImageStamp();
        if (idx < MAX_TRACKED_IMAGE_SLOTS) {
            _.growImageTracking(idx + 1)?;
            _.image_invalid_seq.buf[idx] = stamp;
        } else {
            _.image_invalid_overflow = stamp;
        }
        _.scrubEncodedGhostImage(id);
    }

    /// Records a completed `uploadImage` / `replaceImage` call; failed writes (`out.isNone()`)
    /// leave existing ghost image snapshots and queued frames intact.
    fn noteImageWrite(*_, prev_id: ImageId, out: ImageId): void ! RaiiColError {
        if (out.isNone()) return;
        if (!prev_id.isNone() && !prev_id.isExternal()) {
            _.trackAndInvalidateImage(prev_id)?;
        }
        if (!out.isExternal() && !out.eql(prev_id)) {
            _.trackAndInvalidateImage(out)?;
        }
    }

    /// Fails closed on exiting ghost images for borrowed-handle surfaces.
    fn disableGhostImages(*_) {
        _.image_invalid_overflow = IMAGE_INVALID_RELEASED;
    }

    // --- Moving TextRun Auto-Loosening ---

    /// Restores `TextRun.loose` from `1.0` back to `0.0` for entries stamped by the matching
    /// `syncMovingRunLoose` call while retaining `last_runs` history for active re-presents.
    fn restoreAutoLoose(*_) {
        if (!_.loose_applied || _.runs_fresh) {
            _.loose_applied = false;
            return;
        }
        const n = _.fb.runs.len;
        if (_.last_runs.len == n) {
            let runs_m = _.fb.runs.asMutSlice();
            const prevs = _.last_runs.asSlice();
            let i: usize = 0;
            while (i < n) : (i += 1) {
                const prev = prevs[i];
                if (!prev.auto_loose) continue;
                const r = runs_m[i];
                if (r.loose != 1.0 || prev.byte_len != r.byte_len || prev.size_milli != r.size_milli || prev.face != r.face) {
                    continue;
                }
                const anc = runAnchor(r);
                if (anc.ax == prev.x && anc.ay == prev.y) {
                    runs_m[i].loose = 0.0;
                }
            }
        }
        _.loose_applied = false;
    }

    /// Temporarily sets `TextRun.loose = 1.0` on onscreen runs whose effective layout anchor moved
    /// since the previous onscreen frame while `active` is true (when `shift == (0, 0)` and the
    /// caller left `loose == 0.0`), eliminating 1 px baseline snapping during layout animations.
    fn syncMovingRunLoose(*_, active: bool): void ! RaiiColError {
        if (_.loose_applied) _.restoreAutoLoose();
        const n = _.fb.runs.len;
        if (n == 0) {
            _.last_runs.clearRetainingCapacity();
            _.runs_fresh = false;
            _.has_auto_loose = false;
            return;
        }
        const fresh = _.runs_fresh;
        if (!active && !fresh && !_.has_auto_loose && _.last_runs.len == n) return;
        const prev_len = _.last_runs.len;
        const same_count = prev_len == n;
        if (n > prev_len) growVec(*_.last_runs, n)?;
        let runs_m = _.fb.runs.asMutSlice();
        let any_auto = false;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const r = runs_m[i];
            const anc = runAnchor(r);
            const prev = if (i < prev_len) _.last_runs.buf[i] else RunMotion{};
            const same_slot = same_count && prev.byte_len == r.byte_len && prev.size_milli == r.size_milli && prev.face == r.face;
            const was_ours = !fresh && same_slot && prev.auto_loose && anc.ax == prev.x && anc.ay == prev.y;
            const moved = same_slot && isFiniteF32(anc.ax) && isFiniteF32(anc.ay)
                && isFiniteF32(prev.x) && isFiniteF32(prev.y)
                && (absF32(anc.ax - prev.x) > 0.0001 || absF32(anc.ay - prev.y) > 0.0001);
            let next_auto = false;
            if (active && r.loose == 0.0 && r.shift[0] == 0.0 && r.shift[1] == 0.0 && (moved || was_ours)) {
                runs_m[i].loose = 1.0;
                next_auto = true;
            }
            if (next_auto) any_auto = true;
            const rec = RunMotion{
                x: anc.ax,
                y: anc.ay,
                byte_len: r.byte_len,
                size_milli: r.size_milli,
                face: r.face,
                auto_loose: next_auto,
            };
            if (i < prev_len) {
                _.last_runs.buf[i] = rec;
            } else {
                _.last_runs.push(rec)?;
            }
        }
        if (_.last_runs.len > n) _.last_runs.truncate(n);
        _.runs_fresh = false;
        _.has_auto_loose = any_auto;
        _.loose_applied = any_auto;
    }

    // --- Accessibility, Fullscreen, Present Args & External Slots ---

    fn noteAccess(*_, a: &A11yUpdate) {
        if (a.size() > 0) _.a11y_updates += 1;
    }

    fn toggleFullscreen(*_) { _.fullscreen = !_.fullscreen; }

    fn presentArgs(kind: FrameKind, active: bool): PresentArgs {
        const kind_bits: u64 = switch (kind) {
            .Idle => 0,
            .Paint => 2,
            .Relayout => 4,
            .Rebuild => 6,
        };
        const sw = nonnegF32(_.sidebar_w);
        const sidebar_w_milli: u64 = if (sw >= 1048576.0) 268435456 else ((sw * 256.0) as u64);
        return PresentArgs{
            flags: shellFlag(active) | kind_bits,
            sidebar_w_milli: sidebar_w_milli,
        };
    }

    /// Replaces or clears an external texture slot lease inside `RenderQueue`.
    fn replaceExternalSlot(*_, slot: ExternalSlot, bind_live: bool): bool {
        if (!_.gpu.retireSlot(slot)) return false;
        if (!bind_live) return true;
        return _.gpu.bindExternal(slot) != null;
    }

    /// Feeds one `HostEvent` into the embedded `WindowInputMachine` and updates `WindowInfo` on
    /// resize/focus/blur events.
    fn feedEvent(
        *_,
        ev: HostEvent,
        hit_target: Id,
        ime_text: []const u8,
        mac_platform: bool,
    ): WindowInputTransition ! RaiiColError {
        const tr = _.input.processHostEvent(ev, hit_target, ime_text, mac_platform)?;
        if (tr.resize_fired) {
            _.info.w = tr.resize_w;
            _.info.h = tr.resize_h;
        }
        _.info.focused = _.input.window_focused;
        return tr;
    }

    fn deinit(*_) {
        _.fb.deinit();
        _.gpu.deinit();
        _.input.deinit();
        _.last_surfaces.deinit();
        _.last_runs.deinit();
        _.image_invalid_seq.deinit();
    }
    ~init() { _.deinit(); }
}

fn imeCursorEql(a: HostImeCursor, b: HostImeCursor): bool {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h
        && a.sel_start == b.sel_start && a.sel_end == b.sel_end && a.active == b.active;
}
