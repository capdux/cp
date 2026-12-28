// Origin: Derived from _ref/blood/pkg/ui/{host_abi.blood,linux/*} (MIT, anomalyco/blood, commit 302a713fa5f2)
// @cap/ui-host — 100% Pure Safe Strict-RAII Native Window, 2-Layer 6-Band GPU Frame Host,
// Wayland text-input-v3 CJK IME, Horizontal+Vertical Scroll, and FreeType2+HarfBuzz Text API.

import std from "std";
import * as sys from "./_sys.cp";
import * as bridge from "./_bridge.cp";
import { OwnedBytes, ManagedVec } from "cap:col";

export * from "./_consts.cp";

pub type QuadInst = sys.CapQuadInst;
pub type GlyphInst = sys.CapGlyphInst;
pub type StrokeInst = sys.CapStrokeInst;
pub type TriInst = sys.CapTriInst;
pub type ImageInst = sys.CapImageInst;
pub type TextRun = sys.CapTextRun;
pub type IconRun = sys.CapIconRun;
pub type ClipRect = sys.CapClipRect;
pub type GlassKnobs = sys.CapGlassKnobs;
pub type A11yNode = sys.CapA11yNode;
pub type ShapedGlyph = sys.CapShapedGlyph;

pub err HostError {
    OpenFailed,
    NotAlive,
    InvalidArgument,
    OperationFailed,
    OutOfMemory,
    ReadbackFailed,
}

pub struct HostBytes {
    pub inner: OwnedBytes;

    pub fn asSlice(): []const u8 {
        return _.inner.asSlice();
    }

    pub fn length(): usize {
        return _.inner.length();
    }

    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.inner.deinit();
    }
}

pub struct HostReadback {
    pub pixels: OwnedBytes;
    pub width: u32 = 0;
    pub height: u32 = 0;

    pub fn asSlice(): []const u8 {
        return _.pixels.asSlice();
    }

    pub fn pixelAt(x: u32, y: u32): ([4]u8)? {
        if (x >= _.width || y >= _.height) return null;
        const off: usize = ((y as usize) * (_.width as usize) + (x as usize)) * 4;
        const s = _.pixels.asSlice();
        if (off + 4 > s.len) return null;
        return .{ s[off], s[off + 1], s[off + 2], s[off + 3] };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.pixels.deinit();
    }
}

pub struct HostEvent {
    pub kind: u32 = 0;
    pub mods: u32 = 0;
    pub a: i32 = 0;
    pub b: i32 = 0;
    pub t_ns: u64 = 0;

    pub fn scrollDxPt(): f32 {
        return (_.a as f32) / 16.0;
    }

    pub fn scrollDyPt(): f32 {
        return (_.b as f32) / 16.0;
    }

    pub fn isPreciseScroll(): bool {
        return (_.mods & sys.UI_WHEEL_PRECISE) != 0;
    }

    pub fn isComposedCommit(): bool {
        return _.kind == sys.UI_EV_COMMIT && (_.mods & sys.UI_COMMIT_COMPOSED) != 0;
    }
}

pub struct HostBackendCaps {
    pub bits: u64 = 0;

    pub fn hasTris(): bool { return (_.bits & sys.UI_CAP_TRIS) != 0; }
    pub fn hasGlass(): bool { return (_.bits & sys.UI_CAP_GLASS) != 0; }
    pub fn hasExternalTextures(): bool { return (_.bits & sys.UI_CAP_EXTERNAL_TEX) != 0; }
    pub fn hasUiScale(): bool { return (_.bits & sys.UI_CAP_UI_SCALE) != 0; }
    pub fn hasOverlayLayer(): bool { return (_.bits & sys.UI_CAP_LAYER_OVERLAY) != 0; }
    pub fn hasIme(): bool { return (_.bits & sys.UI_CAP_IME) != 0; }
    pub fn hasQuadFrost(): bool { return (_.bits & sys.UI_CAP_QUAD_FROST) != 0; }
    pub fn hasHorizontalScroll(): bool { return (_.bits & sys.UI_CAP_HSCROLL) != 0; }
    pub fn hasVulkanGpu(): bool { return (_.bits & sys.UI_CAP_VULKAN_GPU) != 0; }
}

