// Origin: Ported from _ref/blood/pkg/ui/window/shell.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// In-process cross-platform `WindowShell` over a generic host backend (`FakeHost` / `VTableHost` /
// `@cap/ui-host`): capability-gated host wrappers, zero-alloc stack-array ABI forwarding, coalesced
// accessibility & overlay-hit staging, `FdWake` watchers, and multi-window `LiveRelayoutPool`.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    ClipRect, ExternalSlot, ExternalSource, FrameBuffers, GlassKnobs, HostEvent, IconRun, Id,
    ImageId, ImageInst, NO_KEY, PixelOrder, QuadInst, Rect, StrokeInst, TextRun, ThemeKind,
    TriInst, clipRect, finiteRect, nonnegF32,
} from "../gpu/abi.cp";
import { EncodeDecl, EncodeShown } from "../gpu/encodePrimitives.cp";
import {
    A11yNode, A11yUpdate, Capabilities, FakeShell, HostImeCursor, OVERLAY_HIT_CAP,
    PRESENT_OFFSCREEN, PRESENT_SYNC_TX, PixelSize, PointerCursor, ShaderReloadStatus,
    SurfaceMode, UI_SCALE_MAX_MILLI, UI_SCALE_MIN_MILLI, WINDOW_LIGHT, WINDOW_START_HIDDEN,
    WindowLevel, pixelOrderRaw,
} from "../host/fakeShell.cp";
import { FrameKind, Hit, SurfacePlacement } from "../slab/slab.cp";
import {
    CAP_A11Y, CAP_DOCK_ICON, CAP_EXTERNAL_TEX, CAP_GLASS, CAP_HAPTICS, CAP_HIDE_TO_APP,
    CAP_HOTKEYS, CAP_ICONS, CAP_IME, CAP_LAYER_OVERLAY, CAP_PANEL_ORIGIN, CAP_SCREEN_SHARE_PRIV,
    CAP_SHADER_RELOAD, CAP_TRIS, CAP_UI_SCALE, HostCap, WindowCaps,
} from "./caps.cp";
import { WindowDisplayMetrics } from "./display.cp";
import {
    EV_RESIZE, EV_TICK, Mods, macModBits,
} from "./coreEvents.cp";
import {
    CLOSE_WRONG_THREAD, PendingSubmit, PresentArgs, WindowCore, shellFlag,
} from "./core.cp";

// ============================================================================
// Geometry Clamping & Live-Relayout Helpers (`shell.blood`)
// ============================================================================

/// Screen origin `(x, y)` in logical points returned by `WindowShell.panelOrigin`.
pub struct PanelPoint {
    x: f32 = 0.0,
    y: f32 = 0.0,
    fn eql(other: PanelPoint): bool { return _.x == other.x && _.y == other.y; }
}

/// Clamps a logical point dimension into `[0.0, 16384.0]`.
pub fn clampMinPt(v: f32): f32 {
    const pos = nonnegF32(v);
    return if (pos > 16384.0) 16384.0 else pos;
}

/// Computes the rounded-up integer open dimension respecting `min_pt`.
pub fn clampOpenDim(dim: f32, min_pt: f32): u64 {
    const base = clampMinPt(dim);
    const min_c = clampMinPt(min_pt);
    const want = if (min_c > base) min_c else base;
    const floor_u: u64 = want as u64;
    return if ((floor_u as f32) < want) (floor_u + 1) else floor_u;
}

/// Whether a synchronous live-resize frame should keep the host display link active.
pub fn liveRelayoutActive(animating: bool, has_later: bool, wake_timers: bool): bool {
    return animating || (has_later && wake_timers);
}

// ============================================================================
// Generic Native Host VTable (`WindowHostVTable` & `VTableHost`)
// ============================================================================

/// Dynamic C-compatible host vtable keyed by opaque `handle: u64` (zero `anyopaque`, zero `unsafe`).
/// Real native hosts (`@cap/ui-host` on macOS/Linux/Windows) populate these function pointers and
/// plug into `WindowShell` seamlessly alongside headless `FakeHost`.
pub struct WindowHostVTable {
    host_capabilities_fn: (fn () u64)? = null,
    open_fn: (fn (u64, u64, []const u8, u64) u64)? = null,
    adopt_fn: (fn (u64) u64)? = null,
    close_fn: (fn (u64) u64)? = null,
    set_visible_fn: (fn (u64, u64) u64)? = null,
    set_title_fn: (fn (u64, []const u8) u64)? = null,
    set_theme_fn: (fn (u64, u64) u64)? = null,
    set_window_level_fn: (fn (u64, u64) u64)? = null,
    set_logical_size_fn: (fn (u64, u32, u32) void)? = null,
    set_min_size_fn: (fn (u64, f32, f32) u64)? = null,
    set_cursor_fn: (fn (u64, u32) u64)? = null,
    post_event_fn: (fn (u64, u64, u64, i64, i64) u64)? = null,
    watch_fd_fn: (fn (u64, i32, u32) u64)? = null,
    rearm_fd_fn: (fn (u64) u64)? = null,
    unwatch_fd_fn: (fn (u64) u64)? = null,
    poll_fn: (fn (u64, u64, []HostEvent) u64)? = null,
    font_fn: (fn (u64, u64, []const u8, u64) u64)? = null,
    font_features_fn: (fn (u64, u64, []const u8) u64)? = null,
    measure_text_fn: (fn (u64, []const u8, f32, u64, []const u8) f32)? = null,
    image_fn: (fn (u64, u64, []const u8, u64, u64) u64)? = null,
    release_image_fn: (fn (u64, u64) u64)? = null,
    screenshot_fn: (fn (u64, []const u8) u64)? = null,
    read_pixels_fn: (fn (u64, []u8) u64)? = null,
    display_at_pointer_fn: (fn (u64, *WindowDisplayMetrics) u64)? = null,
    window_display_fn: (fn (u64, *WindowDisplayMetrics) u64)? = null,
    set_ui_scale_fn: (fn (u64, u64) u64)? = null,
    ui_scale_fn: (fn (u64) f32)? = null,
    register_hotkey_fn: (fn (u64, u64, u64, u64) u64)? = null,
    unregister_hotkey_fn: (fn (u64, u64) u64)? = null,
    set_glass_fn: (fn (u64, GlassKnobs) u64)? = null,
    upload_external_fn: (fn (u64, u64, []const u8, u64, u64, u64, u64) u64)? = null,
    clear_external_fn: (fn (u64, u64) u64)? = null,
    a11y_update_fn: (fn (u64, []const A11yNode, []const u64, []const u8, u64, u64) u64)? = null,
    a11y_announce_fn: (fn (u64, []const u8, u64) u64)? = null,
    set_ime_cursor_fn: (fn (u64, HostImeCursor) u64)? = null,
    ime_preedit_fn: (fn (u64, []u8) u64)? = null,
    ime_commit_fn: (fn (u64, []u8) u64)? = null,
    set_overlay_hits_fn: (fn (u64, []const ClipRect, u64) u64)? = null,
    toggle_fullscreen_fn: (fn (u64) u64)? = null,
    gpu_fence_fn: (fn (u64, u64) u64)? = null,
    present_frame_fn: (fn (u64, []const QuadInst, []const TriInst, []const IconRun, []const TextRun, []const u8, []const StrokeInst, []const ImageInst, []const ClipRect, u64, u64) u64)? = null,
    evict_icon_fn: (fn (u64, []const u8) u64)? = null,
    haptic_fn: (fn (u64, u64) u64)? = null,
    set_screen_share_private_fn: (fn (u64, u64) u64)? = null,
    set_dock_icon_visible_fn: (fn (u64, u64) u64)? = null,
    panel_has_key_focus_fn: (fn (u64) u64)? = null,
    panel_origin_fn: (fn (u64, *[2]f32) u64)? = null,
    set_panel_origin_fn: (fn (u64, f32, f32) u64)? = null,
    hide_to_app_fn: (fn (u64, i32) u64)? = null,
    launch_prev_pid_fn: (fn (u64) i32)? = null,
    reload_shaders_fn: (fn (u64, []const u8) u64)? = null,
    shader_reload_status_fn: (fn (u64, []u8) u64)? = null,
    clipboard_read_fn: (fn (u64, []u8) u64)? = null,
    clipboard_write_fn: (fn (u64, []const u8) u64)? = null,

    static fn noop(): WindowHostVTable { return WindowHostVTable{}; }
    fn isWired(): bool { return _.open_fn != null && _.present_frame_fn != null; }
}

/// Host adapter wrapping a `WindowHostVTable` so native `@cap/ui-host` backends satisfy the same
/// duck-typed host protocol as `FakeHost`.
pub struct VTableHost {
    vt: WindowHostVTable = WindowHostVTable{},

    static fn init(vt: WindowHostVTable): VTableHost { return VTableHost{ vt: vt }; }

