// Origin: Ported from _ref/blood/pkg/ui/app/spec.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Declarative desktop window geometry, chrome, lifecycle policies (`ClosePolicy`, `QuitPolicy`),
// `WindowKind`, `WindowSpec`, `AppSpec`, `FontSet`, and FD/channel wake constants. Pure Safe CP Strict-RAII.
import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { ThemeKind, nonnegF32 } from "../gpu/abi.cp";
import { Size } from "../style.cp";
import { MotionPref } from "../motion/track.cp";
import {
    BackingScale, FloatingPanelSpec, HeadlessSurfaceSpec, OverlayHudSpec, PanelFocus,
    StandardSurfaceSpec, SurfaceMode, WindowLevel,
} from "../host/fakeShell.cp";

// Constants & Single-Window Key (`spec.blood`)
/// App-level quit modifier bit carried on `EV_QUIT` (`UI_QUIT_APP`, e.g. macOS Cmd+Q / Windows WM_QUIT).
pub const QUIT_APP: u32 = 0x8000_0000;
/// Custom `HostEvent.kind` posted by `WindowShell.watchFd` for `Shell.fd` wakes (`fd` in `ev.a`).
pub const FD_WAKE_EVENT_KIND: u32 = 0x4001;
/// Custom `HostEvent.kind` used by cross-thread channel wakeups (`channel_id` in `ev.a`).
pub const CHANNEL_WAKE_EVENT_KIND: u32 = 0x4002;
/// Single-window idle poll sleep (ms) when no animation, timer, or degraded FD wake is pending.
pub const DEFAULT_IDLE_WAIT_MS: u64 = 60_000;
/// Poll cap (ms) while an animation/scroll/drift is active or multiple windows are open.
pub const ACTIVE_WAIT_MS: u64 = 16;
/// Poll ceiling (ms) when a `Shell.fd` wake could not attach (e.g. hosts without `watchFd`).
pub const DEGRADED_FD_WAIT_MS: u64 = 4;
/// Maximum events drained per window on one poll turn (prevents one window from starving siblings).
pub const PER_WINDOW_EVENT_CAP: usize = 64;
/// Maximum logical dimension accepted by native hosts (matches `window/shell.cp`).
pub const MAX_LOGICAL_PT: f32 = 16384.0;
/// Single-window key type for `AppRunner<Main, Msg>` and single-window helpers.
pub struct Main {
    tag: u8 = 0,
    fn eql(other: Main): bool { return _.tag == other.tag; }
}
/// Default window key value for single-window apps.
pub const MAIN: Main = Main{ tag: 0 };
/// Logical point screen/panel origin.
pub struct AppPoint {
    x: f32 = 0.0,
    y: f32 = 0.0,
    static fn init(x: f32, y: f32): AppPoint { return AppPoint{ x: x, y: y }; }
    fn eql(other: AppPoint): bool { return _.x == other.x && _.y == other.y; }
}
/// Toolbar configuration for a `WindowKind.Standard` window (`sidebar_w` exists only when unified).
pub enum Toolbar {
    None,
    Unified: f32,
    static fn none(): Toolbar { return Toolbar.None; }
    static fn unified(sidebar_w: f32): Toolbar { return Toolbar{ .Unified = sidebar_w }; }
    fn isNone(): bool {
        switch (_) { .None => return true, else => return false }
    }
    fn sidebarW(): f32 {
        switch (_) { .None => return 0.0, .Unified sw => return sw }
    }
    fn eql(other: Toolbar): bool {
        switch (_) {
            .None => return other.isNone(),
            .Unified a => switch (other) {
                .Unified b => return a == b,
                .None => return false,
            },
        }
    }
}
/// How `AppRunner` handles a window's close request (`EV_QUIT` on that window).
pub enum ClosePolicy: u8 {
    /// Close and remove the window immediately, suppressing automatic reopen while the same WinId stays declared.
    Close = 0,
    /// Hide the window immediately without closing it and keep it hidden until shell emits `visible: false` or omits it.
    Hide = 1,
    /// Keep the window open; receive close requests through `Shell.onClose` and decide.
    Ask = 2,
    fn eql(other: ClosePolicy): bool { return _ == other; }
}
/// How `AppRunner` reacts when no live windows remain or when app-level `QUIT_APP` arrives.
pub enum QuitPolicy: u8 {
    /// Exit the runner loop once the last live window closes, or deliver `Shell.onQuit` when attached.
    LastWindowClosed = 0,
    /// Keep running until `requestQuit()` or `Cmds.quit()`. Never fires `onQuit` on single-window close.
    Explicit = 1,
    /// Keep running and deliver `Shell.onQuit` when attached, or set `quitRequested()` otherwise.
    Ask = 2,
    fn eql(other: QuitPolicy): bool { return _ == other; }
}