pub struct HostDisplayMetrics {
    pub frame: [4]f32 = [0.0; 4];
    pub visible: [4]f32 = [0.0; 4];
    pub safe_insets: [4]f32 = [0.0; 4];
    pub aux_top_left_w: f32 = 0.0;
    pub aux_top_right_w: f32 = 0.0;
    pub scale: f32 = 1.0;
    pub flags: u32 = 0;

    pub fn isPrimary(): bool {
        return (_.flags & sys.UI_DISPLAY_IS_PRIMARY) != 0;
    }
}

pub struct HostWindowSize {
    pub width: u32 = 0;
    pub height: u32 = 0;
}

pub struct TextMeasureResult {
    pub width_pt: f32 = 0.0;
    pub ascent_pt: f32 = 0.0;
    pub descent_pt: f32 = 0.0;
    pub glyph_count: u32 = 0;
}

pub struct FontMetricsResult {
    pub ascent_pt: f32 = 0.0;
    pub descent_pt: f32 = 0.0;
    pub leading_pt: f32 = 0.0;
    pub cap_height_pt: f32 = 0.0;
}

pub struct ImeCursorRect {
    pub x: f32 = 0.0;
    pub y: f32 = 0.0;
    pub w: f32 = 1.0;
    pub h: f32 = 16.0;
    pub sel_start: u32 = 0;
    pub sel_end: u32 = 0;
    pub active: bool = true;
}

pub struct HostGlyphs {
    pub inner: ManagedVec<ShapedGlyph>;

    pub fn asSlice(): []const ShapedGlyph {
        return _.inner.asSlice();
    }

    pub fn length(): usize {
        return _.inner.length();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.inner.deinit();
    }
}

pub struct FrameSubmit {
    pub quads: []const QuadInst = &.{},
    pub tris: []const TriInst = &.{},
    pub icons: []const IconRun = &.{},
    pub runs: []const TextRun = &.{},
    pub text_bytes: []const u8 = "",
    pub strokes: []const StrokeInst = &.{},
    pub images: []const ImageInst = &.{},
    pub clips: []const ClipRect = &.{},
    pub flags: u64 = 0,
    pub sidebar_w_milli: u64 = 0,
}

/// Returns the native `@cap/ui-host` ABI version.
pub fn capUiAbiVersion(): u32 {
    return bridge.abiVersion();
}

/// Returns the capability bitmask supported by the active platform host.
pub fn capUiCapabilities(): HostBackendCaps {
    return HostBackendCaps{ bits: bridge.capabilities() };
}

/// Returns monotonic nanoseconds on the same clock domain as `HostEvent.t_ns`.
pub fn capUiNowNs(): u64 {
    return bridge.nowNs();
}

/// Helper to pack RGBA linear f32 into `[4]f16` premultiplied ink for `QuadInst` / `TriInst` / `StrokeInst`.
pub fn packLinearRgbaF16(r: f32, g: f32, b: f32, a: f32): [4]f16 {
    return .{ @floatCast(r * a), @floatCast(g * a), @floatCast(b * a), @floatCast(a) };
}

/// Helper to pack 8-bit sRGB color + alpha into linear premultiplied `[4]f16`.
pub fn packSrgbRgbaF16(r: u8, g: u8, b: u8, a: f32): [4]f16 {
    const lr = srgbByteToLin(r);
    const lg = srgbByteToLin(g);
    const lb = srgbByteToLin(b);
    return packLinearRgbaF16(lr, lg, lb, a);
}

fn srgbByteToLin(c: u8): f32 {
    if (c == 0) return 0.0;
    if (c == 255) return 1.0;
    const s: f32 = (c as f32) / 255.0;
    if (s <= 0.04045) return s / 12.92;
    return std.math.pow(f32, (s + 0.055) / 1.055, 2.4);
}

/// Safe Strict-RAII owner of an ABA-safe native window handle (`libcp_ui_host`).
/// Automatically calls `cap_ui_close` on scope exit via `~init()`.
pub struct NativeHostWindow {
    pub handle: u64 = 0;
    pub alive: bool = false;

    /// Opens a native desktop window (auto-detects Wayland -> X11 -> Headless fallback on Linux).
    pub static fn open(width: u32, height: u32, title: string, kind: u64): NativeHostWindow ! HostError {
        const h = bridge.open(width as u64, height as u64, title, kind);
        if (h == 0) return HostError.OpenFailed;
        return NativeHostWindow{ handle: h, alive: true };
    }