    fn hostCapabilities(*_): u64 { if (f := _.vt.host_capabilities_fn) return f(); return 0; }
    fn open(*_, w: u64, h: u64, title: []const u8, flags: u64): u64 { if (f := _.vt.open_fn) return f(w, h, title, flags); return 0; }
    fn adopt(*_, handle: u64): u64 { if (f := _.vt.adopt_fn) return f(handle); return 0; }
    fn close(*_, handle: u64): u64 { if (f := _.vt.close_fn) return f(handle); return 0; }
    fn setVisible(*_, handle: u64, vis: u64): u64 { if (f := _.vt.set_visible_fn) return f(handle, vis); return 0; }
    fn setTitle(*_, handle: u64, title: []const u8): u64 { if (f := _.vt.set_title_fn) return f(handle, title); return 0; }
    fn setTheme(*_, handle: u64, light: u64): u64 { if (f := _.vt.set_theme_fn) return f(handle, light); return 0; }
    fn setWindowLevel(*_, handle: u64, lvl: u64): u64 { if (f := _.vt.set_window_level_fn) return f(handle, lvl); return 0; }
    fn setLogicalSize(*_, handle: u64, w: u32, h: u32) { if (f := _.vt.set_logical_size_fn) f(handle, w, h); }
    fn setMinSize(*_, handle: u64, w: f32, h: f32): u64 { if (f := _.vt.set_min_size_fn) return f(handle, w, h); return 0; }
    fn setCursor(*_, handle: u64, raw: u32): u64 { if (f := _.vt.set_cursor_fn) return f(handle, raw); return 0; }
    fn postEvent(*_, handle: u64, k: u64, m: u64, a: i64, b: i64): u64 { if (f := _.vt.post_event_fn) return f(handle, k, m, a, b); return 0; }
    fn watchFd(*_, handle: u64, fd: i32, kind: u32): u64 { if (f := _.vt.watch_fd_fn) return f(handle, fd, kind); return 0; }
    fn rearmFd(*_, watch_h: u64): u64 { if (f := _.vt.rearm_fd_fn) return f(watch_h); return 0; }
    fn unwatchFd(*_, watch_h: u64): u64 { if (f := _.vt.unwatch_fd_fn) return f(watch_h); return 0; }
    fn poll(*_, handle: u64, wait_ms: u64, out: []HostEvent): u64 { if (f := _.vt.poll_fn) return f(handle, wait_ms, out); return 0; }
    fn font(*_, handle: u64, face: u64, spec: []const u8, w: u64): u64 { if (f := _.vt.font_fn) return f(handle, face, spec, w); return 0; }
    fn fontFeatures(*_, handle: u64, face: u64, feats: []const u8): u64 { if (f := _.vt.font_features_fn) return f(handle, face, feats); return 0; }
    fn measureText(*_, handle: u64, text: []const u8, pt: f32, w: u64, fam: []const u8): f32 { if (f := _.vt.measure_text_fn) return f(handle, text, pt, w, fam); return 0.0; }
    fn image(*_, handle: u64, id: u64, rgba: []const u8, w: u64, h: u64): u64 { if (f := _.vt.image_fn) return f(handle, id, rgba, w, h); return 0; }
    fn releaseImage(*_, handle: u64, id: u64): u64 { if (f := _.vt.release_image_fn) return f(handle, id); return 0; }
    fn screenshot(*_, handle: u64, path: []const u8): u64 { if (f := _.vt.screenshot_fn) return f(handle, path); return 0; }
    fn readPixels(*_, handle: u64, dst: []u8): u64 { if (f := _.vt.read_pixels_fn) return f(handle, dst); return 0; }
    fn displayAtPointer(*_, handle: u64, out: *WindowDisplayMetrics): u64 { if (f := _.vt.display_at_pointer_fn) return f(handle, out); return 0; }
    fn windowDisplay(*_, handle: u64, out: *WindowDisplayMetrics): u64 { if (f := _.vt.window_display_fn) return f(handle, out); return 0; }
    fn setUiScale(*_, handle: u64, s: u64): u64 { if (f := _.vt.set_ui_scale_fn) return f(handle, s); return 0; }
    fn uiScale(*_, handle: u64): f32 { if (f := _.vt.ui_scale_fn) return f(handle); return 1.0; }
    fn registerHotkey(*_, handle: u64, id: u64, code: u64, mods: u64): u64 { if (f := _.vt.register_hotkey_fn) return f(handle, id, code, mods); return 0; }
    fn unregisterHotkey(*_, handle: u64, id: u64): u64 { if (f := _.vt.unregister_hotkey_fn) return f(handle, id); return 0; }
    fn setGlass(*_, handle: u64, k: GlassKnobs): u64 { if (f := _.vt.set_glass_fn) return f(handle, k); return 0; }
    fn uploadExternal(*_, handle: u64, slot: u64, px: []const u8, w: u64, h: u64, stride: u64, ord: u64): u64 { if (f := _.vt.upload_external_fn) return f(handle, slot, px, w, h, stride, ord); return 0; }
    fn clearExternal(*_, handle: u64, slot: u64): u64 { if (f := _.vt.clear_external_fn) return f(handle, slot); return 0; }
    fn a11yUpdate(*_, handle: u64, n: []const A11yNode, r: []const u64, b: []const u8, f_id: u64, fc: u64): u64 { if (f := _.vt.a11y_update_fn) return f(handle, n, r, b, f_id, fc); return 0; }
    fn a11yAnnounce(*_, handle: u64, txt: []const u8, pol: u64): u64 { if (f := _.vt.a11y_announce_fn) return f(handle, txt, pol); return 0; }
    fn setImeCursor(*_, handle: u64, cur: HostImeCursor): u64 { if (f := _.vt.set_ime_cursor_fn) return f(handle, cur); return 0; }
    fn imePreedit(*_, handle: u64, out: []u8): u64 { if (f := _.vt.ime_preedit_fn) return f(handle, out); return 0; }
    fn imeCommit(*_, handle: u64, out: []u8): u64 { if (f := _.vt.ime_commit_fn) return f(handle, out); return 0; }
    fn setOverlayHits(*_, handle: u64, hits: []const ClipRect, blk: u64): u64 { if (f := _.vt.set_overlay_hits_fn) return f(handle, hits, blk); return 0; }
    fn toggleFullscreen(*_, handle: u64): u64 { if (f := _.vt.toggle_fullscreen_fn) return f(handle); return 0; }
    fn gpuFence(*_, handle: u64, wait: u64): u64 { if (f := _.vt.gpu_fence_fn) return f(handle, wait); return 0; }
    fn presentFrame(*_, handle: u64, q: []const QuadInst, t: []const TriInst, ic: []const IconRun, r: []const TextRun, txt: []const u8, st: []const StrokeInst, im: []const ImageInst, cl: []const ClipRect, fl: u64, sw: u64): u64 {
        if (f := _.vt.present_frame_fn) return f(handle, q, t, ic, r, txt, st, im, cl, fl, sw);
        return 0;
    }
    fn evictIcon(*_, handle: u64, key: []const u8): u64 { if (f := _.vt.evict_icon_fn) return f(handle, key); return 0; }
    fn haptic(*_, handle: u64, kind: u64): u64 { if (f := _.vt.haptic_fn) return f(handle, kind); return 0; }
    fn setScreenSharePrivate(*_, handle: u64, h: u64): u64 { if (f := _.vt.set_screen_share_private_fn) return f(handle, h); return 0; }
    fn setDockIconVisible(*_, handle: u64, v: u64): u64 { if (f := _.vt.set_dock_icon_visible_fn) return f(handle, v); return 0; }
    fn panelHasKeyFocus(*_, handle: u64): u64 { if (f := _.vt.panel_has_key_focus_fn) return f(handle); return 0; }
    fn panelOrigin(*_, handle: u64, xy: *[2]f32): u64 { if (f := _.vt.panel_origin_fn) return f(handle, xy); return 0; }
    fn setPanelOrigin(*_, handle: u64, x: f32, y: f32): u64 { if (f := _.vt.set_panel_origin_fn) return f(handle, x, y); return 0; }
    fn hideToApp(*_, handle: u64, pid: i32): u64 { if (f := _.vt.hide_to_app_fn) return f(handle, pid); return 0; }
    fn launchPrevPid(*_, handle: u64): i32 { if (f := _.vt.launch_prev_pid_fn) return f(handle); return 0; }
    fn reloadShaders(*_, handle: u64, msl: []const u8): u64 { if (f := _.vt.reload_shaders_fn) return f(handle, msl); return 0; }
    fn shaderReloadStatus(*_, handle: u64, out: []u8): u64 { if (f := _.vt.shader_reload_status_fn) return f(handle, out); return 0; }
    fn clipboardRead(*_, handle: u64, out: []u8): u64 { if (f := _.vt.clipboard_read_fn) return f(handle, out); return 0; }
    fn clipboardWrite(*_, handle: u64, txt: []const u8): u64 { if (f := _.vt.clipboard_write_fn) return f(handle, txt); return 0; }
}

// ============================================================================
// Deterministic Headless `FakeHost` (Backed by Phase 1 `FakeShell`)
// ============================================================================