// `WindowKind`, `WindowSpec` & `AppSpec`

pub struct StandardWindowKind {
    initial_size: Size = Size{ w: 800.0, h: 600.0 },
    initial_origin: AppPoint? = null,
    min: Size? = null,
    toolbar: Toolbar = Toolbar.None,
    close: ClosePolicy = ClosePolicy.Close,
    visible: bool = true,
    tabbed: bool = false,
    fn eql(other: StandardWindowKind): bool {
        return _.initial_size.eql(other.initial_size)
            && optPointEql(_.initial_origin, other.initial_origin)
            && optSizeEql(_.min, other.min)
            && _.toolbar.eql(other.toolbar)
            && _.close == other.close
            && _.visible == other.visible
            && _.tabbed == other.tabbed;
    }
}

pub struct FloatingPanelKind {
    size: Size = Size{ w: 360.0, h: 480.0 },
    origin: AppPoint? = null,
    min: Size? = null,
    focus: PanelFocus = PanelFocus.NonActivating,
    ignores_mouse: bool = false,
    close: ClosePolicy = ClosePolicy.Hide,
    visible: bool = true,
    fn eql(other: FloatingPanelKind): bool {
        return _.size.eql(other.size)
            && optPointEql(_.origin, other.origin)
            && optSizeEql(_.min, other.min)
            && _.focus == other.focus
            && _.ignores_mouse == other.ignores_mouse
            && _.close == other.close
            && _.visible == other.visible;
    }
}

pub struct OverlayHudKind {
    size: Size = Size{ w: 320.0, h: 80.0 },
    origin: AppPoint? = null,
    ignores_mouse: bool = false,
    level: WindowLevel = WindowLevel.Status,
    close: ClosePolicy = ClosePolicy.Hide,
    visible: bool = true,
    fn eql(other: OverlayHudKind): bool {
        return _.size.eql(other.size)
            && optPointEql(_.origin, other.origin)
            && _.ignores_mouse == other.ignores_mouse
            && _.level == other.level
            && _.close == other.close
            && _.visible == other.visible;
    }
}

fn optPointEql(a: AppPoint?, b: AppPoint?): bool {
    if (va := a) { if (vb := b) return va.eql(vb); return false; } return b == null;
}

