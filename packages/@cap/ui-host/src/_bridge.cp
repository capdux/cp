// Origin: Derived from _ref/blood/pkg/ui/ui_host_abi.h (MIT, anomalyco/blood, commit 302a713fa5f2)
// @cap/ui-host — Private dynamic `dlopen`/`dlsym` FFI bridge isolating all `unsafe` C-ABI calls.
// Zero heap allocations; auto-discovers `prebuilt/linux-x86_64/libcp_ui_host.so` or system loader.

import * as sys from "./_sys.cp";

const RTLD_LAZY: c_int = 1;

type FnAbiVersion = *const fn () callconv(.c) u32;
type FnCapabilities = *const fn () callconv(.c) u64;
type FnNowNs = *const fn () callconv(.c) u64;

type FnOpen = *const fn (u64, u64, ([*]const u8)?, u64, u64) callconv(.c) u64;
type FnClose = *const fn (u64) callconv(.c) u64;
type FnSetU64 = *const fn (u64, u64) callconv(.c) u64;
type FnSetBytes = *const fn (u64, ([*]const u8)?, u64) callconv(.c) u64;
type FnSetLogicalSize = *const fn (u64, u32, u32) callconv(.c) void;
type FnSetMinSize = *const fn (u64, f32, f32) callconv(.c) u64;
type FnSetCursor = *const fn (u64, u32) callconv(.c) u64;
type FnUiScale = *const fn (u64) callconv(.c) f32;
type FnSetGlass = *const fn (u64, (*const sys.CapGlassKnobs)?, u64) callconv(.c) u64;
type FnBackendKind = *const fn (u64) callconv(.c) u32;
type FnDisplayMetrics = *const fn (u64, (*sys.CapDisplayMetrics)?) callconv(.c) u64;
type FnWindowSize = *const fn (u64, (*u32)?, (*u32)?) callconv(.c) u64;

type FnPostEvent = *const fn (u64, u64, u64, i64, i64) callconv(.c) u64;
type FnPoll = *const fn (u64, u64, ([*]sys.CapHostEvent)?, u64) callconv(.c) u64;
type FnPushScroll = *const fn (u64, f32, f32, u32, u32) callconv(.c) u64;

type FnSetImeCursor = *const fn (u64, (*const sys.CapImeCursor)?) callconv(.c) u64;
type FnImeInjectPreedit = *const fn (u64, ([*]const u8)?, u64, i32, i32) callconv(.c) u64;
type FnImeInjectCommit = *const fn (u64, ([*]const u8)?, u64, u32) callconv(.c) u64;
type FnReadBytes = *const fn (u64, ([*]u8)?, u64) callconv(.c) u64;

type FnPresentFrame = *const fn (
    u64,
    ([*]const sys.CapQuadInst)?, u64,
    ([*]const sys.CapTriInst)?, u64,
    ([*]const sys.CapIconRun)?, u64,
    ([*]const sys.CapTextRun)?, u64,
    ([*]const u8)?, u64,
    ([*]const sys.CapStrokeInst)?, u64,
    ([*]const sys.CapImageInst)?, u64,
    ([*]const sys.CapClipRect)?, u64,
    u64,
    u64
) callconv(.c) u64;
type FnReadbackRgba = *const fn (u64, ([*]u8)?, u64, (*u32)?, (*u32)?) callconv(.c) u64;
type FnIsVulkanActive = *const fn (u64) callconv(.c) u32;
type FnGpuDeviceName = *const fn (u64, ([*]u8)?, u32) callconv(.c) u32;

type FnUploadImage = *const fn (u64, u64, ([*]const u8)?, u64, u64, u64) callconv(.c) u64;
type FnSetExternalSurface = *const fn (u64, u64, ([*]const u8)?, u32, u32, u32, u32) callconv(.c) u64;
type FnExternalSurfaceInfo = *const fn (u64, u64, (*u32)?, (*u32)?, (*u64)?) callconv(.c) u64;