/// One simulated window slot managed by `FakeHost`.
pub struct FakeHostSlot {
    handle: u64 = 0,
    open: bool = false,
    w: u64 = 0,
    h: u64 = 0,
    min_w: f32 = 0.0,
    min_h: f32 = 0.0,
    origin_x: f32 = 100.0,
    origin_y: f32 = 100.0,
    panel_key_focus: bool = true,
    screen_share_private: bool = false,
    dock_visible: bool = true,
    shell: FakeShell,
    display: WindowDisplayMetrics = WindowDisplayMetrics{},
    ime_preedit_buf: OwnedBytes,
    ime_commit_buf: OwnedBytes,
    shader_diag: OwnedBytes,
    shader_gen: u32 = 0,
    shader_state: u32 = 0,
    fence_seq: u64 = 0,
    present_count: u64 = 0,
    last_present_flags: u64 = 0,
    last_sidebar_milli: u64 = 0,
    haptic_count: u64 = 0,
    icon_evicts: u64 = 0,
    a11y_announcements: u64 = 0,
    hotkey_count: u64 = 0,
    external_bound_mask: u64 = 0,
    next_image_id: u32 = 1,
    last_hide_pid: i32 = 0,
    prev_pid: i32 = 4242,

    static fn init(alloc: std.mem.Allocator, handle: u64, w: u64, h: u64): FakeHostSlot {
        let s = FakeShell.init(alloc);
        s.pixel_size = PixelSize{ w: (w * 2) as u32, h: (h * 2) as u32 };
        return FakeHostSlot{
            handle: handle,
            open: true,
            w: w,
            h: h,
            shell: move s,
            display: WindowDisplayMetrics.desktop(1920.0, 1080.0, 2.0, 28.0, 48.0),
            ime_preedit_buf: OwnedBytes.init(alloc),
            ime_commit_buf: OwnedBytes.init(alloc),
            shader_diag: OwnedBytes.init(alloc),
        };
    }

    fn deinit(*_) {
        _.shell.deinit();
        _.ime_preedit_buf.deinit();
        _.ime_commit_buf.deinit();
        _.shader_diag.deinit();
    }
    ~init() { _.deinit(); }
}

struct FakeFdWatch {
    watch_handle: u64 = 0,
    window_handle: u64 = 0,
    fd: i32 = -1,
    event_kind: u32 = 0,
    armed: bool = true,
}

/// Deterministic in-memory multi-window host backend wrapping Phase 1 `FakeShell` for zero-FFI
/// unit tests, replay harnesses, and headless verification (0 leaks under `DebugAllocator`).
pub struct FakeHost {
    alloc: std.mem.Allocator,
    caps: WindowCaps = WindowCaps.activeAll(),
    slots: ManagedVec<FakeHostSlot>,
    watches: ManagedVec<FakeFdWatch>,
    next_handle: u64 = 1,
    next_watch: u64 = 1,
    reject_close_wrong_thread: bool = false,
    fail_open: bool = false,
    poll_calls: u64 = 0,
    last_wait_ms: u64 = 0,

    static fn init(alloc: std.mem.Allocator): FakeHost {
        return FakeHost{
            alloc: alloc,
            slots: ManagedVec<FakeHostSlot>.init(alloc),
            watches: ManagedVec<FakeFdWatch>.init(alloc),
        };
    }

    static fn withCaps(alloc: std.mem.Allocator, caps: WindowCaps): FakeHost {
        let h = FakeHost.init(alloc);
        h.caps = caps;
        return h;
    }