fn optSizeEql(a: Size?, b: Size?): bool {
    if (va := a) { if (vb := b) return va.eql(vb); return false; } return b == null;
}
/// Desktop window kind and geometry (`Standard`, `FloatingPanel`, `OverlayHud`).
pub enum WindowKind {
    Standard: StandardWindowKind,
    FloatingPanel: FloatingPanelKind,
    OverlayHud: OverlayHudKind,
    static fn standard(w: f32, h: f32): WindowKind {
        return WindowKind{ .Standard = StandardWindowKind{ initial_size: Size{ w: w, h: h } } };
    }
    static fn floatingPanel(w: f32, h: f32): WindowKind {
        return WindowKind{ .FloatingPanel = FloatingPanelKind{ size: Size{ w: w, h: h } } };
    }
    static fn overlayHud(w: f32, h: f32): WindowKind {
        return WindowKind{ .OverlayHud = OverlayHudKind{ size: Size{ w: w, h: h } } };
    }
    fn isStandard(): bool {
        switch (_) { .Standard => return true, else => return false }
    }
    fn eql(other: WindowKind): bool {
        switch (_) {
            .Standard a => switch (other) { .Standard b => return a.eql(b), else => return false },
            .FloatingPanel a => switch (other) { .FloatingPanel b => return a.eql(b), else => return false },
            .OverlayHud a => switch (other) { .OverlayHud b => return a.eql(b), else => return false },
        }
    }
    /// Converts a `WindowKind` into the canonical native `SurfaceMode` for `WindowShell.open`.
    fn surfaceMode(start_hidden: bool): SurfaceMode {
        const mn = kindMinSize(_);
        switch (_) {
            .Standard s => return SurfaceMode{
                .Standard = StandardSurfaceSpec{
                    start_hidden: start_hidden,
                    unified_toolbar: !s.toolbar.isNone(),
                    tabbed: s.tabbed,
                    min_w_pt: mn.w,
                    min_h_pt: mn.h,
                },
            },
            .FloatingPanel p => return SurfaceMode{
                .FloatingPanel = FloatingPanelSpec{
                    start_hidden: start_hidden,
                    focus: p.focus,
                    ignores_mouse: p.ignores_mouse,
                    min_w_pt: mn.w,
                    min_h_pt: mn.h,
                },
            },
            .OverlayHud h => return SurfaceMode{
                .OverlayHud = OverlayHudSpec{
                    start_hidden: start_hidden,
                    ignores_mouse: h.ignores_mouse,
                },
            },
        }
    }
    /// Converts a `WindowKind` into a `SurfaceMode.Headless` at `scale`, preserving min size.
    fn headlessMode(scale: BackingScale): SurfaceMode {
        const mn = kindMinSize(_);
        return SurfaceMode{
            .Headless = HeadlessSurfaceSpec{
                scale: scale,
                min_w_pt: mn.w,
                min_h_pt: mn.h,
            },
        };
    }
}
/// Value equality for `ThemeKind`.
pub fn themeEq(a: ThemeKind, b: ThemeKind): bool { return a == b; }
/// Full declarative specification for one desktop window.
pub struct WindowSpec {
    kind: WindowKind = WindowKind{ .Standard = StandardWindowKind{} },
    theme: ThemeKind = ThemeKind.Dark,
    motion: MotionPref = MotionPref.Full,
    screen_share_private: bool = false,
    capacity: usize = 256,
    static fn standard(w: f32, h: f32): WindowSpec {
        return WindowSpec{ kind: WindowKind.standard(w, h) };
    }
    static fn floatingPanel(w: f32, h: f32): WindowSpec {
        return WindowSpec{ kind: WindowKind.floatingPanel(w, h) };
    }
    static fn overlayHud(w: f32, h: f32): WindowSpec {
        return WindowSpec{ kind: WindowKind.overlayHud(w, h) };
    }
    fn withTheme(t: ThemeKind): WindowSpec { let s = _; s.theme = t; return s; }
    fn withMotion(m: MotionPref): WindowSpec { let s = _; s.motion = m; return s; }
    fn withPrivate(priv_flag: bool): WindowSpec { let s = _; s.screen_share_private = priv_flag; return s; }
    fn withCapacity(cap: usize): WindowSpec { let s = _; s.capacity = cap; return s; }
    fn eql(other: WindowSpec): bool {
        return _.kind.eql(other.kind)
            && themeEq(_.theme, other.theme)
            && _.motion == other.motion
            && _.capacity == other.capacity
            && _.screen_share_private == other.screen_share_private;
    }
}