type FnRegisterFont = *const fn (u64, u64, ([*]const u8)?, u64, u64) callconv(.c) u64;
type FnMeasureText = *const fn (
    u64,
    ([*]const u8)?, u64,
    f32, u64,
    ([*]const u8)?, u64,
    (*f32)?, (*f32)?, (*f32)?, (*u32)?
) callconv(.c) u64;
type FnFontMetrics = *const fn (u64, f32, u64, ([*]f32)?) callconv(.c) u64;
type FnShapeRun = *const fn (u64, ([*]const u8)?, u64, f32, u64, ([*]sys.CapShapedGlyph)?, u64) callconv(.c) u64;
type FnRasterizeGlyph = *const fn (
    u64, u32, f32, u64,
    ([*]u8)?, u64,
    (*u32)?, (*u32)?, (*i32)?, (*i32)?
) callconv(.c) u64;

type FnA11yUpdate = *const fn (u64, ([*]const sys.CapA11yNode)?, u64, u64) callconv(.c) u64;

struct HostApiTable {
    loaded: bool = false;
    handle: usize = 0;

    abi_version: usize = 0;
    capabilities: usize = 0;
    now_ns: usize = 0;
    open: usize = 0;
    close: usize = 0;
    set_visible: usize = 0;
    set_title: usize = 0;
    set_theme: usize = 0;
    set_window_level: usize = 0;
    set_logical_size: usize = 0;
    set_min_size: usize = 0;
    set_cursor: usize = 0;
    set_ui_scale: usize = 0;
    ui_scale: usize = 0;
    set_glass: usize = 0;
    toggle_fullscreen: usize = 0;
    backend_kind: usize = 0;
    display_metrics: usize = 0;
    window_size: usize = 0;
    post_event: usize = 0;
    poll: usize = 0;
    push_scroll_event: usize = 0;
    set_ime_cursor: usize = 0;
    ime_inject_preedit: usize = 0;
    ime_inject_commit: usize = 0;
    ime_preedit: usize = 0;
    ime_commit: usize = 0;
    present_frame: usize = 0;
    gpu_fence: usize = 0;
    readback_rgba: usize = 0;
    is_vulkan_active: usize = 0;
    gpu_device_name: usize = 0;
    upload_image: usize = 0;
    release_image: usize = 0;
    set_external_surface: usize = 0;
    clear_external_surface: usize = 0;
    external_surface_info: usize = 0;
    register_font: usize = 0;
    measure_text: usize = 0;
    font_metrics: usize = 0;
    shape_run: usize = 0;
    rasterize_glyph: usize = 0;
    clipboard_write: usize = 0;
    clipboard_read: usize = 0;
    a11y_update: usize = 0;
}

let g_api: HostApiTable = .{};

fn openCandidate(path: [*:0]const u8): usize {
    return unsafe { sys.dlopen(path, RTLD_LAZY) };
}