    fn findIndex(handle: u64): usize? {
        if (handle == 0) return null;
        const sl = _.slots.asSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].handle == handle && sl[i].open) return i;
        }
        return null;
    }

    fn slotAt(*_, handle: u64): *FakeHostSlot? {
        if (idx := _.findIndex(handle)) return *_.slots.buf[idx];
        return null;
    }

    fn hostCapabilities(*_): u64 { return _.caps.bits; }

    fn open(*_, w: u64, h: u64, title: []const u8, flags: u64): u64 {
        if (_.fail_open) return 0;
        const handle = _.next_handle;
        _.next_handle += 1;
        let slot = FakeHostSlot.init(_.alloc, handle, w, h);
        slot.shell.visible = (flags & WINDOW_START_HIDDEN) == 0;
        slot.shell.light_theme = (flags & WINDOW_LIGHT) != 0;
        slot.shell.setTitle(title) catch {};
        _.slots.push(move slot) catch return 0;
        return handle;
    }

    fn adopt(*_, handle: u64): u64 {
        if (_.findIndex(handle) != null) return handle;
        return 0;
    }

    fn close(*_, handle: u64): u64 {
        if (_.reject_close_wrong_thread) return CLOSE_WRONG_THREAD;
        if (idx := _.findIndex(handle)) {
            _.slots.buf[idx].open = false;
            return 0;
        }
        return 0;
    }

    fn setVisible(*_, handle: u64, vis: u64): u64 { if (idx := _.findIndex(handle)) { _.slots.buf[idx].shell.setVisible(vis != 0); return 1; } return 0; }
    fn setTitle(*_, handle: u64, title: []const u8): u64 {
        if (idx := _.findIndex(handle)) { const take = if (title.len > 255) 255 else title.len; _.slots.buf[idx].shell.setTitle(title[0..take]) catch return 0; return 1; }
        return 0;
    }
    fn setTheme(*_, handle: u64, light: u64): u64 { if (idx := _.findIndex(handle)) { _.slots.buf[idx].shell.setTheme(light != 0); return 1; } return 0; }
    fn setWindowLevel(*_, handle: u64, lvl: u64): u64 {
        if (idx := _.findIndex(handle)) {
            const wlvl: WindowLevel = if (lvl == 1) WindowLevel.Floating else if (lvl == 2) WindowLevel.Status else if (lvl == 3) WindowLevel.PopUp else if (lvl == 4) WindowLevel.ScreenSaver else WindowLevel.Normal;
            _.slots.buf[idx].shell.setWindowLevel(wlvl);
            return 1;
        }
        return 0;
    }
    fn setLogicalSize(*_, handle: u64, w: u32, h: u32) {
        if (idx := _.findIndex(handle)) { _.slots.buf[idx].w = w as u64; _.slots.buf[idx].h = h as u64; _.slots.buf[idx].shell.pixel_size = PixelSize{ w: w * 2, h: h * 2 }; }
    }
    fn setMinSize(*_, handle: u64, w: f32, h: f32): u64 { if (idx := _.findIndex(handle)) { _.slots.buf[idx].min_w = w; _.slots.buf[idx].min_h = h; return 1; } return 0; }
    fn setCursor(*_, handle: u64, raw: u32): u64 {
        if (idx := _.findIndex(handle)) { const c = PointerCursor.fromRaw(raw) ?? return 0; _.slots.buf[idx].shell.setCursor(c); return 1; }
        return 0;
    }
    fn postEvent(*_, handle: u64, kind: u64, mods: u64, a: i64, b: i64): u64 {
        if (idx := _.findIndex(handle)) {
            const ev = HostEvent{ kind: kind as u32, mods: mods as u32, a: a as i32, b: b as i32, t_ns: _.slots.buf[idx].shell.now_ns };
            _.slots.buf[idx].shell.postEvent(ev) catch return 0;
            return 1;
        }
        return 0;
    }
    fn enqueueHostEvent(*_, handle: u64, ev: HostEvent): bool {
        if (idx := _.findIndex(handle)) { _.slots.buf[idx].shell.postEvent(ev) catch return false; return true; }
        return false;
    }
    fn watchFd(*_, handle: u64, fd: i32, event_kind: u32): u64 {
        if (_.findIndex(handle) == null || fd < 0 || _.watches.len >= 256) return 0;
        const wh = _.next_watch; _.next_watch += 1;
        _.watches.push(FakeFdWatch{ watch_handle: wh, window_handle: handle, fd: fd, event_kind: event_kind, armed: true }) catch return 0;
        return wh;
    }
    fn rearmFd(*_, watch_h: u64): u64 {
        let ws = _.watches.asMutSlice(); let i: usize = 0;
        while (i < ws.len) : (i += 1) { if (ws[i].watch_handle == watch_h) { ws[i].armed = true; return 1; } }
        return 0;
    }
    fn unwatchFd(*_, watch_h: u64): u64 {
        let i: usize = 0;
        while (i < _.watches.len) : (i += 1) { if (_.watches.buf[i].watch_handle == watch_h) { * = _.watches.orderedRemove(i); return 1; } }
        return 0;
    }
    fn poll(*_, handle: u64, wait_ms: u64, out: []HostEvent): u64 {
        _.poll_calls += 1; _.last_wait_ms = wait_ms;
        if (idx := _.findIndex(handle)) return _.slots.buf[idx].shell.poll(out) as u64;
        return 0;
    }
    fn font(*_, handle: u64, face: u64, spec: []const u8, weight: u64): u64 { * = face; * = weight; return if (_.findIndex(handle) != null && spec.len > 0) 1 else 0; }
    fn fontFeatures(*_, handle: u64, face: u64, feats: []const u8): u64 {
        if (_.findIndex(handle) == null || (face >= 7 && face <= 15) || feats.len > 4096) return 0;
        return 1;
    }
    fn measureText(*_, handle: u64, text: []const u8, size_pt: f32, weight: u64, fam: []const u8): f32 {
        * = weight; * = fam;
        return if (_.findIndex(handle) == null || text.len == 0 || !(size_pt > 0.0)) 0.0 else (text.len as f32) * size_pt * 0.6;
    }
    fn image(*_, handle: u64, id: u64, rgba: []const u8, w: u64, h: u64): u64 {
        if (idx := _.findIndex(handle)) {
            if (w == 0 || h == 0 || rgba.len < (w * h * 4) as usize) return 0;
            if (id != 0) return id;
            const out_id = _.slots.buf[idx].next_image_id; _.slots.buf[idx].next_image_id += 1;
            return out_id as u64;
        }
        return 0;
    }
    fn releaseImage(*_, handle: u64, id: u64): u64 { return if (_.findIndex(handle) != null && id != 0) 1 else 0; }
    fn screenshot(*_, handle: u64, path: []const u8): u64 { return if (_.findIndex(handle) != null && path.len > 0) 1 else 0; }
    fn readPixels(*_, handle: u64, dst: []u8): u64 {
        if (idx := _.findIndex(handle)) {
            const ps = _.slots.buf[idx].shell.pixel_size;
            if (dst.len == 0) return ((ps.w as u64) << 32) | (ps.h as u64);
            const need = ps.byteLen(); if ((dst.len as u64) < need) return 0;
            let i: usize = 0; const n: usize = need as usize;
            while (i < n) : (i += 1) { dst[i] = 0xAA; }
            return need;
        }
        return 0;
    }
    fn displayAtPointer(*_, handle: u64, out: *WindowDisplayMetrics): u64 { if (idx := _.findIndex(handle)) { out.* = _.slots.buf[idx].display; return 1; } return 0; }
    fn windowDisplay(*_, handle: u64, out: *WindowDisplayMetrics): u64 { if (idx := _.findIndex(handle)) { out.* = _.slots.buf[idx].display; return 1; } return 0; }
    fn setUiScale(*_, handle: u64, scale_milli: u64): u64 { if (idx := _.findIndex(handle)) return if (_.slots.buf[idx].shell.setUiScale(scale_milli)) 1 else 0; return 0; }
    fn uiScale(*_, handle: u64): f32 { if (idx := _.findIndex(handle)) return (_.slots.buf[idx].shell.ui_scale_milli as f32) / 1000.0; return 1.0; }
    fn registerHotkey(*_, handle: u64, id: u64, code: u64, mods: u64): u64 { * = id; * = code; * = mods; if (idx := _.findIndex(handle)) { _.slots.buf[idx].hotkey_count += 1; return 1; } return 0; }
    fn unregisterHotkey(*_, handle: u64, id: u64): u64 { * = id; if (idx := _.findIndex(handle)) { if (_.slots.buf[idx].hotkey_count > 0) { _.slots.buf[idx].hotkey_count -= 1; return 1; } } return 0; }
    fn setGlass(*_, handle: u64, knobs: GlassKnobs): u64 { if (idx := _.findIndex(handle)) { _.slots.buf[idx].shell.setGlass(knobs); return 1; } return 0; }
    fn uploadExternal(*_, handle: u64, slot: u64, px: []const u8, w: u64, h: u64, stride: u64, ord: u64): u64 {
        * = ord;
        if (idx := _.findIndex(handle)) {
            if (slot == 0 || slot > 64 || w == 0 || h == 0 || (px.len as u64) < stride * h) return 0;
            const bit: u6 = (slot - 1) as u6; _.slots.buf[idx].external_bound_mask |= (1 as u64) << bit; return 1;
        }
        return 0;
    }
    fn clearExternal(*_, handle: u64, slot: u64): u64 {
        if (idx := _.findIndex(handle)) {
            if (slot == 0 || slot > 64) return 0;
            const bit: u6 = (slot - 1) as u6; _.slots.buf[idx].external_bound_mask &= ~((1 as u64) << bit); return 1;
        }
        return 0;
    }
    fn a11yUpdate(*_, handle: u64, nodes: []const A11yNode, rem: []const u64, bytes: []const u8, f_id: u64, fc: u64): u64 {
        * = bytes; * = f_id; * = fc;
        if (idx := _.findIndex(handle)) {
            _.slots.buf[idx].shell.a11y_updates += 1; _.slots.buf[idx].shell.a11y_nodes += nodes.len as u64; _.slots.buf[idx].shell.a11y_removed += rem.len as u64; return 1;
        }
        return 0;
    }
    fn a11yAnnounce(*_, handle: u64, txt: []const u8, polite: u64): u64 { * = polite; if (idx := _.findIndex(handle)) { if (txt.len == 0) return 0; _.slots.buf[idx].a11y_announcements += 1; return 1; } return 0; }
    fn setImeCursor(*_, handle: u64, cur: HostImeCursor): u64 { if (idx := _.findIndex(handle)) { _.slots.buf[idx].shell.setImeCursor(cur); return 1; } return 0; }
    fn setFakeImePreedit(*_, handle: u64, txt: []const u8): bool {
        if (idx := _.findIndex(handle)) { _.slots.buf[idx].ime_preedit_buf.clearRetainingCapacity(); _.slots.buf[idx].ime_preedit_buf.appendSlice(txt) catch return false; return true; }
        return false;
    }
    fn setFakeImeCommit(*_, handle: u64, txt: []const u8): bool {
        if (idx := _.findIndex(handle)) { _.slots.buf[idx].ime_commit_buf.clearRetainingCapacity(); _.slots.buf[idx].ime_commit_buf.appendSlice(txt) catch return false; return true; }
        return false;
    }
    fn imePreedit(*_, handle: u64, out: []u8): u64 {
        if (idx := _.findIndex(handle)) {
            const src = _.slots.buf[idx].ime_preedit_buf.asSlice();
            if (src.len == 0) return 0; if (out.len < src.len) return src.len as u64;
            let i: usize = 0; while (i < src.len) : (i += 1) { out[i] = src[i]; }
            return src.len as u64;
        }
        return 0;
    }
    fn imeCommit(*_, handle: u64, out: []u8): u64 {
        if (idx := _.findIndex(handle)) {
            const src = _.slots.buf[idx].ime_commit_buf.asSlice();
            if (src.len == 0) return 0; if (out.len < src.len) return src.len as u64;
            let i: usize = 0; while (i < src.len) : (i += 1) { out[i] = src[i]; }
            const n = src.len as u64; _.slots.buf[idx].ime_commit_buf.clearRetainingCapacity(); return n;
        }
        return 0;
    }
    fn setOverlayHits(*_, handle: u64, hits: []const ClipRect, blocking: u64): u64 {
        if (idx := _.findIndex(handle)) { const ok = _.slots.buf[idx].shell.setOverlayHits(hits, blocking as usize) catch return 0; return if (ok) 1 else 0; }
        return 0;
    }
    fn toggleFullscreen(*_, handle: u64): u64 { if (idx := _.findIndex(handle)) { _.slots.buf[idx].shell.fullscreen(); return 1; } return 0; }
    fn gpuFence(*_, handle: u64, wait: u64): u64 { * = wait; if (idx := _.findIndex(handle)) return _.slots.buf[idx].fence_seq; return 0; }
    fn presentFrame(*_, handle: u64, quads: []const QuadInst, tris: []const TriInst, icons: []const IconRun, runs: []const TextRun, txt: []const u8, strokes: []const StrokeInst, images: []const ImageInst, clips: []const ClipRect, flags: u64, sidebar_milli: u64): u64 {
        * = txt; * = clips;
        if (idx := _.findIndex(handle)) {
            _.slots.buf[idx].fence_seq += 1; _.slots.buf[idx].present_count += 1;
            _.slots.buf[idx].last_present_flags = flags; _.slots.buf[idx].last_sidebar_milli = sidebar_milli;
            _.slots.buf[idx].shell.presented += 1; _.slots.buf[idx].shell.quads = quads.len as u64;
            _.slots.buf[idx].shell.tris = tris.len as u64; _.slots.buf[idx].shell.icons = icons.len as u64;
            _.slots.buf[idx].shell.runs = runs.len as u64; _.slots.buf[idx].shell.strokes = strokes.len as u64;
            _.slots.buf[idx].shell.images = images.len as u64;
            return 250;
        }
        return 0;
    }
    fn evictIcon(*_, handle: u64, key: []const u8): u64 { * = key; if (idx := _.findIndex(handle)) { _.slots.buf[idx].icon_evicts += 1; return 1; } return 0; }
    fn haptic(*_, handle: u64, kind: u64): u64 { * = kind; if (idx := _.findIndex(handle)) { _.slots.buf[idx].haptic_count += 1; return 1; } return 0; }
    fn setScreenSharePrivate(*_, handle: u64, hidden: u64): u64 { if (idx := _.findIndex(handle)) { _.slots.buf[idx].screen_share_private = hidden != 0; return 1; } return 0; }
    fn setDockIconVisible(*_, handle: u64, vis: u64): u64 { if (idx := _.findIndex(handle)) { _.slots.buf[idx].dock_visible = vis != 0; return 1; } return 0; }
    fn panelHasKeyFocus(*_, handle: u64): u64 { if (idx := _.findIndex(handle)) return if (_.slots.buf[idx].panel_key_focus) 1 else 0; return 0; }
    fn panelOrigin(*_, handle: u64, xy: *[2]f32): u64 { if (idx := _.findIndex(handle)) { xy.*[0] = _.slots.buf[idx].origin_x; xy.*[1] = _.slots.buf[idx].origin_y; return 1; } return 0; }
    fn setPanelOrigin(*_, handle: u64, x: f32, y: f32): u64 {
        if (idx := _.findIndex(handle)) {
            const win_r = Rect.init(x, y, _.slots.buf[idx].w as f32, _.slots.buf[idx].h as f32);
            if (!_.slots.buf[idx].display.intersectsRect(win_r)) return 0;
            _.slots.buf[idx].origin_x = x; _.slots.buf[idx].origin_y = y; return 1;
        }
        return 0;
    }
    fn hideToApp(*_, handle: u64, pid: i32): u64 { if (idx := _.findIndex(handle)) { _.slots.buf[idx].shell.setVisible(false); _.slots.buf[idx].last_hide_pid = pid; return 1; } return 0; }
    fn launchPrevPid(*_, handle: u64): i32 { if (idx := _.findIndex(handle)) return _.slots.buf[idx].prev_pid; return 0; }
    fn reloadShaders(*_, handle: u64, msl: []const u8): u64 {
        if (idx := _.findIndex(handle)) {
            if (msl.len == 0) return 0;
            _.slots.buf[idx].shader_gen += 1; _.slots.buf[idx].shader_state = 2;
            _.slots.buf[idx].shader_diag.clearRetainingCapacity(); _.slots.buf[idx].shader_diag.appendSlice("ok") catch {};
            return 1;
        }
        return 0;
    }
    fn shaderReloadStatus(*_, handle: u64, out: []u8): u64 {
        if (idx := _.findIndex(handle)) {
            const diag = _.slots.buf[idx].shader_diag.asSlice();
            const n = if (diag.len < out.len) diag.len else out.len;
            let i: usize = 0; while (i < n) : (i += 1) { out[i] = diag[i]; }
            return (_.slots.buf[idx].shader_gen as u64) | (((_.slots.buf[idx].shader_state as u64) & 0xF) << 32) | (1 << 36) | (((diag.len as u64) & 0xFFF) << 52);
        }
        return 0;
    }
    fn clipboardRead(*_, handle: u64, out: []u8): u64 {
        if (idx := _.findIndex(handle)) {
            const src = _.slots.buf[idx].shell.clipboardRead();
            if (src.len == 0) return 0; if (out.len < src.len) return src.len as u64;
            let i: usize = 0; while (i < src.len) : (i += 1) { out[i] = src[i]; }
            return src.len as u64;
        }
        return 0;
    }
    fn clipboardWrite(*_, handle: u64, txt: []const u8): u64 { if (idx := _.findIndex(handle)) { _.slots.buf[idx].shell.clipboardWrite(txt) catch return 0; return 1; } return 0; }

    fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slots.len) : (i += 1) { _.slots.buf[i].deinit(); }
        _.slots.deinit();
        _.watches.deinit();
    }
    ~init() { _.deinit(); }
}

