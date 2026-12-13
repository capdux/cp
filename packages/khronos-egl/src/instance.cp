// khronos_egl::instance — Complete EGL 1.0 - 1.5 Instance state machine & API methods
const std = @import("std");
import {
    BACK_BUFFER,
    BUFFER_DESTROYED,
    CLIENT_APIS,
    CONDITION_SATISFIED,
    CONFIG_ID,
    CONTEXT_CLIENT_TYPE,
    CONTEXT_CLIENT_VERSION,
    DRAW,
    EXTENSIONS,
    HEIGHT,
    NONE,
    OPENGL_ES_API,
    READ,
    RENDER_BUFFER,
    SIGNALED,
    SUCCESS,
    SWAP_BEHAVIOR,
    SYNC_CONDITION,
    SYNC_FENCE,
    SYNC_PRIOR_COMMANDS_COMPLETE,
    SYNC_STATUS,
    SYNC_TYPE,
    UNSIGNALED,
    VENDOR,
    VERSION,
    WIDTH,
} from "./constants.cp";
import { ConfigRecord, selectAndSortConfigs } from "./config.cp";
import { DEFAULT_EXTENSIONS_STRING } from "./extensions.cp";
import { ClientApi, Config, Context, Display, EglError, Image, Surface, Sync, Version, errorToCode } from "./types.cp";

/// Surface kind tracked inside `Instance`.
pub const SurfaceKind = enum {
    Window,
    Pbuffer,
    Pixmap,
};

/// Internal surface record.
pub struct SurfaceRecord {
    pub handle: Surface,
    pub display: Display,
    pub config: Config,
    pub kind: SurfaceKind,
    pub width: i32,
    pub height: i32,
    pub render_buffer: i32 = BACK_BUFFER,
    pub swap_behavior: i32 = BUFFER_DESTROYED,
    pub swap_count: u64 = 0,
    pub destroyed: bool = false,
}

/// Internal rendering context record.
pub struct ContextRecord {
    pub handle: Context,
    pub display: Display,
    pub config: Config,
    pub api: ClientApi,
    pub client_version: i32 = 2,
    pub share_context: Context?,
    pub destroyed: bool = false,
}

/// Internal EGL 1.5 Sync object record.
pub struct SyncRecord {
    pub handle: Sync,
    pub display: Display,
    pub sync_type: u32,
    pub status: i32,
    pub condition: i32,
    pub destroyed: bool = false,
}

/// Internal EGL 1.5 Image object record.
pub struct ImageRecord {
    pub handle: Image,
    pub display: Display,
    pub target: u32,
    pub width: i32,
    pub height: i32,
    pub destroyed: bool = false,
}

/// Internal Display record.
pub struct DisplayRecord {
    pub handle: Display,
    pub native_display: usize,
    pub platform: u32,
    pub initialized: bool,
    pub swap_interval: i32,
    pub version: Version,
}

/// Complete EGL 1.0 - 1.5 `Instance` (`khronos_egl::Instance`).
pub struct Instance {
    pub displays: std.ArrayList(DisplayRecord),
    pub configs: std.ArrayList(ConfigRecord),
    pub surfaces: std.ArrayList(SurfaceRecord),
    pub contexts: std.ArrayList(ContextRecord),
    pub syncs: std.ArrayList(SyncRecord),
    pub images: std.ArrayList(ImageRecord),
    pub bound_api: ClientApi,
    pub current_display: Display?,
    pub current_draw: Surface?,
    pub current_read: Surface?,
    pub current_context: Context?,
    pub last_error: i32,
    pub next_handle: usize,

    pub static fn init(allocator: std.mem.Allocator): !Instance {
        let configs: std.ArrayList(ConfigRecord) = .empty;
        errdefer configs.deinit(allocator);
        try configs.append(allocator, ConfigRecord.rgba8888Depth24Stencil8(1));
        try configs.append(allocator, ConfigRecord.rgba8888Msaa4x(2));
        try configs.append(allocator, ConfigRecord.rgb565NoDepth(3));

        return .{
            .displays = .empty,
            .configs = configs,
            .surfaces = .empty,
            .contexts = .empty,
            .syncs = .empty,
            .images = .empty,
            .bound_api = .OpenGLES,
            .current_display = null,
            .current_draw = null,
            .current_read = null,
            .current_context = null,
            .last_error = SUCCESS,
            .next_handle = 0x100,
        };
    }