fn ensureLoaded(): bool {
    if (g_api.loaded) return g_api.handle != 0;
    g_api.loaded = true;

    let h: usize = 0;
    const env_opt = unsafe { sys.getenv("CAP_UI_HOST_LIB") };
    if (env_p := env_opt) {
        h = unsafe { sys.dlopen(env_p, RTLD_LAZY) };
    }
    if (h == 0) {
        const self_h = unsafe { sys.dlopen(null, RTLD_LAZY) };
        if (self_h != 0 && unsafe { sys.dlsym(self_h, "cap_ui_abi_version") } != 0) {
            h = self_h;
        }
    }
    if (h == 0) h = openCandidate("packages/@cap/ui-host/prebuilt/linux-x86_64/libcp_ui_host.so");
    if (h == 0) h = openCandidate("../packages/@cap/ui-host/prebuilt/linux-x86_64/libcp_ui_host.so");
    if (h == 0) h = openCandidate("../../packages/@cap/ui-host/prebuilt/linux-x86_64/libcp_ui_host.so");
    if (h == 0) h = openCandidate("cap_modules/@cap/ui-host/prebuilt/linux-x86_64/libcp_ui_host.so");
    if (h == 0) h = openCandidate("/data/dev/cp/packages/@cap/ui-host/prebuilt/linux-x86_64/libcp_ui_host.so");
    if (h == 0) h = openCandidate("libcp_ui_host.so");
    if (h == 0) return false;

    g_api.handle = h;
    g_api.abi_version = unsafe { sys.dlsym(h, "cap_ui_abi_version") };
    g_api.capabilities = unsafe { sys.dlsym(h, "cap_ui_capabilities") };
    g_api.now_ns = unsafe { sys.dlsym(h, "cap_ui_now_ns") };
    g_api.open = unsafe { sys.dlsym(h, "cap_ui_open") };
    g_api.close = unsafe { sys.dlsym(h, "cap_ui_close") };
    g_api.set_visible = unsafe { sys.dlsym(h, "cap_ui_set_visible") };
    g_api.set_title = unsafe { sys.dlsym(h, "cap_ui_set_title") };
    g_api.set_theme = unsafe { sys.dlsym(h, "cap_ui_set_theme") };
    g_api.set_window_level = unsafe { sys.dlsym(h, "cap_ui_set_window_level") };
    g_api.set_logical_size = unsafe { sys.dlsym(h, "cap_ui_set_logical_size") };
    g_api.set_min_size = unsafe { sys.dlsym(h, "cap_ui_set_min_size") };
    g_api.set_cursor = unsafe { sys.dlsym(h, "cap_ui_set_cursor") };
    g_api.set_ui_scale = unsafe { sys.dlsym(h, "cap_ui_set_ui_scale") };
    g_api.ui_scale = unsafe { sys.dlsym(h, "cap_ui_ui_scale") };
    g_api.set_glass = unsafe { sys.dlsym(h, "cap_ui_set_glass") };
    g_api.toggle_fullscreen = unsafe { sys.dlsym(h, "cap_ui_toggle_fullscreen") };
    g_api.backend_kind = unsafe { sys.dlsym(h, "cap_ui_backend_kind") };
    g_api.display_metrics = unsafe { sys.dlsym(h, "cap_ui_display_metrics") };
    g_api.window_size = unsafe { sys.dlsym(h, "cap_ui_window_size") };
    g_api.post_event = unsafe { sys.dlsym(h, "cap_ui_post_event") };
    g_api.poll = unsafe { sys.dlsym(h, "cap_ui_poll") };
    g_api.push_scroll_event = unsafe { sys.dlsym(h, "cap_ui_push_scroll_event") };
    g_api.set_ime_cursor = unsafe { sys.dlsym(h, "cap_ui_set_ime_cursor") };
    g_api.ime_inject_preedit = unsafe { sys.dlsym(h, "cap_ui_ime_inject_preedit") };
    g_api.ime_inject_commit = unsafe { sys.dlsym(h, "cap_ui_ime_inject_commit") };
    g_api.ime_preedit = unsafe { sys.dlsym(h, "cap_ui_ime_preedit") };
    g_api.ime_commit = unsafe { sys.dlsym(h, "cap_ui_ime_commit") };
    g_api.present_frame = unsafe { sys.dlsym(h, "cap_ui_present_frame") };
    g_api.gpu_fence = unsafe { sys.dlsym(h, "cap_ui_gpu_fence") };
    g_api.readback_rgba = unsafe { sys.dlsym(h, "cap_ui_readback_rgba") };
    g_api.is_vulkan_active = unsafe { sys.dlsym(h, "cap_ui_is_vulkan_active") };
    g_api.gpu_device_name = unsafe { sys.dlsym(h, "cap_ui_gpu_device_name") };
    g_api.upload_image = unsafe { sys.dlsym(h, "cap_ui_upload_image") };
    g_api.release_image = unsafe { sys.dlsym(h, "cap_ui_release_image") };
    g_api.set_external_surface = unsafe { sys.dlsym(h, "cap_ui_set_external_surface") };
    g_api.clear_external_surface = unsafe { sys.dlsym(h, "cap_ui_clear_external_surface") };
    g_api.external_surface_info = unsafe { sys.dlsym(h, "cap_ui_external_surface_info") };
    g_api.register_font = unsafe { sys.dlsym(h, "cap_ui_register_font") };
    g_api.measure_text = unsafe { sys.dlsym(h, "cap_ui_measure_text") };
    g_api.font_metrics = unsafe { sys.dlsym(h, "cap_ui_font_metrics") };
    g_api.shape_run = unsafe { sys.dlsym(h, "cap_ui_shape_run") };
    g_api.rasterize_glyph = unsafe { sys.dlsym(h, "cap_ui_rasterize_glyph") };
    g_api.clipboard_write = unsafe { sys.dlsym(h, "cap_ui_clipboard_write") };
    g_api.clipboard_read = unsafe { sys.dlsym(h, "cap_ui_clipboard_read") };
    g_api.a11y_update = unsafe { sys.dlsym(h, "cap_ui_a11y_update") };
    return g_api.open != 0;
}