    /// Opens a deterministic headless offscreen RGBA8888 window (ideal for CI, CapSurf renderers & screenshots).
    pub static fn openHeadless(width: u32, height: u32, title: string): NativeHostWindow ! HostError {
        return NativeHostWindow.open(width, height, title, sys.UI_WINDOW_STANDARD | sys.UI_WINDOW_HEADLESS_DAEMON);
    }

    pub fn rawHandle(): u64 {
        return _.handle;
    }

    pub fn isAlive(): bool {
        return _.alive && _.handle != 0;
    }

    pub fn backendKind(): u32 {
        if (!_.isAlive()) return sys.CAP_UI_BACKEND_HEADLESS;
        return bridge.backendKind(_.handle);
    }

    pub fn backendCapabilities(): HostBackendCaps {
        return capUiCapabilities();
    }

    /// Returns true if this window has an active Vulkan 1.3 + SPIR-V GPU rendering pipeline.
    pub fn isVulkanActive(): bool {
        if (!_.isAlive()) return false;
        return bridge.isVulkanActive(_.handle);
    }

    /// Returns the active Vulkan GPU device name (e.g. hardware GPU or Mesa llvmpipe) in Strict-RAII `HostBytes`.
    pub fn gpuDeviceName(alloc: std.mem.Allocator): HostBytes ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        let empty: [0]u8 = undefined;
        const needed = bridge.gpuDeviceName(_.handle, empty[0..]);
        let out = OwnedBytes.init(alloc);
        if (needed > 0) {
            out.reserve(needed as usize) catch return HostError.OutOfMemory;
            const got = bridge.gpuDeviceName(_.handle, out.buf[0..needed as usize]);
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return HostBytes{ inner: move out };
    }