    fn allocHandle(*_): usize {
        const h = _.next_handle;
        _.next_handle += 1;
        return h;
    }

    fn fail(*_, err: EglError): EglError {
        _.last_error = errorToCode(err);
        return err;
    }

    fn findDisplayIdx(dpy: Display): usize? {
        let i: usize = 0;
        while (i < _.displays.items.len) : (i += 1) {
            if (_.displays.items[i].handle.eql(dpy)) return i;
        }
        return null;
    }

    fn requireInitializedDisplay(*_, dpy: Display): !usize {
        const idx = _.findDisplayIdx(dpy) orelse return _.fail(EglError.BadDisplay);
        if (!_.displays.items[idx].initialized) return _.fail(EglError.NotInitialized);
        return idx;
    }

    fn findConfigRec(cfg: Config): ConfigRecord? {
        for (c of _.configs.items) {
            if (c.handle().eql(cfg)) return c;
        }
        return null;
    }

    fn findSurfaceIdx(surf: Surface): usize? {
        let i: usize = 0;
        while (i < _.surfaces.items.len) : (i += 1) {
            if (_.surfaces.items[i].handle.eql(surf) and !_.surfaces.items[i].destroyed) return i;
        }
        return null;
    }

    fn findContextIdx(ctx: Context): usize? {
        let i: usize = 0;
        while (i < _.contexts.items.len) : (i += 1) {
            if (_.contexts.items[i].handle.eql(ctx) and !_.contexts.items[i].destroyed) return i;
        }
        return null;
    }

    /// `eglGetError` — return and clear the last EGL error code.
    pub fn getError(*_): i32 {
        const code = _.last_error;
        _.last_error = SUCCESS;
        return code;
    }

    /// `eglGetDisplay` — obtain an EGL display connection for `native_display`.
    pub fn getDisplay(*_, allocator: std.mem.Allocator, native_display: usize): !Display {
        for (d of _.displays.items) {
            if (d.native_display == native_display and d.platform == 0) {
                _.last_error = SUCCESS;
                return d.handle;
            }
        }
        const h = Display.fromRaw(_.allocHandle());
        try _.displays.append(allocator, .{
            .handle = h,
            .native_display = native_display,
            .platform = 0,
            .initialized = false,
            .swap_interval = 1,
            .version = .V1_5,
        });
        _.last_error = SUCCESS;
        return h;
    }

    /// `eglGetPlatformDisplay` (EGL 1.5) — obtain a platform-specific display connection.
    pub fn getPlatformDisplay(*_, allocator: std.mem.Allocator, platform: u32, native_display: usize): !Display {
        if (platform == 0) return _.fail(EglError.BadParameter);
        for (d of _.displays.items) {
            if (d.native_display == native_display and d.platform == platform) {
                _.last_error = SUCCESS;
                return d.handle;
            }
        }
        const h = Display.fromRaw(_.allocHandle());
        try _.displays.append(allocator, .{
            .handle = h,
            .native_display = native_display,
            .platform = platform,
            .initialized = false,
            .swap_interval = 1,
            .version = .V1_5,
        });
        _.last_error = SUCCESS;
        return h;
    }

    /// `eglInitialize` — initialize a display connection and return `(major, minor)`.
    pub fn initialize(*_, dpy: Display): !Version {
        const idx = _.findDisplayIdx(dpy) orelse return _.fail(EglError.BadDisplay);
        _.displays.items[idx].initialized = true;
        _.last_error = SUCCESS;
        return _.displays.items[idx].version;
    }

    /// `eglTerminate` — terminate a display connection and mark associated resources destroyed.
    pub fn terminate(*_, dpy: Display): !void {
        const idx = _.findDisplayIdx(dpy) orelse return _.fail(EglError.BadDisplay);
        _.displays.items[idx].initialized = false;
        if (cd := _.current_display) {
            if (cd.eql(dpy)) {
                _.current_display = null;
                _.current_draw = null;
                _.current_read = null;
                _.current_context = null;
            }
        }
        _.last_error = SUCCESS;
    }