fn optConstU8(s: []const u8): ([*]const u8)? {
    if (s.len == 0) return null;
    return s.ptr;
}

fn optMutU8(s: []u8): ([*]u8)? {
    if (s.len == 0) return null;
    return s.ptr;
}

pub fn abiVersion(): u32 {
    if (!ensureLoaded() || g_api.abi_version == 0) return 0;
    const f: FnAbiVersion = unsafe { @ptrFromInt(g_api.abi_version) };
    return unsafe { f() };
}

pub fn capabilities(): u64 {
    if (!ensureLoaded() || g_api.capabilities == 0) return 0;
    const f: FnCapabilities = unsafe { @ptrFromInt(g_api.capabilities) };
    return unsafe { f() };
}

pub fn nowNs(): u64 {
    if (!ensureLoaded() || g_api.now_ns == 0) return 0;
    const f: FnNowNs = unsafe { @ptrFromInt(g_api.now_ns) };
    return unsafe { f() };
}

pub fn open(w: u64, h: u64, title: []const u8, kind: u64): u64 {
    if (!ensureLoaded() || g_api.open == 0) return 0;
    const f: FnOpen = unsafe { @ptrFromInt(g_api.open) };
    return unsafe { f(w, h, optConstU8(title), title.len as u64, kind) };
}

pub fn close(host: u64): u64 {
    if (!ensureLoaded() || g_api.close == 0) return 0;
    const f: FnClose = unsafe { @ptrFromInt(g_api.close) };
    return unsafe { f(host) };
}

pub fn setVisible(host: u64, visible: bool): u64 {
    if (!ensureLoaded() || g_api.set_visible == 0) return 0;
    const f: FnSetU64 = unsafe { @ptrFromInt(g_api.set_visible) };
    return unsafe { f(host, if (visible) 1 else 0) };
}

pub fn setTitle(host: u64, title: []const u8): u64 {
    if (!ensureLoaded() || g_api.set_title == 0) return 0;
    const f: FnSetBytes = unsafe { @ptrFromInt(g_api.set_title) };
    return unsafe { f(host, optConstU8(title), title.len as u64) };
}

pub fn setTheme(host: u64, light: bool): u64 {
    if (!ensureLoaded() || g_api.set_theme == 0) return 0;
    const f: FnSetU64 = unsafe { @ptrFromInt(g_api.set_theme) };
    return unsafe { f(host, if (light) 1 else 0) };
}

pub fn setWindowLevel(host: u64, level: u64): u64 {
    if (!ensureLoaded() || g_api.set_window_level == 0) return 0;
    const f: FnSetU64 = unsafe { @ptrFromInt(g_api.set_window_level) };
    return unsafe { f(host, level) };
}

pub fn setLogicalSize(host: u64, w_pt: u32, h_pt: u32) {
    if (!ensureLoaded() || g_api.set_logical_size == 0) return;
    const f: FnSetLogicalSize = unsafe { @ptrFromInt(g_api.set_logical_size) };
    unsafe { f(host, w_pt, h_pt); }
}

pub fn setMinSize(host: u64, min_w: f32, min_h: f32): u64 {
    if (!ensureLoaded() || g_api.set_min_size == 0) return 0;
    const f: FnSetMinSize = unsafe { @ptrFromInt(g_api.set_min_size) };
    return unsafe { f(host, min_w, min_h) };
}

pub fn setCursor(host: u64, kind: u32): u64 {
    if (!ensureLoaded() || g_api.set_cursor == 0) return 0;
    const f: FnSetCursor = unsafe { @ptrFromInt(g_api.set_cursor) };
    return unsafe { f(host, kind) };
}

pub fn setUiScale(host: u64, scale_milli: u64): u64 {
    if (!ensureLoaded() || g_api.set_ui_scale == 0) return 0;
    const f: FnSetU64 = unsafe { @ptrFromInt(g_api.set_ui_scale) };
    return unsafe { f(host, scale_milli) };
}

pub fn uiScale(host: u64): f32 {
    if (!ensureLoaded() || g_api.ui_scale == 0) return 1.0;
    const f: FnUiScale = unsafe { @ptrFromInt(g_api.ui_scale) };
    return unsafe { f(host) };
}

pub fn setGlass(host: u64, knobs: sys.CapGlassKnobs): u64 {
    if (!ensureLoaded() || g_api.set_glass == 0) return 0;
    const f: FnSetGlass = unsafe { @ptrFromInt(g_api.set_glass) };
    return unsafe { f(host, &knobs, 1) };
}