// ============================================================================
// `FdWake` & Multi-Window `LiveRelayoutPool` (`shell.blood`)
// ============================================================================

/// Owned one-shot read-readiness watcher for a POSIX file descriptor registered via `watchFd`.
pub struct FdWake {
    handle: u64 = 0,

    fn isValid(): bool { return _.handle != 0; }

    fn rearm(host: auto): bool {
        return _.handle != 0 && host.rearmFd(_.handle) == 1;
    }

    fn close(*_, host: auto) {
        if (_.handle != 0) {
            * = host.unwatchFd(_.handle);
            _.handle = 0;
        }
    }
}

/// One parked window record inside `LiveRelayoutPool` for synchronous modal live-resize handling.
pub struct LiveRelayoutSlot {
    host_handle: u64 = 0,
    vw: f32 = 0.0,
    vh: f32 = 0.0,
    now_ns: u64 = 0,
    shown_ns: u64 = 0,
    frames: u64 = 0,
    animating: bool = false,
    has_later: bool = false,
    wake_timers: bool = true,
    fullscreen: bool = false,
    handled_resizes: u64 = 0,
    handled_ticks: u64 = 0,
}

/// Reusable pool of parked windows keyed by `hostHandle()` so modal OS live-resize callbacks can
/// synchronously relayout any open window without per-poll heap allocations.
pub struct LiveRelayoutPool {
    pool_id: u64 = 0,
    entries: ManagedVec<LiveRelayoutSlot>,
    spares_recycled: u64 = 0,

    static fn init(alloc: std.mem.Allocator): LiveRelayoutPool {
        return LiveRelayoutPool{
            entries: ManagedVec<LiveRelayoutSlot>.init(alloc),
        };
    }

    fn boxId(): u64 { return _.pool_id; }
    fn parkedCount(): usize { return _.entries.len; }

    /// Parks a window snapshot if not already present (idempotent duplicate protection).
    fn park(*_, slot: LiveRelayoutSlot): bool ! RaiiColError {
        if (slot.host_handle == 0) return false;
        const es = _.entries.asSlice();
        let i: usize = 0;
        while (i < es.len) : (i += 1) {
            if (es[i].host_handle == slot.host_handle) return false;
        }
        if (_.pool_id == 0) _.pool_id = 1;
        _.entries.push(slot)?;
        return true;
    }

    /// Dispatches a modal `EV_RESIZE` or `EV_TICK` to the matching `target_host`.
    fn dispatchModal(*_, target_host: u64, ev: HostEvent): bool {
        if (target_host == 0 || (ev.kind != EV_RESIZE && ev.kind != EV_TICK)) return false;
        let es = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < es.len) : (i += 1) {
            if (es[i].host_handle != target_host) continue;
            if (ev.t_ns > es[i].now_ns) es[i].now_ns = ev.t_ns;
            if (ev.kind == EV_RESIZE) {
                es[i].vw = nonnegF32((ev.a as f32) / 16.0);
                es[i].vh = nonnegF32((ev.b as f32) / 16.0);
                es[i].frames += 1;
                es[i].shown_ns = es[i].now_ns;
                es[i].handled_resizes += 1;
                return true;
            }
            if (es[i].animating) {
                es[i].frames += 1;
                es[i].shown_ns = es[i].now_ns;
                es[i].handled_ticks += 1;
                return true;
            }
            if (es[i].has_later) return false;
            es[i].handled_ticks += 1;
            return true;
        }
        return false;
    }

    /// Pops the most recently parked entry in LIFO order.
    fn unparkLast(*_): LiveRelayoutSlot? {
        if (_.entries.len == 0) return null;
        const last = _.entries.buf[_.entries.len - 1];
        _.entries.truncate(_.entries.len - 1);
        _.spares_recycled += 1;
        return last;
    }

    fn close(*_) {
        _.entries.clearRetainingCapacity();
        _.pool_id = 0;
    }

    fn deinit(*_) { _.entries.deinit(); }
    ~init() { _.deinit(); }
}

// ============================================================================
// `WindowShell`: Cross-Platform Window Backend (`shell.blood`)
// ============================================================================

/// Overlay hit rect validation (`finiteRect` + positive dimensions).
pub fn overlayRectValid(r: Rect): bool {
    return finiteRect(r) && r.w > 0.0 && r.h > 0.0;
}

/// True when `r` is completely covered by one of `rects[0..count]`.
pub fn overlayRectCovered(rects: []const ClipRect, count: usize, r: Rect): bool {
    const rx2: f64 = (r.x as f64) + (r.w as f64);
    const ry2: f64 = (r.y as f64) + (r.h as f64);
    const lim = if (count < rects.len) count else rects.len;
    let i: usize = 0;
    while (i < lim) : (i += 1) {
        const a = rects[i].rect;
        if (r.x >= a[0] && r.y >= a[1]
            && rx2 <= (a[0] as f64) + (a[2] as f64)
            && ry2 <= (a[1] as f64) + (a[3] as f64))
        {
            return true;
        }
    }
    return false;
}

fn clipRectEql(a: ClipRect, b: ClipRect): bool {
    return a.rect[0] == b.rect[0] && a.rect[1] == b.rect[1]
        && a.rect[2] == b.rect[2] && a.rect[3] == b.rect[3];
}

fn putOverlayHit(dst: *ManagedVec<ClipRect>, prev_len: usize, ix: usize, r: Rect): bool ! RaiiColError {
    const cr = clipRect(r);
    if (ix < prev_len) {
        if (clipRectEql(dst.buf[ix], cr)) return false;
        dst.buf[ix] = cr;
        return true;
    }
    dst.push(cr)?;
    return true;
}

/// Single cross-platform window runtime shell wrapping `WindowCore` and capability-gated host calls.
/// Works identically against headless `FakeHost` and real native `@cap/ui-host` (`VTableHost`).
pub struct WindowShell {
    alloc: std.mem.Allocator,
    core: WindowCore,
    mode: SurfaceMode = SurfaceMode.standard(),
    caps: WindowCaps = WindowCaps.none(),
    last_gpu_us: u64 = 0,
    last_tris: u64 = 0,
    last_icons: u64 = 0,
    last_strokes: u64 = 0,
    a11y_nodes: ManagedVec<A11yNode>,
    a11y_removed: ManagedVec<u64>,
    a11y_bytes: OwnedBytes,
    a11y_focus: u64 = 0,
    a11y_focus_changed: bool = false,
    a11y_dirty: bool = false,
    cursor: PointerCursor = PointerCursor.Default,
    fontset_rev: u64 = 0,
    overlay_hits: ManagedVec<ClipRect>,
    overlay_hits_blocking: usize = 0,
    overlay_hits_dirty: bool = false,
    overlay_hits_synced: bool = false,
    defer_encode: bool = false,
    last_onscreen_active: bool = false,