    /// `eglQueryString` — query vendor, version, extensions, or client APIs string.
    pub fn queryString(*_, dpy: Display?, name: i32): ![]const u8 {
        if (d := dpy) {
            * = try _.requireInitializedDisplay(d);
        } else {
            if (name != EXTENSIONS and name != VERSION) return _.fail(EglError.BadDisplay);
        }
        _.last_error = SUCCESS;
        return switch (name) {
            VENDOR => "CP Khronos EGL",
            VERSION => "1.5 CP-EGL",
            EXTENSIONS => DEFAULT_EXTENSIONS_STRING,
            CLIENT_APIS => "OpenGL_ES OpenGL OpenVG",
            else => _.fail(EglError.BadParameter),
        };
    }

    /// `eglGetConfigs` — return all available framebuffer configs for `dpy`.
    pub fn getConfigs(*_, allocator: std.mem.Allocator, dpy: Display): ![]Config {
        * = try _.requireInitializedDisplay(dpy);
        let out = try allocator.alloc(Config, _.configs.items.len);
        let i: usize = 0;
        while (i < _.configs.items.len) : (i += 1) {
            out[i] = _.configs.items[i].handle();
        }
        _.last_error = SUCCESS;
        return out;
    }

    /// `eglChooseConfig` — filter and sort framebuffer configs matching `attrib_list`.
    pub fn chooseConfig(*_, allocator: std.mem.Allocator, dpy: Display, attrib_list: []const i32): ![]Config {
        * = try _.requireInitializedDisplay(dpy);
        const res = selectAndSortConfigs(allocator, _.configs.items, attrib_list) catch return _.fail(EglError.BadAttribute);
        _.last_error = SUCCESS;
        return res;
    }

    /// `eglGetConfigAttrib` — query a single attribute on `config`.
    pub fn getConfigAttrib(*_, dpy: Display, config: Config, attrib: i32): !i32 {
        * = try _.requireInitializedDisplay(dpy);
        const rec = _.findConfigRec(config) orelse return _.fail(EglError.BadConfig);
        const val = rec.getAttrib(attrib) catch return _.fail(EglError.BadAttribute);
        _.last_error = SUCCESS;
        return val;
    }

    /// `eglBindAPI` — set the current rendering API for the calling thread.
    pub fn bindApi(*_, api: ClientApi): !void {
        _.bound_api = api;
        _.last_error = SUCCESS;
    }

    /// `eglQueryAPI` — query the currently bound rendering API.
    pub fn queryApi(): ClientApi {
        return _.bound_api;
    }

    /// `eglCreateWindowSurface` — create an on-screen window surface.
    pub fn createWindowSurface(*_, allocator: std.mem.Allocator, dpy: Display, config: Config, width: i32, height: i32): !Surface {
        * = try _.requireInitializedDisplay(dpy);
        if (_.findConfigRec(config) == null) return _.fail(EglError.BadConfig);
        if (width <= 0 or height <= 0) return _.fail(EglError.BadParameter);
        const h = Surface.fromRaw(_.allocHandle());
        try _.surfaces.append(allocator, .{
            .handle = h,
            .display = dpy,
            .config = config,
            .kind = .Window,
            .width = width,
            .height = height,
        });
        _.last_error = SUCCESS;
        return h;
    }

    /// `eglCreatePbufferSurface` — create an off-screen pixel buffer surface.
    pub fn createPbufferSurface(*_, allocator: std.mem.Allocator, dpy: Display, config: Config, attrib_list: []const i32): !Surface {
        * = try _.requireInitializedDisplay(dpy);
        if (_.findConfigRec(config) == null) return _.fail(EglError.BadConfig);
        let w: i32 = 0;
        let h_px: i32 = 0;
        let i: usize = 0;
        while (i < attrib_list.len and attrib_list[i] != NONE) {
            if (i + 1 >= attrib_list.len) return _.fail(EglError.BadAttribute);
            if (attrib_list[i] == WIDTH) w = attrib_list[i + 1]
            else if (attrib_list[i] == HEIGHT) h_px = attrib_list[i + 1];
            i += 2;
        }
        if (w < 0 or h_px < 0) return _.fail(EglError.BadParameter);
        const sh = Surface.fromRaw(_.allocHandle());
        try _.surfaces.append(allocator, .{
            .handle = sh,
            .display = dpy,
            .config = config,
            .kind = .Pbuffer,
            .width = w,
            .height = h_px,
        });
        _.last_error = SUCCESS;
        return sh;
    }