pub fn toggleFullscreen(host: u64): u64 {
    if (!ensureLoaded() || g_api.toggle_fullscreen == 0) return 0;
    const f: FnClose = unsafe { @ptrFromInt(g_api.toggle_fullscreen) };
    return unsafe { f(host) };
}

pub fn backendKind(host: u64): u32 {
    if (!ensureLoaded() || g_api.backend_kind == 0) return 0;
    const f: FnBackendKind = unsafe { @ptrFromInt(g_api.backend_kind) };
    return unsafe { f(host) };
}

pub fn displayMetrics(host: u64, out: *sys.CapDisplayMetrics): u64 {
    if (!ensureLoaded() || g_api.display_metrics == 0) return 0;
    const f: FnDisplayMetrics = unsafe { @ptrFromInt(g_api.display_metrics) };
    return unsafe { f(host, out) };
}

pub fn windowSize(host: u64, out_w: *u32, out_h: *u32): u64 {
    if (!ensureLoaded() || g_api.window_size == 0) return 0;
    const f: FnWindowSize = unsafe { @ptrFromInt(g_api.window_size) };
    return unsafe { f(host, out_w, out_h) };
}

pub fn postEvent(host: u64, kind: u64, mods: u64, a: i64, b: i64): u64 {
    if (!ensureLoaded() || g_api.post_event == 0) return 0;
    const f: FnPostEvent = unsafe { @ptrFromInt(g_api.post_event) };
    return unsafe { f(host, kind, mods, a, b) };
}

pub fn pushScrollEvent(host: u64, dx_pt: f32, dy_pt: f32, mods: u32, precise: bool): u64 {
    if (!ensureLoaded() || g_api.push_scroll_event == 0) return 0;
    const f: FnPushScroll = unsafe { @ptrFromInt(g_api.push_scroll_event) };
    return unsafe { f(host, dx_pt, dy_pt, mods, if (precise) 1 else 0) };
}

pub fn poll(host: u64, wait_ms: u64, events: []sys.CapHostEvent): u64 {
    if (!ensureLoaded() || g_api.poll == 0) return 0;
    let ptr: ([*]sys.CapHostEvent)? = if (events.len == 0) null else events.ptr;
    const f: FnPoll = unsafe { @ptrFromInt(g_api.poll) };
    return unsafe { f(host, wait_ms, ptr, events.len as u64) };
}

pub fn setImeCursor(host: u64, cursor: sys.CapImeCursor): u64 {
    if (!ensureLoaded() || g_api.set_ime_cursor == 0) return 0;
    const f: FnSetImeCursor = unsafe { @ptrFromInt(g_api.set_ime_cursor) };
    return unsafe { f(host, &cursor) };
}

pub fn imeInjectPreedit(host: u64, text: []const u8, cursor_begin: i32, cursor_end: i32): u64 {
    if (!ensureLoaded() || g_api.ime_inject_preedit == 0) return 0;
    const f: FnImeInjectPreedit = unsafe { @ptrFromInt(g_api.ime_inject_preedit) };
    return unsafe { f(host, optConstU8(text), text.len as u64, cursor_begin, cursor_end) };
}

pub fn imeInjectCommit(host: u64, text: []const u8, composed: bool): u64 {
    if (!ensureLoaded() || g_api.ime_inject_commit == 0) return 0;
    const f: FnImeInjectCommit = unsafe { @ptrFromInt(g_api.ime_inject_commit) };
    return unsafe { f(host, optConstU8(text), text.len as u64, if (composed) 1 else 0) };
}

pub fn imePreedit(host: u64, out_buf: []u8): u64 {
    if (!ensureLoaded() || g_api.ime_preedit == 0) return 0;
    const f: FnReadBytes = unsafe { @ptrFromInt(g_api.ime_preedit) };
    return unsafe { f(host, optMutU8(out_buf), out_buf.len as u64) };
}

pub fn imeCommit(host: u64, out_buf: []u8): u64 {
    if (!ensureLoaded() || g_api.ime_commit == 0) return 0;
    const f: FnReadBytes = unsafe { @ptrFromInt(g_api.ime_commit) };
    return unsafe { f(host, optMutU8(out_buf), out_buf.len as u64) };
}