    static fn fromCore(alloc: std.mem.Allocator, move core: WindowCore, mode: SurfaceMode, caps: WindowCaps): WindowShell {
        return WindowShell{
            alloc: alloc,
            core: move core,
            mode: mode,
            caps: caps,
            a11y_nodes: ManagedVec<A11yNode>.init(alloc),
            a11y_removed: ManagedVec<u64>.init(alloc),
            a11y_bytes: OwnedBytes.init(alloc),
            overlay_hits: ManagedVec<ClipRect>.init(alloc),
        };
    }

    /// A windowless `WindowShell` for headless tests (no host calls).
    static fn headless(alloc: std.mem.Allocator, theme: ThemeKind): WindowShell ! RaiiColError {
        return WindowShell.headlessWith(alloc, theme, SurfaceMode.standard(), WindowCaps.none());
    }

    /// A windowless `WindowShell` with explicit `mode` and `caps`.
    static fn headlessWith(
        alloc: std.mem.Allocator, theme: ThemeKind, mode: SurfaceMode, caps: WindowCaps,
    ): WindowShell ! RaiiColError {
        let core = WindowCore.init(alloc, theme)?;
        return WindowShell.fromCore(alloc, move core, mode, caps);
    }

    /// Opens a native or headless host surface configured by `mode` (`!sh.isOpen()` on failure).
    static fn open(
        alloc: std.mem.Allocator,
        host: auto,
        w: f32,
        h: f32,
        title: []const u8,
        theme: ThemeKind,
        mode: SurfaceMode,
    ): WindowShell ! RaiiColError {
        const min_sz = mode.minSizePt();
        const min_w = clampMinPt(min_sz.w);
        const min_h = clampMinPt(min_sz.h);
        const has_min = min_w > 0.0 || min_h > 0.0;
        const open_w = clampOpenDim(w, min_w);
        const open_h = clampOpenDim(h, min_h);
        let is_headless = false;
        switch (mode) { .Headless => is_headless = true, else => {} }
        const defer_show = has_min && !mode.startsHidden() && !is_headless;
        const light_bit: u64 = if (theme == ThemeKind.Light) WINDOW_LIGHT else 0;
        const raw_bits = mode.openBits() | light_bit | (if (defer_show) WINDOW_START_HIDDEN else 0);
        const handle = host.open(open_w, open_h, title, raw_bits);
        let core = WindowCore.init(alloc, theme)?;
        core.attachOpenedHandle(handle, open_w as f32, open_h as f32);
        const caps = resolveWindowCaps(host, handle);
        let sh = WindowShell.fromCore(alloc, move core, mode, caps);
        if (handle != 0 && has_min) {
            * = sh.setMinSize(host, min_w, min_h);
        }
        if (handle != 0 && defer_show) {
            sh.setVisible(host, true);
        }
        return sh;
    }

    /// Adopts an existing live host handle into a fresh `WindowShell`, reapplying `theme` and `minSizePt`.
    static fn adopt(
        alloc: std.mem.Allocator,
        host: auto,
        handle: u64,
        theme: ThemeKind,
        mode: SurfaceMode,
    ): WindowShell ! RaiiColError {
        const adopted: u64 = if (handle != 0) host.adopt(handle) else 0;
        let core = WindowCore.init(alloc, theme)?;
        let ok = false;
        defer if (!ok) core.~init();
        core.attachAdoptedHandle(adopted)?;
        ok = true;
        const caps = resolveWindowCaps(host, adopted);
        let sh = WindowShell.fromCore(alloc, move core, mode, caps);
        if (sh.isOpen()) {
            * = sh.setTheme(host, theme);
            const min_sz = mode.minSizePt();
            * = sh.setMinSize(host, clampMinPt(min_sz.w), clampMinPt(min_sz.h));
        }
        return sh;
    }

    fn isOpen(): bool { return _.core.isOpen(); }
    fn hostHandle(): u64 { return _.core.hostHandle(); }
    fn hasCap(bit: u64): bool { return _.caps.has(bit); }
    fn hasHostCap(cap: HostCap): bool { return _.caps.hasCap(cap); }
    fn hasPendingSubmit(): bool { return _.core.hasPendingSubmit(); }
    fn hasPendingOffscreen(): bool { return _.core.hasPendingOffscreen(); }

    /// Detaches from the live host without closing it, returning the handle for later `adopt`.
    fn detach(*_): u64 {
        _.core.fb.retireLive();
        return _.core.detachHost();
    }

    /// Closes the native window if open; keeps live state intact if host returns `CLOSE_WRONG_THREAD`.
    fn close(*_, host: auto): bool {
        const h = _.core.hostHandle();
        if (h == 0) return false;
        const rc = host.close(h);
        if (!_.core.completeClose(rc)) return false;
        _.core.fb.retireLive();
        _.last_onscreen_active = false;
        _.clearStagedA11y();
        _.overlay_hits.clearRetainingCapacity();
        _.overlay_hits_blocking = 0;
        _.overlay_hits_dirty = false;
        _.overlay_hits_synced = false;
        _.cursor = PointerCursor.Default;
        return true;
    }

    // --- Window Chrome, Sizing, Cursor & Event Posting ---
    fn setVisible(*_, host: auto, visible: bool) { const h = _.core.hostHandle(); if (h != 0) * = host.setVisible(h, shellFlag(visible)); }
    fn setTitle(host: auto, title: []const u8): bool { const h = _.core.hostHandle(); return h != 0 && host.setTitle(h, title) == 1; }
    fn setTheme(*_, host: auto, theme: ThemeKind): bool { _.core.theme = theme; const h = _.core.hostHandle(); return h != 0 && host.setTheme(h, shellFlag(theme == ThemeKind.Light)) == 1; }
    fn setWindowLevel(*_, host: auto, level: WindowLevel): bool { const h = _.core.hostHandle(); return h != 0 && host.setWindowLevel(h, level.bits()) == 1; }
    fn setLogicalSize(*_, host: auto, w_pt: u32, h_pt: u32) {
        const h = _.core.hostHandle();
        if (h != 0 && w_pt >= 10 && h_pt >= 10) { host.setLogicalSize(h, w_pt, h_pt); _.core.info.w = w_pt as f32; _.core.info.h = h_pt as f32; }
    }
    fn setMinSize(*_, host: auto, min_w_pt: f32, min_h_pt: f32): bool { const h = _.core.hostHandle(); return h != 0 && host.setMinSize(h, clampMinPt(min_w_pt), clampMinPt(min_h_pt)) == 1; }
    fn setCursor(*_, host: auto, next_cursor: PointerCursor): bool {
        const h = _.core.hostHandle(); if (h == 0) return false;
        if (_.cursor == next_cursor) return true;
        const ok = host.setCursor(h, next_cursor.raw()) == 1; if (ok) _.cursor = next_cursor; return ok;
    }
    fn postEvent(host: auto, kind: u32, mods: u32, a: i32, b: i32): bool { const h = _.core.hostHandle(); return h != 0 && host.postEvent(h, kind as u64, mods as u64, a as i64, b as i64) == 1; }
    fn watchFd(host: auto, fd: i32, event_kind: u32): FdWake? { const h = _.core.hostHandle(); if (h == 0 || fd < 0) return null; const wh = host.watchFd(h, fd, event_kind); return if (wh == 0) null else FdWake{ handle: wh }; }
    fn poll(host: auto, wait_ms: u64, ev_out: []HostEvent): usize { const h = _.core.hostHandle(); return if (h == 0 || ev_out.len == 0) 0 else host.poll(h, wait_ms, ev_out) as usize; }

    // --- Fonts, Text Measurement, Images & Pixel Readback ---
    fn font(*_, host: auto, face: u8, spec: []const u8, weight: u8): bool { const h = _.core.hostHandle(); if (h == 0) return false; _.fontset_rev += 1; return host.font(h, face as u64, spec, weight as u64) == 1; }
    fn fontFeatures(*_, host: auto, face: u8, features: []const u8): bool { const h = _.core.hostHandle(); if (h == 0) return false; const ok = host.fontFeatures(h, face as u64, features) == 1; if (ok) _.fontset_rev += 1; return ok; }
    fn measureBytes(host: auto, text: []const u8, size_pt: f32, weight: u8, family: []const u8): f32 { const h = _.core.hostHandle(); return if (h == 0 || text.len == 0 || !(size_pt > 0.0)) 0.0 else host.measureText(h, text, size_pt, weight as u64, family); }
    fn uploadImage(*_, host: auto, rgba: []const u8, w: u64, h: u64): ImageId ! RaiiColError { return _.replaceImage(host, ImageId.none(), rgba, w, h); }
    fn replaceImage(*_, host: auto, id: ImageId, rgba: []const u8, w: u64, h: u64): ImageId ! RaiiColError {
        const hh = _.core.hostHandle(); if (hh == 0 || id.isExternal()) return ImageId.none();
        const out = ImageId{ raw: host.image(hh, id.raw as u64, rgba, w, h) as u32 };
        _.core.noteImageWrite(id, out)?; return out;
    }
    fn releaseImage(*_, host: auto, id: ImageId) { const hh = _.core.hostHandle(); if (hh == 0 || id.isNone() || id.isExternal()) return; * = host.releaseImage(hh, id.raw as u64); _.core.noteImageRelease(id); }
    fn screenshot(host: auto, path: []const u8): bool { const h = _.core.hostHandle(); return h != 0 && path.len > 0 && host.screenshot(h, path) == 1; }
    fn pixelSize(host: auto): PixelSize { const h = _.core.hostHandle(); if (h == 0) return PixelSize{}; let empty: [0]u8 = []; return PixelSize.unpack(host.readPixels(h, empty[0..0])); }
    fn readPixels(host: auto, dst: []u8): u64 { const h = _.core.hostHandle(); return if (h == 0 || dst.len == 0) 0 else host.readPixels(h, dst); }