    pub fn setTitle(*_, title: string): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.setTitle(_.handle, title) == 0) return HostError.OperationFailed;
    }

    pub fn setVisible(*_, visible: bool): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.setVisible(_.handle, visible) == 0) return HostError.OperationFailed;
    }

    pub fn setTheme(*_, light: bool): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.setTheme(_.handle, light) == 0) return HostError.OperationFailed;
    }

    pub fn setCursor(*_, cursor_kind: u32): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.setCursor(_.handle, cursor_kind) == 0) return HostError.InvalidArgument;
    }

    pub fn setWindowLevel(*_, level: u64): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.setWindowLevel(_.handle, level) == 0) return HostError.InvalidArgument;
    }

    pub fn setLogicalSize(*_, width: u32, height: u32): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        bridge.setLogicalSize(_.handle, width, height);
    }

    pub fn setMinSize(*_, min_w: f32, min_h: f32): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.setMinSize(_.handle, min_w, min_h) == 0) return HostError.OperationFailed;
    }

    pub fn setUiScale(*_, scale_milli: u64): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.setUiScale(_.handle, scale_milli) == 0) return HostError.InvalidArgument;
    }

    pub fn uiScale(): f32 {
        if (!_.isAlive()) return 1.0;
        return bridge.uiScale(_.handle);
    }

    pub fn setGlass(*_, knobs: GlassKnobs): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.setGlass(_.handle, knobs) == 0) return HostError.OperationFailed;
    }

    pub fn toggleFullscreen(*_): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.toggleFullscreen(_.handle) == 0) return HostError.OperationFailed;
    }

    pub fn windowSize(): HostWindowSize ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        let w: u32 = 0;
        let h: u32 = 0;
        if (bridge.windowSize(_.handle, &w, &h) == 0) return HostError.OperationFailed;
        return HostWindowSize{ width: w, height: h };
    }

    pub fn displayMetrics(): HostDisplayMetrics ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        let raw: sys.CapDisplayMetrics = .{};
        if (bridge.displayMetrics(_.handle, &raw) == 0) return HostError.OperationFailed;
        return HostDisplayMetrics{
            frame: raw.frame,
            visible: raw.visible,
            safe_insets: raw.safe_insets,
            aux_top_left_w: raw.aux_top_left_w,
            aux_top_right_w: raw.aux_top_right_w,
            scale: raw.scale,
            flags: raw.flags,
        };
    }

    pub fn postEvent(*_, kind: u32, mods: u32, a: i32, b: i32): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.postEvent(_.handle, kind as u64, mods as u64, a as i64, b as i64) == 0) return HostError.OperationFailed;
    }

    /// Injects or delivers a horizontal + vertical scroll event (`dx_pt` -> `a`, `dy_pt` -> `b` in 1/16 pt).
    pub fn pushScrollEvent(*_, dx_pt: f32, dy_pt: f32, mods: u32, precise: bool): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.pushScrollEvent(_.handle, dx_pt, dy_pt, mods, precise) == 0) return HostError.OperationFailed;
    }

    /// Polls a single event from the host inbox (returns `null` when idle after `wait_ms`).
    pub fn pollEvent(*_, wait_ms: u64): HostEvent? ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        let buf: [1]sys.CapHostEvent = [.{}; 1];
        const n = bridge.poll(_.handle, wait_ms, buf[0..]);
        if (n == 0) return null;
        return HostEvent{
            kind: buf[0].kind,
            mods: buf[0].mods,
            a: buf[0].a,
            b: buf[0].b,
            t_ns: buf[0].t_ns,
        };
    }

    /// Sets Wayland `zwp_text_input_v3` / OS IME cursor rectangle.
    pub fn setImeCursor(*_, rect: ImeCursorRect): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        const c: sys.CapImeCursor = .{
            x: rect.x,
            y: rect.y,
            w: rect.w,
            h: rect.h,
            sel_start: rect.sel_start,
            sel_end: rect.sel_end,
            active: if (rect.active) 1 else 0,
            pad: 0,
        };
        if (bridge.setImeCursor(_.handle, c) == 0) return HostError.OperationFailed;
    }

    /// Drives the Wayland `text-input-v3` preedit state machine (emits `UI_EV_PREEDIT`).
    pub fn injectImePreedit(*_, text: string, cursor_begin: i32, cursor_end: i32): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.imeInjectPreedit(_.handle, text, cursor_begin, cursor_end) == 0) return HostError.OperationFailed;
    }

    /// Drives the Wayland `text-input-v3` commit state machine (emits `UI_EV_COMMIT` with `UI_COMMIT_COMPOSED`).
    pub fn injectImeCommit(*_, text: string, composed: bool): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.imeInjectCommit(_.handle, text, composed) == 0) return HostError.OperationFailed;
    }

    pub fn readImePreedit(alloc: std.mem.Allocator): HostBytes ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        let empty: [0]u8 = undefined;
        const needed = bridge.imePreedit(_.handle, empty[0..]);
        let out = OwnedBytes.init(alloc);
        if (needed > 0) {
            out.reserve(needed as usize) catch return HostError.OutOfMemory;
            const got = bridge.imePreedit(_.handle, out.buf[0..needed as usize]);
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return HostBytes{ inner: move out };
    }

    pub fn readImeCommit(alloc: std.mem.Allocator): HostBytes ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        let empty: [0]u8 = undefined;
        const needed = bridge.imeCommit(_.handle, empty[0..]);
        let out = OwnedBytes.init(alloc);
        if (needed > 0) {
            out.reserve(needed as usize) catch return HostError.OutOfMemory;
            const got = bridge.imeCommit(_.handle, out.buf[0..needed as usize]);
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return HostBytes{ inner: move out };
    }

    /// Submits a 2-layer 6-band GPU frame for rendering & compositing. Returns non-zero fence token.
    pub fn presentFrame(*_, frame: FrameSubmit): u64 ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        const token = bridge.presentFrame(
            _.handle,
            frame.quads,
            frame.tris,
            frame.icons,
            frame.runs,
            frame.text_bytes,
            frame.strokes,
            frame.images,
            frame.clips,
            frame.flags,
            frame.sidebar_w_milli
        );
        if (token == 0) return HostError.OperationFailed;
        return token;
    }

    pub fn gpuFence(token: u64): u64 {
        if (!_.isAlive()) return 0;
        return bridge.gpuFence(_.handle, token);
    }

    /// Reads back the rendered RGBA8888 framebuffer pixels into a Strict-RAII `HostReadback`.
    pub fn readbackRgba(alloc: std.mem.Allocator): HostReadback ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        let w: u32 = 0;
        let h: u32 = 0;
        let empty: [0]u8 = undefined;
        const needed = bridge.readbackRgba(_.handle, empty[0..], &w, &h);
        if (needed == 0 || w == 0 || h == 0) return HostError.ReadbackFailed;
        let out = OwnedBytes.init(alloc);
        out.reserve(needed as usize) catch return HostError.OutOfMemory;
        const written = bridge.readbackRgba(_.handle, out.buf[0..needed as usize], &w, &h);
        if (written != needed) return HostError.ReadbackFailed;
        out.len = written as usize;
        out.items = out.buf[0..out.len];
        return HostReadback{ pixels: move out, width: w, height: h };
    }

    pub fn uploadImage(*_, id: u32, rgba: []const u8, width: u32, height: u32): u32 ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        const out_id = bridge.uploadImage(_.handle, id as u64, rgba, width as u64, height as u64);
        if (out_id == 0) return HostError.InvalidArgument;
        return out_id as u32;
    }

    pub fn releaseImage(*_, id: u32): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.releaseImage(_.handle, id as u64) == 0) return HostError.InvalidArgument;
    }

    pub fn registerFont(*_, face: u32, spec: string, weight: u32): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.registerFont(_.handle, face as u64, spec, weight as u64) == 0) return HostError.OperationFailed;
    }

    /// Measures UTF-8 text via FreeType2 + HarfBuzz + Fontconfig.
    pub fn measureText(text: string, size_pt: f32, weight: u32, family: string): TextMeasureResult ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        let w_out: f32 = 0.0;
        let asc_out: f32 = 0.0;
        let desc_out: f32 = 0.0;
        let gcount: u32 = 0;
        if (bridge.measureText(_.handle, text, size_pt, weight as u64, family, &w_out, &asc_out, &desc_out, &gcount) == 0) {
            return HostError.OperationFailed;
        }
        return TextMeasureResult{
            width_pt: w_out,
            ascent_pt: asc_out,
            descent_pt: desc_out,
            glyph_count: gcount,
        };
    }

    pub fn fontMetrics(size_pt: f32, face: u32): FontMetricsResult ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        let buf: [4]f32 = [0.0; 4];
        if (bridge.fontMetrics(_.handle, size_pt, face as u64, buf[0..]) < 4) return HostError.OperationFailed;
        return FontMetricsResult{
            ascent_pt: buf[0],
            descent_pt: buf[1],
            leading_pt: buf[2],
            cap_height_pt: buf[3],
        };
    }

    /// Shapes UTF-8 text into HarfBuzz glyphs (`HostGlyphs`, auto-freed via `~init()`).
    pub fn shapeRun(alloc: std.mem.Allocator, text: string, size_pt: f32, face: u32): HostGlyphs ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        let empty: [0]ShapedGlyph = undefined;
        const needed = bridge.shapeRun(_.handle, text, size_pt, face as u64, empty[0..]);
        let out = ManagedVec<ShapedGlyph>.init(alloc);
        if (needed > 0) {
            out.reserve(needed as usize) catch return HostError.OutOfMemory;
            const got = bridge.shapeRun(_.handle, text, size_pt, face as u64, out.buf[0..needed as usize]);
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return HostGlyphs{ inner: move out };
    }

    pub fn clipboardWrite(*_, text: string): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.clipboardWrite(_.handle, text) == 0) return HostError.OperationFailed;
    }

    pub fn clipboardRead(alloc: std.mem.Allocator): HostBytes ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        let empty: [0]u8 = undefined;
        const needed = bridge.clipboardRead(_.handle, empty[0..]);
        let out = OwnedBytes.init(alloc);
        if (needed > 0) {
            out.reserve(needed as usize) catch return HostError.OutOfMemory;
            const got = bridge.clipboardRead(_.handle, out.buf[0..needed as usize]);
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return HostBytes{ inner: move out };
    }

    pub fn a11yUpdate(*_, nodes: []const A11yNode, focus_id: u64): void ! HostError {
        if (!_.isAlive()) return HostError.NotAlive;
        if (bridge.a11yUpdate(_.handle, nodes, focus_id) == 0) return HostError.OperationFailed;
    }

    pub fn close(*_) {
        _.~init();
    }

    ~init() {
        if (_.alive && _.handle != 0) {
            * = bridge.close(_.handle);
            _.handle = 0;
            _.alive = false;
        }
    }
}