pub fn presentFrame(
    host: u64,
    quads: []const sys.CapQuadInst,
    tris: []const sys.CapTriInst,
    icons: []const sys.CapIconRun,
    runs: []const sys.CapTextRun,
    text_bytes: []const u8,
    strokes: []const sys.CapStrokeInst,
    images: []const sys.CapImageInst,
    clips: []const sys.CapClipRect,
    flags: u64,
    sidebar_w_milli: u64
): u64 {
    if (!ensureLoaded() || g_api.present_frame == 0) return 0;
    let qp: ([*]const sys.CapQuadInst)? = if (quads.len == 0) null else quads.ptr;
    let tp: ([*]const sys.CapTriInst)? = if (tris.len == 0) null else tris.ptr;
    let icp: ([*]const sys.CapIconRun)? = if (icons.len == 0) null else icons.ptr;
    let rp: ([*]const sys.CapTextRun)? = if (runs.len == 0) null else runs.ptr;
    let sp: ([*]const sys.CapStrokeInst)? = if (strokes.len == 0) null else strokes.ptr;
    let imp: ([*]const sys.CapImageInst)? = if (images.len == 0) null else images.ptr;
    let cp: ([*]const sys.CapClipRect)? = if (clips.len == 0) null else clips.ptr;
    const f: FnPresentFrame = unsafe { @ptrFromInt(g_api.present_frame) };
    return unsafe {
        f(
            host,
            qp, quads.len as u64,
            tp, tris.len as u64,
            icp, icons.len as u64,
            rp, runs.len as u64,
            optConstU8(text_bytes), text_bytes.len as u64,
            sp, strokes.len as u64,
            imp, images.len as u64,
            cp, clips.len as u64,
            flags,
            sidebar_w_milli
        )
    };
}

pub fn gpuFence(host: u64, token: u64): u64 {
    if (!ensureLoaded() || g_api.gpu_fence == 0) return 0;
    const f: FnSetU64 = unsafe { @ptrFromInt(g_api.gpu_fence) };
    return unsafe { f(host, token) };
}

pub fn readbackRgba(host: u64, dst: []u8, out_w: *u32, out_h: *u32): u64 {
    if (!ensureLoaded() || g_api.readback_rgba == 0) return 0;
    const f: FnReadbackRgba = unsafe { @ptrFromInt(g_api.readback_rgba) };
    return unsafe { f(host, optMutU8(dst), dst.len as u64, out_w, out_h) };
}

pub fn isVulkanActive(host: u64): bool {
    if (!ensureLoaded() || g_api.is_vulkan_active == 0) return false;
    const f: FnIsVulkanActive = unsafe { @ptrFromInt(g_api.is_vulkan_active) };
    return unsafe { f(host) } != 0;
}

pub fn gpuDeviceName(host: u64, out_buf: []u8): u32 {
    if (!ensureLoaded() || g_api.gpu_device_name == 0) return 0;
    const f: FnGpuDeviceName = unsafe { @ptrFromInt(g_api.gpu_device_name) };
    return unsafe { f(host, optMutU8(out_buf), out_buf.len as u32) };
}

pub fn uploadImage(host: u64, id: u64, rgba: []const u8, w: u64, h: u64): u64 {
    if (!ensureLoaded() || g_api.upload_image == 0) return 0;
    const f: FnUploadImage = unsafe { @ptrFromInt(g_api.upload_image) };
    return unsafe { f(host, id, optConstU8(rgba), rgba.len as u64, w, h) };
}

pub fn releaseImage(host: u64, id: u64): u64 {
    if (!ensureLoaded() || g_api.release_image == 0) return 0;
    const f: FnSetU64 = unsafe { @ptrFromInt(g_api.release_image) };
    return unsafe { f(host, id) };
}

pub fn setExternalSurface(host: u64, slot: u64, rgba: []const u8, w: u32, h: u32, stride: u32, order: u32): u64 {
    if (!ensureLoaded() || g_api.set_external_surface == 0) return 0;
    const f: FnSetExternalSurface = unsafe { @ptrFromInt(g_api.set_external_surface) };
    return unsafe { f(host, slot, optConstU8(rgba), w, h, stride, order) };
}

pub fn clearExternalSurface(host: u64, slot: u64): u64 {
    if (!ensureLoaded() || g_api.clear_external_surface == 0) return 0;
    const f: FnSetU64 = unsafe { @ptrFromInt(g_api.clear_external_surface) };
    return unsafe { f(host, slot) };
}