    // --- Display, Scale, Hotkeys, Glass, External Textures, Panel & Shaders ---
    fn displayAtPointer(host: auto): WindowDisplayMetrics? { const h = _.core.hostHandle(); if (h == 0) return null; let m = WindowDisplayMetrics.zero(); return if (host.displayAtPointer(h, *m) == 1) m else null; }
    fn windowDisplay(host: auto): WindowDisplayMetrics? { const h = _.core.hostHandle(); if (h == 0) return null; let m = WindowDisplayMetrics.zero(); return if (host.windowDisplay(h, *m) == 1) m else null; }
    fn setUiScale(*_, host: auto, scale_milli: u64): bool {
        const h = _.core.hostHandle();
        const ok = h != 0 && _.caps.has(CAP_UI_SCALE) && scale_milli != 0 && host.setUiScale(h, scale_milli) == 1;
        if (ok) { _.fontset_rev += 1; _.core.info.scale = (scale_milli as f32) / 1000.0; }
        return ok;
    }
    fn uiScale(host: auto): f32 { const h = _.core.hostHandle(); return if (h == 0 || !_.caps.has(CAP_UI_SCALE)) 1.0 else host.uiScale(h); }
    fn registerHotkey(*_, host: auto, id: u32, key_code: u32, mods: Mods): bool ! RaiiColError {
        const h = _.core.hostHandle(); if (h == 0 || !_.caps.has(CAP_HOTKEYS)) return false;
        if (host.registerHotkey(h, id as u64, key_code as u64, macModBits(mods) as u64) != 1) return false;
        return _.core.input.registerHotkey(id, key_code, mods);
    }
    fn unregisterHotkey(*_, host: auto, id: u32): bool {
        const h = _.core.hostHandle(); if (h == 0 || !_.caps.has(CAP_HOTKEYS)) return false;
        const ok = host.unregisterHotkey(h, id as u64) == 1; if (ok) * = _.core.input.unregisterHotkey(id); return ok;
    }
    fn setGlass(*_, host: auto, knobs: GlassKnobs): bool { const h = _.core.hostHandle(); return h != 0 && _.caps.has(CAP_GLASS) && host.setGlass(h, knobs) == 1; }
    fn uploadExternal(*_, host: auto, slot: ExternalSlot, pixels: []const u8, w: u64, h: u64, order: PixelOrder): bool {
        const hh = _.core.hostHandle();
        if (hh == 0 || !_.caps.has(CAP_EXTERNAL_TEX) || w == 0 || h == 0 || w > 16384 || h > 16384) return false;
        return host.uploadExternal(hh, slot.raw as u64, pixels, w, h, w * 4, pixelOrderRaw(order)) == 1 && _.core.replaceExternalSlot(slot, true);
    }
    fn clearExternal(*_, host: auto, slot: ExternalSlot) { const hh = _.core.hostHandle(); if (hh != 0 && _.caps.has(CAP_EXTERNAL_TEX) && host.clearExternal(hh, slot.raw as u64) == 1) * = _.core.replaceExternalSlot(slot, false); }
    fn evictIconBytes(*_, host: auto, key_bytes: []const u8): bool { const h = _.core.hostHandle(); return h != 0 && _.caps.has(CAP_ICONS) && host.evictIcon(h, key_bytes) > 0; }
    fn haptic(host: auto, kind: u32): bool { const h = _.core.hostHandle(); return h != 0 && _.caps.has(CAP_HAPTICS) && host.haptic(h, kind as u64) == 1; }
    fn setScreenSharePrivate(*_, host: auto, hidden: bool): bool { const h = _.core.hostHandle(); return h != 0 && _.caps.has(CAP_SCREEN_SHARE_PRIV) && host.setScreenSharePrivate(h, shellFlag(hidden)) == 1; }
    fn setDockIconVisible(*_, host: auto, visible: bool): bool { const h = _.core.hostHandle(); return h != 0 && _.caps.has(CAP_DOCK_ICON) && host.setDockIconVisible(h, shellFlag(visible)) == 1; }
    fn panelHasKeyFocus(host: auto): bool { const h = _.core.hostHandle(); return h != 0 && _.caps.has(CAP_PANEL_ORIGIN) && host.panelHasKeyFocus(h) == 1; }
    fn panelOrigin(host: auto): PanelPoint? { const h = _.core.hostHandle(); if (h == 0 || !_.caps.has(CAP_PANEL_ORIGIN)) return null; let xy: [2]f32 = [0.0, 0.0]; return if (host.panelOrigin(h, *xy) == 1) PanelPoint{ x: xy[0], y: xy[1] } else null; }
    fn setPanelOrigin(*_, host: auto, x: f32, y: f32): bool { const h = _.core.hostHandle(); return h != 0 && _.caps.has(CAP_PANEL_ORIGIN) && host.setPanelOrigin(h, x, y) == 1; }
    fn hideToApp(*_, host: auto, target_pid: i32): bool { const h = _.core.hostHandle(); return h != 0 && _.caps.has(CAP_HIDE_TO_APP) && host.hideToApp(h, target_pid) == 1; }
    fn launchPrevPid(host: auto): i32 { const h = _.core.hostHandle(); return if (h == 0 || !_.caps.has(CAP_HIDE_TO_APP)) 0 else host.launchPrevPid(h); }
    fn reloadShaders(*_, host: auto, msl: []const u8): bool { const h = _.core.hostHandle(); return h != 0 && _.caps.has(CAP_SHADER_RELOAD) && msl.len > 0 && host.reloadShaders(h, msl) == 1; }
    fn shaderReloadStatus(host: auto, msg_out: []u8): ShaderReloadStatus { const h = _.core.hostHandle(); return if (h == 0 || !_.caps.has(CAP_SHADER_RELOAD)) ShaderReloadStatus.unpack(0) else ShaderReloadStatus.unpack(host.shaderReloadStatus(h, msg_out)); }
    fn clipboardRead(host: auto, out: []u8): u64 { const h = _.core.hostHandle(); return if (h == 0) 0 else host.clipboardRead(h, out); }
    fn clipboardWrite(host: auto, txt: []const u8): bool { const h = _.core.hostHandle(); return h != 0 && host.clipboardWrite(h, txt) == 1; }

    // --- Accessibility Staging & Flushing ---

    fn clearStagedA11y(*_) {
        _.a11y_nodes.clearRetainingCapacity();
        _.a11y_removed.clearRetainingCapacity();
        _.a11y_bytes.clearRetainingCapacity();
        _.a11y_focus_changed = false;
        _.a11y_dirty = false;
    }

    fn stageA11y(*_, upd: &A11yUpdate): void ! RaiiColError {
        if (!_.a11y_dirty) _.clearStagedA11y();
        const ns = upd.nodes.asSlice();
        let i: usize = 0;
        while (i < ns.len) : (i += 1) { _.a11y_nodes.push(ns[i])?; }
        const rs = upd.removed.asSlice();
        i = 0;
        while (i < rs.len) : (i += 1) { _.a11y_removed.push(rs[i])?; }
        if (upd.text.len > 0) _.a11y_bytes.appendSlice(upd.text.asSlice())?;
        if (upd.focus_changed) {
            _.a11y_focus = upd.focus_id;
            _.a11y_focus_changed = true;
        }
        _.a11y_dirty = true;
    }

    fn flushA11y(*_, host: auto): bool {
        if (!_.a11y_dirty) return false;
        const h = _.core.hostHandle();
        if (h == 0 || !_.caps.has(CAP_A11Y)) {
            _.clearStagedA11y();
            return false;
        }
        const ok = host.a11yUpdate(
            h,
            _.a11y_nodes.asSlice(),
            _.a11y_removed.asSlice(),
            _.a11y_bytes.asSlice(),
            _.a11y_focus,
            shellFlag(_.a11y_focus_changed),
        ) == 1;
        if (ok) _.clearStagedA11y();
        return ok;
    }

    fn pushA11y(*_, host: auto, upd: &A11yUpdate): bool ! RaiiColError {
        if (_.core.hostHandle() == 0 || !_.caps.has(CAP_A11Y) || upd.size() == 0) return false;
        _.core.noteAccess(upd);
        _.stageA11y(upd)?;
        return _.flushA11y(host);
    }

