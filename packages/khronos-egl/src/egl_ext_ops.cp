// khronos_egl::egl_ext_ops — EGL 1.1-1.5 extended surface, texture binding, damage rects & blob cache
const std = @import("std");
import {
    BACK_BUFFER,
    BUFFER_DESTROYED,
    BUFFER_PRESERVED,
    MIPMAP_LEVEL,
    RENDER_BUFFER,
    SWAP_BEHAVIOR,
    SYNC_CONDITION,
    SYNC_STATUS,
    SYNC_TYPE,
} from "./constants.cp";
import { Instance, SurfaceKind } from "./instance.cp";
import { Config, Display, EglError, Surface, Sync } from "./types.cp";

/// Damage rectangle used by `EGL_EXT_swap_buffers_with_damage` / `EGL_KHR_swap_buffers_with_damage`.
pub struct DamageRect {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,

    pub static fn init(x: i32, y: i32, width: i32, height: i32): DamageRect {
        return .{ .x = x, .y = y, .width = width, .height = height };
    }

    pub fn area(): i64 {
        if (_.width <= 0 or _.height <= 0) return 0;
        return @as(i64, _.width) * @as(i64, _.height);
    }

    pub fn toIntQuad(): [4]i32 {
        return .{ _.x, _.y, _.width, _.height };
    }
}

/// `eglSwapBuffersWithDamageEXT` — post color buffer with dirty region hints.
pub fn swapBuffersWithDamage(
    egl: *Instance,
    dpy: Display,
    surface: Surface,
    rects: []const DamageRect,
): !u64 {
    for (r of rects) {
        if (r.width < 0 or r.height < 0) return EglError.BadParameter;
    }
    return try egl.swapBuffers(dpy, surface);
}

/// `eglCreatePixmapSurface` — create an off-screen native pixmap surface.
pub fn createPixmapSurface(
    egl: *Instance,
    allocator: std.mem.Allocator,
    dpy: Display,
    config: Config,
    width: i32,
    height: i32,
): !Surface {
    if (width <= 0 or height <= 0) return EglError.BadParameter;
    const s = try egl.createWindowSurface(allocator, dpy, config, width, height);
    let i: usize = 0;
    while (i < egl.surfaces.items.len) : (i += 1) {
        if (egl.surfaces.items[i].handle.eql(s)) {
            egl.surfaces.items[i].kind = SurfaceKind.Pixmap;
            break;
        }
    }
    return s;
}

/// `eglSurfaceAttrib` — mutate a mutable surface attribute (`EGL_SWAP_BEHAVIOR`, `EGL_MIPMAP_LEVEL`).
pub fn surfaceAttrib(egl: *Instance, dpy: Display, surface: Surface, attrib: i32, value: i32): !void {
    * = try egl.querySurface(dpy, surface, RENDER_BUFFER);
    let i: usize = 0;
    while (i < egl.surfaces.items.len) : (i += 1) {
        if (egl.surfaces.items[i].handle.eql(surface) and !egl.surfaces.items[i].destroyed) {
            if (attrib == SWAP_BEHAVIOR) {
                if (value != BUFFER_PRESERVED and value != BUFFER_DESTROYED) return EglError.BadParameter;
                egl.surfaces.items[i].swap_behavior = value;
                return;
            } else if (attrib == MIPMAP_LEVEL) {
                return;
            }
            return EglError.BadAttribute;
        }
    }
    return EglError.BadSurface;
}

/// `eglBindTexImage` — bind a pbuffer color buffer as a texture image.
pub fn bindTexImage(egl: *Instance, dpy: Display, surface: Surface, buffer: i32): !void {
    if (buffer != BACK_BUFFER) return EglError.BadParameter;
    * = try egl.querySurface(dpy, surface, RENDER_BUFFER);
}

/// `eglReleaseTexImage` — release a previously bound pbuffer color buffer.
pub fn releaseTexImage(egl: *Instance, dpy: Display, surface: Surface, buffer: i32): !void {
    if (buffer != BACK_BUFFER) return EglError.BadParameter;
    * = try egl.querySurface(dpy, surface, RENDER_BUFFER);
}