    /// `eglDestroySurface` — mark a surface destroyed.
    pub fn destroySurface(*_, dpy: Display, surface: Surface): !void {
        * = try _.requireInitializedDisplay(dpy);
        const idx = _.findSurfaceIdx(surface) orelse return _.fail(EglError.BadSurface);
        _.surfaces.items[idx].destroyed = true;
        _.last_error = SUCCESS;
    }

    /// `eglQuerySurface` — query surface dimensions or attributes.
    pub fn querySurface(*_, dpy: Display, surface: Surface, attrib: i32): !i32 {
        * = try _.requireInitializedDisplay(dpy);
        const idx = _.findSurfaceIdx(surface) orelse return _.fail(EglError.BadSurface);
        const s = _.surfaces.items[idx];
        _.last_error = SUCCESS;
        return switch (attrib) {
            WIDTH => s.width,
            HEIGHT => s.height,
            CONFIG_ID => @intCast(s.config.raw),
            RENDER_BUFFER => s.render_buffer,
            SWAP_BEHAVIOR => s.swap_behavior,
            else => _.fail(EglError.BadAttribute),
        };
    }

    /// `eglCreateContext` — create a new rendering context for the currently bound API.
    pub fn createContext(*_, allocator: std.mem.Allocator, dpy: Display, config: Config, share_context: Context?, attrib_list: []const i32): !Context {
        * = try _.requireInitializedDisplay(dpy);
        if (_.findConfigRec(config) == null) return _.fail(EglError.BadConfig);
        let ver: i32 = 1;
        let i: usize = 0;
        while (i < attrib_list.len and attrib_list[i] != NONE) {
            if (i + 1 >= attrib_list.len) return _.fail(EglError.BadAttribute);
            if (attrib_list[i] == CONTEXT_CLIENT_VERSION) ver = attrib_list[i + 1];
            i += 2;
        }
        const ch = Context.fromRaw(_.allocHandle());
        try _.contexts.append(allocator, .{
            .handle = ch,
            .display = dpy,
            .config = config,
            .api = _.bound_api,
            .client_version = ver,
            .share_context = share_context,
        });
        _.last_error = SUCCESS;
        return ch;
    }

    /// `eglDestroyContext` — destroy a rendering context.
    pub fn destroyContext(*_, dpy: Display, ctx: Context): !void {
        * = try _.requireInitializedDisplay(dpy);
        const idx = _.findContextIdx(ctx) orelse return _.fail(EglError.BadContext);
        _.contexts.items[idx].destroyed = true;
        _.last_error = SUCCESS;
    }

    /// `eglMakeCurrent` — bind a context and draw/read surfaces to the current thread.
    pub fn makeCurrent(*_, dpy: Display, draw: Surface?, read: Surface?, ctx: Context?): !void {
        * = try _.requireInitializedDisplay(dpy);
        if (c := ctx) {
            if (_.findContextIdx(c) == null) return _.fail(EglError.BadContext);
        }
        if (ds := draw) {
            if (_.findSurfaceIdx(ds) == null) return _.fail(EglError.BadSurface);
        }
        if (rs := read) {
            if (_.findSurfaceIdx(rs) == null) return _.fail(EglError.BadSurface);
        }
        _.current_display = if (ctx != null) dpy else null;
        _.current_draw = draw;
        _.current_read = read;
        _.current_context = ctx;
        _.last_error = SUCCESS;
    }

    pub fn getCurrentContext(): Context? {
        return _.current_context;
    }

    pub fn getCurrentDisplay(): Display? {
        return _.current_display;
    }

    pub fn getCurrentSurface(readdraw: i32): Surface? {
        if (readdraw == DRAW) return _.current_draw;
        if (readdraw == READ) return _.current_read;
        return null;
    }

    /// `eglQueryContext` — query context attributes (`EGL_CONFIG_ID`, `EGL_CONTEXT_CLIENT_TYPE`, `EGL_CONTEXT_CLIENT_VERSION`).
    pub fn queryContext(*_, dpy: Display, ctx: Context, attrib: i32): !i32 {
        * = try _.requireInitializedDisplay(dpy);
        const idx = _.findContextIdx(ctx) orelse return _.fail(EglError.BadContext);
        const rec = _.contexts.items[idx];
        _.last_error = SUCCESS;
        return switch (attrib) {
            CONFIG_ID => @intCast(rec.config.raw),
            CONTEXT_CLIENT_TYPE => @intCast(@intFromEnum(rec.api)),
            CONTEXT_CLIENT_VERSION => rec.client_version,
            else => _.fail(EglError.BadAttribute),
        };
    }