    fn a11yAnnounceBytes(host: auto, text: []const u8, polite: bool): bool {
        const h = _.core.hostHandle();
        return h != 0 && _.caps.has(CAP_A11Y) && text.len > 0
            && host.a11yAnnounce(h, text, shellFlag(polite)) == 1;
    }

    // --- IME Cursor, Preedit, Commit & Flushing ---

    fn setImeCursor(*_, host: auto, cursor: HostImeCursor): bool {
        const h = _.core.hostHandle();
        return h != 0 && _.caps.has(CAP_IME) && host.setImeCursor(h, cursor) == 1;
    }

    fn imePreedit(host: auto, out: []u8): u64 {
        const h = _.core.hostHandle();
        return if (h == 0 || !_.caps.has(CAP_IME)) 0 else host.imePreedit(h, out);
    }

    fn imeCommit(host: auto, out: []u8): u64 {
        const h = _.core.hostHandle();
        return if (h == 0 || !_.caps.has(CAP_IME)) 0 else host.imeCommit(h, out);
    }

    fn flushIme(*_, host: auto) {
        if (_.core.cancel_ime && _.setImeCursor(host, HostImeCursor.inactive())) {
            _.core.cancel_ime = false;
            _.core.ime_dirty = _.core.ime_cursor.active != 0;
        }
        if (_.core.ime_dirty && _.setImeCursor(host, _.core.ime_cursor)) {
            _.core.ime_dirty = false;
        }
    }

    // --- Two-Pass Overlay Hit Staging & Flushing ---

    fn stageOverlayHits(*_, has_overlay: bool, hits: []const Hit): void ! RaiiColError {
        if (!_.caps.has(CAP_LAYER_OVERLAY)) return;
        const prev_len = _.overlay_hits.len;
        const prev_blocking = _.overlay_hits_blocking;
        let next_len: usize = 0;
        let block_end: usize = 0;
        let changed = false;
        if (has_overlay) {
            // Pass 1: blocking overlay containers (`blocks == true`)
            let i: usize = 0;
            while (i < hits.len) : (i += 1) {
                const h = hits[i];
                if (!h.overlay || !h.blocks || !overlayRectValid(h.at)) continue;
                if ((next_len as u64) >= OVERLAY_HIT_CAP) break;
                if (next_len <= 64 && overlayRectCovered(_.overlay_hits.asSlice(), next_len, h.at)) continue;
                if (putOverlayHit(*_.overlay_hits, prev_len, next_len, h.at)?) changed = true;
                next_len += 1;
            }
            block_end = next_len;
            // Pass 2: interactive overlay hits (`blocks == false`) not already covered by a backdrop
            i = 0;
            while (i < hits.len) : (i += 1) {
                const h = hits[i];
                if (!h.overlay || h.blocks || !overlayRectValid(h.at)) continue;
                if ((next_len as u64) >= OVERLAY_HIT_CAP) break;
                if (block_end > 0 && block_end <= 64 && overlayRectCovered(_.overlay_hits.asSlice(), block_end, h.at)) continue;
                if (putOverlayHit(*_.overlay_hits, prev_len, next_len, h.at)?) changed = true;
                next_len += 1;
            }
        }
        if (next_len < prev_len) {
            _.overlay_hits.truncate(next_len);
            changed = true;
        }
        if (block_end != prev_blocking) {
            _.overlay_hits_blocking = block_end;
            changed = true;
        }
        if (changed || !_.overlay_hits_synced) _.overlay_hits_dirty = true;
    }

    fn flushOverlayHits(*_, host: auto) {
        if (!_.overlay_hits_dirty) return;
        const h = _.core.hostHandle();
        if (h == 0) return;
        if (!_.caps.has(CAP_LAYER_OVERLAY)) {
            _.overlay_hits_dirty = false;
            _.overlay_hits_synced = true;
            return;
        }
        if (host.setOverlayHits(h, _.overlay_hits.asSlice(), _.overlay_hits_blocking as u64) == 1) {
            _.overlay_hits_dirty = false;
            _.overlay_hits_synced = true;
        }
    }

    // --- Frame Encoding & Host Submission (`flush`, `flushOffscreen`, `flushSync`) ---

    fn swapDeferEncode(*_, deferred: bool): bool {
        const prev = _.defer_encode;
        _.defer_encode = deferred;
        return prev;
    }

    fn needsActiveDisarm(active: bool): bool {
        return _.isOpen() && _.last_onscreen_active && !active;
    }

    fn encode(
        *_,
        decl: &EncodeDecl,
        shown: &EncodeShown,
        surfaces: []const SurfacePlacement,
        hits: []const Hit,
        has_overlay: bool,
        cancel_ime_flag: bool,
        ime_cursor: HostImeCursor,
        kind: FrameKind,
    ): void ! RaiiColError {
        if (_.defer_encode) return;
        _.core.encode(decl, shown, surfaces, cancel_ime_flag, ime_cursor, kind)?;
        _.stageOverlayHits(has_overlay, hits)?;
    }

    fn flushWithFlags(
        *_,
        host: auto,
        text_bytes: []const u8,
        kind: FrameKind,
        active: bool,
        animating: bool,
        req_flags: u64,
    ): u64 ! RaiiColError {
        const h = _.core.hostHandle();
        if (h == 0) return 0;
        if (_.core.fullscreen) {
            * = host.toggleFullscreen(h);
            _.core.fullscreen = false;
        }
        _.flushIme(host);
        if (_.a11y_dirty && _.caps.has(CAP_A11Y)) * = _.flushA11y(host);
        const fence = _.core.gpu.beginFrame(&_.core.fb) ?? return 0;
        const onscreen = (req_flags & PRESENT_OFFSCREEN) == 0;
        if (onscreen) {
            _.flushOverlayHits(host);
            _.core.syncMovingRunLoose(animating)?;
        }
        const resolved = _.core.resolveSubmit(kind, req_flags);
        const tris = _.core.fb.tris.len as u64;
        const icons = _.core.fb.icons.len as u64;
        const args = _.core.presentArgs(resolved.kind, active);
        const submit_flags = args.flags | resolved.extra_flags;
        _.core.last_present_flags = submit_flags;
        if (onscreen) _.last_onscreen_active = active;
        const prev_tok = host.gpuFence(h, 0);
        const frame_text = if (_.core.fb.text.len > 0) _.core.fb.text.asSlice() else text_bytes;
        const us = host.presentFrame(
            h,
            _.core.fb.quads.asSlice(),
            _.core.fb.tris.asSlice(),
            _.core.fb.icons.asSlice(),
            _.core.fb.runs.asSlice(),
            frame_text,
            _.core.fb.strokes.asSlice(),
            _.core.fb.images.asSlice(),
            _.core.fb.clips.asSlice(),
            submit_flags,
            args.sidebar_w_milli,
        );
        if (onscreen) _.core.restoreAutoLoose();
        _.core.clearSubmit(req_flags);
        const next_tok = host.gpuFence(h, 0);
        _.core.gpu.settle(fence, prev_tok, next_tok);
        _.last_tris = if (_.caps.has(CAP_TRIS)) tris else 0;
        _.last_icons = if (_.caps.has(CAP_ICONS)) icons else 0;
        _.last_strokes = _.core.fb.strokes.len as u64;
        _.last_gpu_us = us;
        return us;
    }

    fn flushWithAnim(*_, host: auto, text_bytes: []const u8, kind: FrameKind, active: bool, animating: bool, req_flags: u64): u64 ! RaiiColError {
        return _.flushWithFlags(host, text_bytes, kind, active, animating, req_flags);
    }

    fn flush(*_, host: auto, text_bytes: []const u8, kind: FrameKind, active: bool): u64 ! RaiiColError {
        return _.flushWithFlags(host, text_bytes, kind, active, active, 0);
    }

    fn flushOffscreen(*_, host: auto, text_bytes: []const u8, kind: FrameKind, active: bool): u64 ! RaiiColError {
        return _.flushWithFlags(host, text_bytes, kind, active, active, PRESENT_OFFSCREEN);
    }

    fn flushSync(*_, host: auto, text_bytes: []const u8, kind: FrameKind, active: bool): u64 ! RaiiColError {
        return _.flushWithFlags(host, text_bytes, kind, active, active, PRESENT_SYNC_TX);
    }

    fn deinit(*_) {
        _.core.deinit();
        _.a11y_nodes.deinit();
        _.a11y_removed.deinit();
        _.a11y_bytes.deinit();
        _.overlay_hits.deinit();
    }
    ~init() { _.deinit(); }
}

fn resolveWindowCaps(host: auto, handle: u64): WindowCaps {
    let caps = WindowCaps.fromBits(host.hostCapabilities());
    if (handle == 0) return caps;
    let xy: [2]f32 = [0.0, 0.0];
    if (host.panelOrigin(handle, *xy) == 1) {
        caps = caps.withCap(HostCap.PanelOrigin);
    } else if (!caps.hasCap(HostCap.PanelOrigin)) {
        caps = caps.withoutCap(HostCap.PanelOrigin);
    }
    return caps;
}