pub fn externalSurfaceInfo(host: u64, slot: u64, out_w: *u32, out_h: *u32, out_gen: *u64): u64 {
    if (!ensureLoaded() || g_api.external_surface_info == 0) return 0;
    const f: FnExternalSurfaceInfo = unsafe { @ptrFromInt(g_api.external_surface_info) };
    return unsafe { f(host, slot, out_w, out_h, out_gen) };
}

pub fn registerFont(host: u64, face: u64, spec: []const u8, weight: u64): u64 {
    if (!ensureLoaded() || g_api.register_font == 0) return 0;
    const f: FnRegisterFont = unsafe { @ptrFromInt(g_api.register_font) };
    return unsafe { f(host, face, optConstU8(spec), spec.len as u64, weight) };
}

pub fn measureText(
    host: u64,
    text: []const u8,
    size_pt: f32,
    weight: u64,
    family: []const u8,
    out_w: *f32,
    out_ascent: *f32,
    out_descent: *f32,
    out_glyph_count: *u32
): u64 {
    if (!ensureLoaded() || g_api.measure_text == 0) return 0;
    const f: FnMeasureText = unsafe { @ptrFromInt(g_api.measure_text) };
    return unsafe {
        f(
            host,
            optConstU8(text), text.len as u64,
            size_pt, weight,
            optConstU8(family), family.len as u64,
            out_w, out_ascent, out_descent, out_glyph_count
        )
    };
}

pub fn fontMetrics(host: u64, size_pt: f32, face: u64, out4: []f32): u64 {
    if (!ensureLoaded() || g_api.font_metrics == 0) return 0;
    let ptr: ([*]f32)? = if (out4.len < 4) null else out4.ptr;
    const f: FnFontMetrics = unsafe { @ptrFromInt(g_api.font_metrics) };
    return unsafe { f(host, size_pt, face, ptr) };
}

pub fn shapeRun(host: u64, text: []const u8, size_pt: f32, face: u64, out_glyphs: []sys.CapShapedGlyph): u64 {
    if (!ensureLoaded() || g_api.shape_run == 0) return 0;
    let ptr: ([*]sys.CapShapedGlyph)? = if (out_glyphs.len == 0) null else out_glyphs.ptr;
    const f: FnShapeRun = unsafe { @ptrFromInt(g_api.shape_run) };
    return unsafe { f(host, optConstU8(text), text.len as u64, size_pt, face, ptr, out_glyphs.len as u64) };
}

pub fn rasterizeGlyph(
    host: u64,
    gid: u32,
    size_pt: f32,
    face: u64,
    dst: []u8,
    out_w: *u32,
    out_h: *u32,
    out_bx: *i32,
    out_by: *i32
): u64 {
    if (!ensureLoaded() || g_api.rasterize_glyph == 0) return 0;
    const f: FnRasterizeGlyph = unsafe { @ptrFromInt(g_api.rasterize_glyph) };
    return unsafe { f(host, gid, size_pt, face, optMutU8(dst), dst.len as u64, out_w, out_h, out_bx, out_by) };
}

pub fn clipboardWrite(host: u64, text: []const u8): u64 {
    if (!ensureLoaded() || g_api.clipboard_write == 0) return 0;
    const f: FnSetBytes = unsafe { @ptrFromInt(g_api.clipboard_write) };
    return unsafe { f(host, optConstU8(text), text.len as u64) };
}

pub fn clipboardRead(host: u64, out_buf: []u8): u64 {
    if (!ensureLoaded() || g_api.clipboard_read == 0) return 0;
    const f: FnReadBytes = unsafe { @ptrFromInt(g_api.clipboard_read) };
    return unsafe { f(host, optMutU8(out_buf), out_buf.len as u64) };
}

pub fn a11yUpdate(host: u64, nodes: []const sys.CapA11yNode, focus_id: u64): u64 {
    if (!ensureLoaded() || g_api.a11y_update == 0) return 0;
    let ptr: ([*]const sys.CapA11yNode)? = if (nodes.len == 0) null else nodes.ptr;
    const f: FnA11yUpdate = unsafe { @ptrFromInt(g_api.a11y_update) };
    return unsafe { f(host, ptr, nodes.len as u64, focus_id) };
}