    /// `eglSwapInterval` — set minimum number of video frame periods per buffer swap.
    pub fn swapInterval(*_, dpy: Display, interval: i32): !void {
        const idx = try _.requireInitializedDisplay(dpy);
        _.displays.items[idx].swap_interval = if (interval < 0) 0 else interval;
        _.last_error = SUCCESS;
    }

    /// `eglSwapBuffers` — post surface color buffer to the native window.
    pub fn swapBuffers(*_, dpy: Display, surface: Surface): !u64 {
        * = try _.requireInitializedDisplay(dpy);
        const idx = _.findSurfaceIdx(surface) orelse return _.fail(EglError.BadSurface);
        _.surfaces.items[idx].swap_count += 1;
        _.last_error = SUCCESS;
        return _.surfaces.items[idx].swap_count;
    }

    /// `eglCreateSync` (EGL 1.5) — create a fence sync object.
    pub fn createSync(*_, allocator: std.mem.Allocator, dpy: Display, sync_type: u32): !Sync {
        * = try _.requireInitializedDisplay(dpy);
        if (sync_type != SYNC_FENCE) return _.fail(EglError.BadAttribute);
        const sh = Sync.fromRaw(_.allocHandle());
        try _.syncs.append(allocator, .{
            .handle = sh,
            .display = dpy,
            .sync_type = sync_type,
            .status = SIGNALED,
            .condition = SYNC_PRIOR_COMMANDS_COMPLETE,
        });
        _.last_error = SUCCESS;
        return sh;
    }

    /// `eglClientWaitSync` (EGL 1.5) — wait for a sync object to become signaled.
    pub fn clientWaitSync(*_, dpy: Display, sync: Sync, flags: i32, timeout: u64): !i32 {
        * = try _.requireInitializedDisplay(dpy);
        * = flags;
        * = timeout;
        for (s of _.syncs.items) {
            if (s.handle.raw == sync.raw and !s.destroyed) {
                _.last_error = SUCCESS;
                return CONDITION_SATISFIED;
            }
        }
        return _.fail(EglError.BadParameter);
    }

    /// `eglDestroySync` (EGL 1.5).
    pub fn destroySync(*_, dpy: Display, sync: Sync): !void {
        * = try _.requireInitializedDisplay(dpy);
        let i: usize = 0;
        while (i < _.syncs.items.len) : (i += 1) {
            if (_.syncs.items[i].handle.raw == sync.raw and !_.syncs.items[i].destroyed) {
                _.syncs.items[i].destroyed = true;
                _.last_error = SUCCESS;
                return;
            }
        }
        return _.fail(EglError.BadParameter);
    }

    /// `eglCreateImage` (EGL 1.5).
    pub fn createImage(*_, allocator: std.mem.Allocator, dpy: Display, target: u32, width: i32, height: i32): !Image {
        * = try _.requireInitializedDisplay(dpy);
        if (width <= 0 or height <= 0) return _.fail(EglError.BadParameter);
        const ih = Image.fromRaw(_.allocHandle());
        try _.images.append(allocator, .{
            .handle = ih,
            .display = dpy,
            .target = target,
            .width = width,
            .height = height,
        });
        _.last_error = SUCCESS;
        return ih;
    }

    /// `eglDestroyImage` (EGL 1.5).
    pub fn destroyImage(*_, dpy: Display, img: Image): !void {
        * = try _.requireInitializedDisplay(dpy);
        let i: usize = 0;
        while (i < _.images.items.len) : (i += 1) {
            if (_.images.items[i].handle.raw == img.raw and !_.images.items[i].destroyed) {
                _.images.items[i].destroyed = true;
                _.last_error = SUCCESS;
                return;
            }
        }
        return _.fail(EglError.BadParameter);
    }

    /// `eglReleaseThread` — release per-thread EGL state.
    pub fn releaseThread(*_) {
        _.current_display = null;
        _.current_draw = null;
        _.current_read = null;
        _.current_context = null;
        _.bound_api = .OpenGLES;
        _.last_error = SUCCESS;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.displays.deinit(allocator);
        _.configs.deinit(allocator);
        _.surfaces.deinit(allocator);
        _.contexts.deinit(allocator);
        _.syncs.deinit(allocator);
        _.images.deinit(allocator);
    }
}