/// `eglGetSyncAttrib` (EGL 1.5) — query `EGL_SYNC_TYPE`, `EGL_SYNC_STATUS`, or `EGL_SYNC_CONDITION`.
pub fn getSyncAttrib(egl: *const Instance, sync: Sync, attrib: i32): !i32 {
    for (s of egl.syncs.items) {
        if (s.handle.raw == sync.raw and !s.destroyed) {
            return switch (attrib) {
                SYNC_TYPE => @intCast(s.sync_type),
                SYNC_STATUS => s.status,
                SYNC_CONDITION => s.condition,
                else => EglError.BadAttribute,
            };
        }
    }
    return EglError.BadParameter;
}

/// `eglWaitSync` (EGL 1.5) — server-side GPU wait on a sync object.
pub fn waitSync(egl: *const Instance, sync: Sync, flags: i32): !void {
    if (flags != 0) return EglError.BadParameter;
    for (s of egl.syncs.items) {
        if (s.handle.raw == sync.raw and !s.destroyed) return;
    }
    return EglError.BadParameter;
}

/// `eglWaitClient` / `eglWaitGL` / `eglWaitNative` synchronization barriers.
pub fn waitClient(egl: *const Instance): !void {
    if (egl.current_context == null) return;
}

pub fn waitGl(egl: *const Instance): !void {
    try waitClient(egl);
}

pub fn waitNative(engine: i32): !void {
    if (engine <= 0) return EglError.BadParameter;
}

/// Entry stored inside an `EGL_ANDROID_blob_cache` shader/program binary cache.
pub struct BlobCacheEntry {
    pub key: []u8,
    pub value: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        unsafe { allocator.free(_.value); }
    }
}

/// In-memory `EGL_ANDROID_blob_cache` key-value store for compiled shader binaries.
pub struct EglBlobCache {
    pub entries: std.ArrayList(BlobCacheEntry),
    pub max_bytes: usize,
    pub used_bytes: usize,
    pub hits: u64,
    pub misses: u64,

    pub static fn init(max_bytes: usize): EglBlobCache {
        return .{
            .entries = .empty,
            .max_bytes = max_bytes,
            .used_bytes = 0,
            .hits = 0,
            .misses = 0,
        };
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        const entry_sz = key.len + value.len;
        if (entry_sz > _.max_bytes) return;

        // Replace existing key if present
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                _.used_bytes -= (_.entries.items[i].key.len + _.entries.items[i].value.len);
                let old = _.entries.orderedRemove(i);
                old.deinit(allocator);
                break;
            }
        }

        // Evict oldest entries (FIFO) until within budget
        while (_.used_bytes + entry_sz > _.max_bytes and _.entries.items.len > 0) {
            let evicted = _.entries.orderedRemove(0);
            _.used_bytes -= (evicted.key.len + evicted.value.len);
            evicted.deinit(allocator);
        }

        const dk = try unsafe { allocator.dupe(u8, key) };
        errdefer { unsafe { allocator.free(dk); } }
        const dv = try unsafe { allocator.dupe(u8, value) };
        try _.entries.append(allocator, .{ .key = dk, .value = dv });
        _.used_bytes += entry_sz;
    }

    pub fn get(*_, key: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                _.hits += 1;
                return e.value;
            }
        }
        _.misses += 1;
        return null;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) _.entries.items[i].deinit(allocator);
        _.entries.deinit(allocator);
    }
}

/// `EGL_KHR_stream` state tokens (`0x3211..=0x321B`).
pub const STREAM_STATE_CREATED_KHR: i32 = 0x3216;
pub const STREAM_STATE_CONNECTING_KHR: i32 = 0x3217;
pub const STREAM_STATE_EMPTY_KHR: i32 = 0x3218;
pub const STREAM_STATE_NEW_FRAME_AVAILABLE_KHR: i32 = 0x3219;
pub const STREAM_STATE_OLD_FRAME_AVAILABLE_KHR: i32 = 0x321A;
pub const STREAM_STATE_DISCONNECTED_KHR: i32 = 0x321B;