// FontSet & AppSpec (`spec.blood`)
/// Stored font family/file registration packed inside `FontSet`.
pub struct FontSpecEntry {
    face: u8 = 0,
    spec_off: usize = 0,
    spec_len: usize = 0,
    weight: u8 = 0,
}
/// Reusable collection of font registrations installed via `AppRunner.setFonts`.
pub struct FontSet {
    items: ManagedVec<FontSpecEntry>,
    spec_bytes: OwnedBytes,
    static fn init(alloc: std.mem.Allocator): FontSet {
        return FontSet{ items: ManagedVec<FontSpecEntry>.init(alloc), spec_bytes: OwnedBytes.init(alloc), };
    }
    fn len(): usize { return _.items.len; }
    fn isEmpty(): bool { return _.items.len == 0; }
    fn specAt(idx: usize): []const u8 {
        if (idx >= _.items.len) return "";
        const e = _.items.buf[idx];
        const raw = _.spec_bytes.asSlice();
        if (e.spec_off > raw.len || e.spec_len > raw.len - e.spec_off) return "";
        return raw[e.spec_off .. e.spec_off + e.spec_len];
    }
    fn entryAt(idx: usize): FontSpecEntry? { if (idx >= _.items.len) return null; return _.items.buf[idx]; }
    /// Adds or replaces the registration for `(face, weight)`.
    fn add(*_, face: u8, spec: []const u8, weight: u8): void ! RaiiColError {
        const off = _.spec_bytes.len;
        if (spec.len > 0) _.spec_bytes.appendSlice(spec)?;
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            if (_.items.buf[i].face == face && _.items.buf[i].weight == weight) {
                _.items.buf[i].spec_off = off;
                _.items.buf[i].spec_len = spec.len;
                return;
            }
        }
        _.items.push(FontSpecEntry{ face: face, spec_off: off, spec_len: spec.len, weight: weight })?;
    }
    fn clear(*_) { _.items.clearRetainingCapacity(); _.spec_bytes.clearRetainingCapacity(); }
    fn clone(alloc: std.mem.Allocator): FontSet ! RaiiColError {
        let out = FontSet.init(alloc);
        let ok = false;
        defer if (!ok) out.~init();
        if (_.spec_bytes.len > 0) out.spec_bytes.appendSlice(_.spec_bytes.asSlice())?;
        if (_.items.len > 0) out.items.appendSlice(_.items.asSlice())?;
        ok = true;
        return out;
    }
    fn deinit(*_) { _.items.deinit(); _.spec_bytes.deinit(); }
    ~init() { _.deinit(); }
}
/// Recorded when opening a declared window fails (`!sh.isOpen()`), without crashing siblings.
pub struct OpenError<WinId> { id: WinId, }
/// Top-level multi-window application configuration passed to `AppRunner.initWithSpec`.
pub struct AppSpec {
    quit_policy: QuitPolicy = QuitPolicy.LastWindowClosed,
    idle_wait_ms: u64 = DEFAULT_IDLE_WAIT_MS,
    headless: bool = false,
    headless_scale: BackingScale = BackingScale.Retina2x,
    default_theme: ThemeKind = ThemeKind.Dark,
    default_motion: MotionPref = MotionPref.Full,
    max_shell_retries: u8 = 4,
    static fn desktop(): AppSpec { return AppSpec{}; }
    static fn headlessSpec(scale: BackingScale): AppSpec {
        return AppSpec{ headless: true, headless_scale: scale };
    }
}

// WindowKind Extractors & Dimension Clamping (`spec.blood`)

pub fn kindInitialSize(k: WindowKind): Size {
    switch (k) {
        .Standard s => return s.initial_size,
        .FloatingPanel p => return p.size,
        .OverlayHud h => return h.size,
    }
}

pub fn kindVisible(k: WindowKind): bool {
    switch (k) {
        .Standard s => return s.visible,
        .FloatingPanel p => return p.visible,
        .OverlayHud h => return h.visible,
    }
}

pub fn kindClosePolicy(k: WindowKind): ClosePolicy {
    switch (k) {
        .Standard s => return s.close,
        .FloatingPanel p => return p.close,
        .OverlayHud h => return h.close,
    }
}

pub fn kindMinSize(k: WindowKind): Size {
    switch (k) {
        .Standard s => return s.min ?? Size{ w: 0.0, h: 0.0 },
        .FloatingPanel p => return p.min ?? Size{ w: 0.0, h: 0.0 },
        .OverlayHud => return Size{ w: 0.0, h: 0.0 },
    }
}

pub fn kindSidebarW(k: WindowKind): f32 {
    switch (k) {
        .Standard s => return s.toolbar.sidebarW(),
        else => return 0.0,
    }
}

pub fn kindOrigin(k: WindowKind): AppPoint? {
    switch (k) {
        .Standard s => return s.initial_origin,
        .FloatingPanel p => return p.origin,
        .OverlayHud h => return h.origin,
    }
}

pub fn kindLevel(k: WindowKind): WindowLevel? {
    switch (k) {
        .OverlayHud h => return h.level,
        else => return null,
    }
}

pub fn clampMinPtApp(v: f32): f32 { const pos = nonnegF32(v); return if (pos > MAX_LOGICAL_PT) MAX_LOGICAL_PT else pos; }
/// Normalizes a logical dimension identically to `WindowShell.open` (`ceil(max(dim, min))`, capped at 16384).
pub fn clampOpenDimApp(dim: f32, min_pt: f32): u64 {
    const base = clampMinPtApp(dim);
    const min_c = clampMinPtApp(min_pt);
    const want = if (min_c > base) min_c else base;
    const floor_u: u64 = want as u64;
    return if ((floor_u as f32) < want) (floor_u + 1) else floor_u;
}
/// Clamps a reactive `FloatingPanel` / `OverlayHud` dimension to `[ceil(min), 16384]` (or `0` if `< 10`).
pub fn clampLogicalPt(v: f32, min_pt: f32): u32 { const d = clampOpenDimApp(v, min_pt); return if (d < 10) 0 else (d as u32); }
