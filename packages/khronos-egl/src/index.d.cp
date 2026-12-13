// Type definitions for CP

export fn errorCodeName(code: Int): &[]u8;
import { BAD_ACCESS, BAD_ALLOC, BAD_ATTRIBUTE, BAD_CONFIG, BAD_CONTEXT, BAD_CURRENT_SURFACE, BAD_DISPLAY, BAD_MATCH, BAD_NATIVE_PIXMAP, BAD_NATIVE_WINDOW, BAD_PARAMETER, BAD_SURFACE, CONTEXT_LOST, NONE, NOT_INITIALIZED, OPENGL_API, OPENGL_ES_API, OPENVG_API, SUCCESS, errorCodeName } from "./constants.cp";
export fn errorFromCode(code: i32): EglError?;
export fn errorToCode(e: EglError): i32;
export fn describeError(e: EglError): &[]u8;
export class Display {
    raw: usize,
    fn fromRaw(id: usize): Display;
    fn isNull(): bool;
    fn eql(other: Display): bool;
}

export class Config {
    raw: usize,
    fn fromRaw(id: usize): Config;
    fn eql(other: Config): bool;
}

export class Context {
    raw: usize,
    fn fromRaw(id: usize): Context;
    fn isNull(): bool;
    fn eql(other: Context): bool;
}

export class Surface {
    raw: usize,
    fn fromRaw(id: usize): Surface;
    fn isNull(): bool;
    fn eql(other: Surface): bool;
}

export class Sync {
    raw: usize,
    fn fromRaw(id: usize): Sync;
    fn isNull(): bool;
}

export class Image {
    raw: usize,
    fn fromRaw(id: usize): Image;
    fn isNull(): bool;
}