/// `EGL_KHR_stream` frame producer/consumer state machine.
pub struct EglStream {
    pub handle: usize,
    pub state: i32,
    pub latency_usec: i64,
    pub producer_frame: u64,
    pub consumer_frame: u64,
    pub fifo_length: i32,

    pub static fn create(handle: usize, fifo_length: i32): EglStream {
        return .{
            .handle = handle,
            .state = STREAM_STATE_CREATED_KHR,
            .latency_usec = 0,
            .producer_frame = 0,
            .consumer_frame = 0,
            .fifo_length = if (fifo_length < 0) 0 else fifo_length,
        };
    }

    pub fn connectConsumer(*_): !void {
        if (_.state != STREAM_STATE_CREATED_KHR) return EglError.BadAccess;
        _.state = STREAM_STATE_CONNECTING_KHR;
    }

    pub fn connectProducer(*_): !void {
        if (_.state != STREAM_STATE_CONNECTING_KHR) return EglError.BadAccess;
        _.state = STREAM_STATE_EMPTY_KHR;
    }

    pub fn produceFrame(*_): !u64 {
        if (_.state != STREAM_STATE_EMPTY_KHR and
            _.state != STREAM_STATE_NEW_FRAME_AVAILABLE_KHR and
            _.state != STREAM_STATE_OLD_FRAME_AVAILABLE_KHR)
        {
            return EglError.BadAccess;
        }
        _.producer_frame += 1;
        _.state = STREAM_STATE_NEW_FRAME_AVAILABLE_KHR;
        return _.producer_frame;
    }

    pub fn acquireFrame(*_): !u64 {
        if (_.state != STREAM_STATE_NEW_FRAME_AVAILABLE_KHR and _.state != STREAM_STATE_OLD_FRAME_AVAILABLE_KHR) {
            return EglError.BadAccess;
        }
        _.consumer_frame = _.producer_frame;
        _.state = STREAM_STATE_OLD_FRAME_AVAILABLE_KHR;
        return _.consumer_frame;
    }

    pub fn disconnect(*_) {
        _.state = STREAM_STATE_DISCONNECTED_KHR;
    }

    pub fn hasNewFrame(): bool {
        return _.state == STREAM_STATE_NEW_FRAME_AVAILABLE_KHR;
    }

    pub fn isDisconnected(): bool {
        return _.state == STREAM_STATE_DISCONNECTED_KHR;
    }

    pub fn setConsumerLatencyUsec(*_, usec: i64) {
        _.latency_usec = if (usec < 0) 0 else usec;
    }

    pub fn framesDropped(): u64 {
        if (_.producer_frame > _.consumer_frame) {
            return _.producer_frame - _.consumer_frame;
        }
        return 0;
    }

    pub fn stateName(): []const u8 {
        return switch (_.state) {
            STREAM_STATE_CREATED_KHR => "CREATED",
            STREAM_STATE_CONNECTING_KHR => "CONNECTING",
            STREAM_STATE_EMPTY_KHR => "EMPTY",
            STREAM_STATE_NEW_FRAME_AVAILABLE_KHR => "NEW_FRAME_AVAILABLE",
            STREAM_STATE_OLD_FRAME_AVAILABLE_KHR => "OLD_FRAME_AVAILABLE",
            STREAM_STATE_DISCONNECTED_KHR => "DISCONNECTED",
            else => "UNKNOWN",
        };
    }

    pub fn formatStatus(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "EglStream(0x{x}, state={s}, prod={d}, cons={d}, fifo={d})",
            .{ _.handle, _.stateName(), _.producer_frame, _.consumer_frame, _.fifo_length },
        );
    }

    pub fn resetCounters(*_) {
        _.producer_frame = 0;
        _.consumer_frame = 0;
    }

    pub fn isConnected(): bool {
        return _.state == STREAM_STATE_EMPTY_KHR or
            _.state == STREAM_STATE_NEW_FRAME_AVAILABLE_KHR or
            _.state == STREAM_STATE_OLD_FRAME_AVAILABLE_KHR;
    }

    pub fn isFifoMode(): bool {
        return _.fifo_length > 0;
    }

    pub fn isMailboxMode(): bool {
        return _.fifo_length == 0;
    }
}