export class AttribListBuilder {
    items: std.ArrayList(i32),
    fn init(): AttribListBuilder;
    fn push(_: auto, allocator: std.mem.Allocator, key: i32, val: i32): !void;
    fn finish(_: auto, allocator: std.mem.Allocator): ![]i32;
    fn pairCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Attrib64ListBuilder {
    items: std.ArrayList(isize),
    fn init(): Attrib64ListBuilder;
    fn push(_: auto, allocator: std.mem.Allocator, key: i32, val: isize): !void;
    fn finish(_: auto, allocator: std.mem.Allocator): ![]isize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { ALPHA_MASK_SIZE, ALPHA_SIZE, BIND_TO_TEXTURE_RGB, BIND_TO_TEXTURE_RGBA, BLUE_SIZE, BUFFER_SIZE, COLOR_BUFFER_TYPE, CONFIG_CAVEAT, CONFIG_ID, CONFORMANT, DEPTH_SIZE, DONT_CARE, FALSE, GREEN_SIZE, LEVEL, LUMINANCE_SIZE, MAX_PBUFFER_HEIGHT, MAX_PBUFFER_PIXELS, MAX_PBUFFER_WIDTH, MAX_SWAP_INTERVAL, MIN_SWAP_INTERVAL, NATIVE_RENDERABLE, NATIVE_VISUAL_ID, NATIVE_VISUAL_TYPE, NONE, OPENGL_BIT, OPENGL_ES2_BIT, OPENGL_ES3_BIT, OPENGL_ES_BIT, PBUFFER_BIT, PIXMAP_BIT, RED_SIZE, RENDERABLE_TYPE, RGB_BUFFER, SAMPLES, SAMPLE_BUFFERS, STENCIL_SIZE, SURFACE_TYPE, TRANSPARENT_TYPE, TRUE, WINDOW_BIT } from "./constants.cp";
import { Config, EglError } from "./types.cp";
export class ConfigRecord {
    config_id: i32,
    red_size: i32,
    green_size: i32,
    blue_size: i32,
    alpha_size: i32,
    depth_size: i32,
    stencil_size: i32,
    buffer_size: i32,
    luminance_size: i32,
    alpha_mask_size: i32,
    sample_buffers: i32,
    samples: i32,
    surface_type: i32,
    renderable_type: i32,
    conformant: i32,
    color_buffer_type: i32,
    config_caveat: i32,
    level: i32,
    max_pbuffer_width: i32,
    max_pbuffer_height: i32,
    max_pbuffer_pixels: i32,
    min_swap_interval: i32,
    max_swap_interval: i32,
    native_renderable: i32,
    native_visual_id: i32,
    native_visual_type: i32,
    transparent_type: i32,
    bind_to_texture_rgb: i32,
    bind_to_texture_rgba: i32,
    fn rgba8888Depth24Stencil8(id: i32): ConfigRecord;
    fn rgba8888Msaa4x(id: i32): ConfigRecord;
    fn rgb565NoDepth(id: i32): ConfigRecord;
    fn handle(): Config;
    fn getAttrib(attrib: i32): !i32;
    fn matchesAttribList(attrib_list: &[]i32): !bool;
    fn totalColorBits(): i32;
}

export fn compareConfigs(a: ConfigRecord, b: ConfigRecord): i8;
export fn selectAndSortConfigs(allocator: std.mem.Allocator, pool: &[]ConfigRecord, attrib_list: &[]i32): ![]Config;
import { CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT, CONTEXT_OPENGL_CORE_PROFILE_BIT } from "./constants.cp";
export class ExtensionSet {
    names: std.ArrayList([]u8),
    fn parse(allocator: std.mem.Allocator, ext_str: &[]u8): !ExtensionSet;
    fn contains(ext_name: &[]u8): bool;
    fn len(): usize;
    fn supportsSurfaceless(): bool;
    fn supportsFenceSync(): bool;
    fn supportsImageBase(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ContextConfig {
    major_version: i32,
    minor_version: i32,
    profile: ContextProfile,
    debug: bool,
    forward_compatible: bool,
    robust_access: bool,
    fn gles3(): ContextConfig;
    fn gles2(): ContextConfig;
    fn gl45Core(): ContextConfig;
}

import { BACK_BUFFER, BUFFER_DESTROYED, CLIENT_APIS, CONDITION_SATISFIED, CONFIG_ID, CONTEXT_CLIENT_TYPE, CONTEXT_CLIENT_VERSION, DRAW, EXTENSIONS, HEIGHT, NONE, OPENGL_ES_API, READ, RENDER_BUFFER, SIGNALED, SUCCESS, SWAP_BEHAVIOR, SYNC_CONDITION, SYNC_FENCE, SYNC_PRIOR_COMMANDS_COMPLETE, SYNC_STATUS, SYNC_TYPE, UNSIGNALED, VENDOR, VERSION, WIDTH } from "./constants.cp";
import { ConfigRecord, selectAndSortConfigs } from "./config.cp";
import { DEFAULT_EXTENSIONS_STRING } from "./extensions.cp";
import { ClientApi, Config, Context, Display, EglError, Image, Surface, Sync, Version, errorToCode } from "./types.cp";
export class SurfaceRecord {
    handle: Surface,
    display: Display,
    config: Config,
    kind: SurfaceKind,
    width: i32,
    height: i32,
    render_buffer: i32,
    swap_behavior: i32,
    swap_count: u64,
    destroyed: bool,
}

export class ContextRecord {
    handle: Context,
    display: Display,
    config: Config,
    api: ClientApi,
    client_version: i32,
    share_context: Context?,
    destroyed: bool,
}

export class SyncRecord {
    handle: Sync,
    display: Display,
    sync_type: u32,
    status: i32,
    condition: i32,
    destroyed: bool,
}

export class ImageRecord {
    handle: Image,
    display: Display,
    target: u32,
    width: i32,
    height: i32,
    destroyed: bool,
}

export class DisplayRecord {
    handle: Display,
    native_display: usize,
    platform: u32,
    initialized: bool,
    swap_interval: i32,
    version: Version,
}

export class Instance {
    displays: std.ArrayList(DisplayRecord),
    configs: std.ArrayList(ConfigRecord),
    surfaces: std.ArrayList(SurfaceRecord),
    contexts: std.ArrayList(ContextRecord),
    syncs: std.ArrayList(SyncRecord),
    images: std.ArrayList(ImageRecord),
    bound_api: ClientApi,
    current_display: Display?,
    current_draw: Surface?,
    current_read: Surface?,
    current_context: Context?,
    last_error: i32,
    next_handle: usize,
    fn init(allocator: std.mem.Allocator): !Instance;
    fn allocHandle(_: auto): usize;
    fn fail(_: auto, err: EglError): EglError;
    fn findDisplayIdx(dpy: Display): usize?;
    fn requireInitializedDisplay(_: auto, dpy: Display): !usize;
    fn findConfigRec(cfg: Config): ConfigRecord?;
    fn findSurfaceIdx(surf: Surface): usize?;
    fn findContextIdx(ctx: Context): usize?;
    fn getError(_: auto): i32;
    fn getDisplay(_: auto, allocator: std.mem.Allocator, native_display: usize): !Display;
    fn getPlatformDisplay(_: auto, allocator: std.mem.Allocator, platform: u32, native_display: usize): !Display;
    fn initialize(_: auto, dpy: Display): !Version;
    fn terminate(_: auto, dpy: Display): !void;
    fn queryString(_: auto, dpy: Display?, name: i32): !&[]u8;
    fn getConfigs(_: auto, allocator: std.mem.Allocator, dpy: Display): ![]Config;
    fn chooseConfig(_: auto, allocator: std.mem.Allocator, dpy: Display, attrib_list: &[]i32): ![]Config;
    fn getConfigAttrib(_: auto, dpy: Display, config: Config, attrib: i32): !i32;
    fn bindApi(_: auto, api: ClientApi): !void;
    fn queryApi(): ClientApi;
    fn createWindowSurface(_: auto, allocator: std.mem.Allocator, dpy: Display, config: Config, width: i32, height: i32): !Surface;
    fn createPbufferSurface(_: auto, allocator: std.mem.Allocator, dpy: Display, config: Config, attrib_list: &[]i32): !Surface;
    fn destroySurface(_: auto, dpy: Display, surface: Surface): !void;
    fn querySurface(_: auto, dpy: Display, surface: Surface, attrib: i32): !i32;
    fn createContext(_: auto, allocator: std.mem.Allocator, dpy: Display, config: Config, share_context: Context?, attrib_list: &[]i32): !Context;
    fn destroyContext(_: auto, dpy: Display, ctx: Context): !void;
    fn makeCurrent(_: auto, dpy: Display, draw: Surface?, read: Surface?, ctx: Context?): !void;
    fn getCurrentContext(): Context?;
    fn getCurrentDisplay(): Display?;
    fn getCurrentSurface(readdraw: i32): Surface?;
    fn queryContext(_: auto, dpy: Display, ctx: Context, attrib: i32): !i32;
    fn swapInterval(_: auto, dpy: Display, interval: i32): !void;
    fn swapBuffers(_: auto, dpy: Display, surface: Surface): !u64;
    fn createSync(_: auto, allocator: std.mem.Allocator, dpy: Display, sync_type: u32): !Sync;
    fn clientWaitSync(_: auto, dpy: Display, sync: Sync, flags: i32, timeout: u64): !i32;
    fn destroySync(_: auto, dpy: Display, sync: Sync): !void;
    fn createImage(_: auto, allocator: std.mem.Allocator, dpy: Display, target: u32, width: i32, height: i32): !Image;
    fn destroyImage(_: auto, dpy: Display, img: Image): !void;
    fn releaseThread(_: auto);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { EglError, Version } from "./types.cp";
import { Instance } from "./instance.cp";
export class EglProcEntry {
    name: &[]u8,
    min_version: Version,
    available: bool,
    address: usize,
}

export class DynamicInstance {
    library_name: []u8,
    loaded_version: Version,
    instance: Instance,
    fn loadDefault(allocator: std.mem.Allocator): !DynamicInstance;
    fn loadFromFilename(allocator: std.mem.Allocator, filename: &[]u8, ver: Version): !DynamicInstance;
    fn getProcAddress(symbol_name: &[]u8): usize?;
    fn supportsVersion(target_ver: Version): bool;
    fn requireProc(symbol_name: &[]u8): !usize;
    fn loadedSymbolCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { BACK_BUFFER, BUFFER_DESTROYED, BUFFER_PRESERVED, MIPMAP_LEVEL, RENDER_BUFFER, SWAP_BEHAVIOR, SYNC_CONDITION, SYNC_STATUS, SYNC_TYPE } from "./constants.cp";
import { Instance, SurfaceKind } from "./instance.cp";
import { Config, Display, EglError, Surface, Sync } from "./types.cp";
export class DamageRect {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    fn init(x: i32, y: i32, width: i32, height: i32): DamageRect;
    fn area(): i64;
    fn toIntQuad(): [4]i32;
}

export fn swapBuffersWithDamage(egl: &mut Instance, dpy: Display, surface: Surface, rects: &[]DamageRect): !u64;
export fn createPixmapSurface(egl: &mut Instance, allocator: std.mem.Allocator, dpy: Display, config: Config, width: i32, height: i32): !Surface;
export fn surfaceAttrib(egl: &mut Instance, dpy: Display, surface: Surface, attrib: i32, value: i32): !void;
export fn bindTexImage(egl: &mut Instance, dpy: Display, surface: Surface, buffer: i32): !void;
export fn releaseTexImage(egl: &mut Instance, dpy: Display, surface: Surface, buffer: i32): !void;
export fn getSyncAttrib(egl: &Instance, sync: Sync, attrib: i32): !i32;
export fn waitSync(egl: &Instance, sync: Sync, flags: i32): !void;
export fn waitClient(egl: &Instance): !void;
export fn waitGl(egl: &Instance): !void;
export fn waitNative(engine: i32): !void;
export class BlobCacheEntry {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class EglBlobCache {
    entries: std.ArrayList(BlobCacheEntry),
    max_bytes: usize,
    used_bytes: usize,
    hits: u64,
    misses: u64,
    fn init(max_bytes: usize): EglBlobCache;
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn get(_: auto, key: &[]u8): (&[]u8)?;
    fn count(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class EglStream {
    handle: usize,
    state: i32,
    latency_usec: i64,
    producer_frame: u64,
    consumer_frame: u64,
    fifo_length: i32,
    fn create(handle: usize, fifo_length: i32): EglStream;
    fn connectConsumer(_: auto): !void;
    fn connectProducer(_: auto): !void;
    fn produceFrame(_: auto): !u64;
    fn acquireFrame(_: auto): !u64;
    fn disconnect(_: auto);
    fn hasNewFrame(): bool;
    fn isDisconnected(): bool;
    fn setConsumerLatencyUsec(_: auto, usec: i64);
    fn framesDropped(): u64;
    fn stateName(): &[]u8;
    fn formatStatus(allocator: std.mem.Allocator): ![]u8;
    fn resetCounters(_: auto);
    fn isConnected(): bool;
    fn isFifoMode(): bool;
    fn isMailboxMode(): bool;
}

import { Version } from "./types.cp";
export class DebugMessage {
    error_code: i32,
    command: []u8,
    severity: DebugSeverity,
    message: []u8,
    fn format(allocator: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ObjectLabel {
    object_type: u32,
    handle: usize,
    label: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class EglDebugLogger {
    critical_enabled: bool,
    error_enabled: bool,
    warn_enabled: bool,
    info_enabled: bool,
    messages: std.ArrayList(DebugMessage),
    labels: std.ArrayList(ObjectLabel),
    fn init(): EglDebugLogger;
    fn setEnabled(_: auto, severity: DebugSeverity, enabled: bool);
    fn isEnabled(severity: DebugSeverity): bool;
    fn log(_: auto, allocator: std.mem.Allocator, error_code: i32, command: &[]u8, severity: DebugSeverity, msg: &[]u8): !void;
    fn labelObject(_: auto, allocator: std.mem.Allocator, object_type: u32, handle: usize, label: &[]u8): !void;
    fn getObjectLabel(object_type: u32, handle: usize): (&[]u8)?;
    fn messageCount(): usize;
    fn clearMessages(_: auto, allocator: std.mem.Allocator);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn negotiateVersion(requested_min: Version, display_max: Version): Version?;
export fn parseVersionString(ver_str: &[]u8): Version?;
export fn debugObjectTypeName(obj_type: u32): &[]u8;
export fn isErrorSeverity(sev: DebugSeverity): bool;
export fn isInformationalSeverity(sev: DebugSeverity): bool;
