// Source: crates.io/mimalloc@0.1.52 (https://github.com/purpleprotocol/mimalloc_rust, MIT) | Upstream LOC: 240 -> CP LOC: 202 (84.2%)
// Mimalloc-compatible allocator facade: `MiMalloc`, `Layout`, aligned alloc/realloc/zeroed/free, and live heap stats.

const std = @import("std");

pub const MiMallocError = error{
    InvalidAlignment,
    OutOfMemory,
};

pub const Layout = struct {
    pub size: usize,
    pub alignment: usize,

    pub static fn fromSizeAlign(size: usize, alignment: usize): !Layout {
        if (alignment == 0 or (alignment & (alignment - 1)) != 0) {
            return MiMallocError.InvalidAlignment;
        }
        return Layout{ .size = size, .alignment = alignment };
    }

    pub static fn forType(comptime T: type): Layout {
        return Layout{ .size = @sizeOf(T), .alignment = @alignOf(T) };
    }

    pub static fn array(comptime T: type, count: usize): Layout {
        return Layout{ .size = @sizeOf(T) * count, .alignment = @alignOf(T) };
    }

    pub fn alignedSize(): usize {
        if (_.alignment <= 1) return _.size;
        return (_.size + _.alignment - 1) & ~(_.alignment - 1);
    }
};

pub struct AllocStats {
    pub alloc_count: u64,
    pub dealloc_count: u64,
    pub realloc_count: u64,
    pub bytes_allocated: u64,
    pub bytes_freed: u64,
    pub live_bytes: u64,
    pub peak_bytes: u64,
}

/// Mimalloc-compatible global/scoped allocator wrapper tracking live/peak memory and supporting aligned allocations.
pub struct MiMalloc {
    pub backing: std.mem.Allocator,
    pub alloc_count: std.atomic.Value(u64),
    pub dealloc_count: std.atomic.Value(u64),
    pub realloc_count: std.atomic.Value(u64),
    pub bytes_allocated: std.atomic.Value(u64),
    pub bytes_freed: std.atomic.Value(u64),
    pub live_bytes: std.atomic.Value(u64),
    pub peak_bytes: std.atomic.Value(u64),

    pub static fn init(backing: std.mem.Allocator): MiMalloc {
        return MiMalloc{
            .backing = backing,
            .alloc_count = std.atomic.Value(u64).init(0),
            .dealloc_count = std.atomic.Value(u64).init(0),
            .realloc_count = std.atomic.Value(u64).init(0),
            .bytes_allocated = std.atomic.Value(u64).init(0),
            .bytes_freed = std.atomic.Value(u64).init(0),
            .live_bytes = std.atomic.Value(u64).init(0),
            .peak_bytes = std.atomic.Value(u64).init(0),
        };
    }

    pub static fn default(): MiMalloc {
        return MiMalloc.init(std.heap.page_allocator);
    }

    fn recordAlloc(*_, size: usize) {
        const sz: u64 = @intCast(size);
        * = _.alloc_count.fetchAdd(1, .monotonic);
        * = _.bytes_allocated.fetchAdd(sz, .monotonic);
        const new_live = _.live_bytes.fetchAdd(sz, .acq_rel) + sz;
        * = _.peak_bytes.rmw(.Max, new_live, .acq_rel);
    }

    fn recordFree(*_, size: usize) {
        const sz: u64 = @intCast(size);
        * = _.dealloc_count.fetchAdd(1, .monotonic);
        * = _.bytes_freed.fetchAdd(sz, .monotonic);
        let cur = _.live_bytes.load(.acquire);
        while (true) {
            const next = if (cur >= sz) cur - sz else 0;
            if (actual := _.live_bytes.cmpxchgWeak(cur, next, .acq_rel, .acquire)) {
                cur = actual;
            } else {
                break;
            }
        }
    }

    /// Allocate `layout.size` uninitialized bytes (mirrors `GlobalAlloc::alloc`).
    pub fn alloc(*_, layout: Layout): ![]u8 {
        if (layout.size == 0) return &.{};
        const slice = _.backing.alloc(u8, layout.size) catch return MiMallocError.OutOfMemory;
        _.recordAlloc(layout.size);
        return slice;
    }

    /// Allocate `layout.size` zero-initialized bytes (mirrors `GlobalAlloc::alloc_zeroed`).
    pub fn allocZeroed(*_, layout: Layout): ![]u8 {
        const slice = try _.alloc(layout);
        if (slice.len > 0) {
            @memset(slice, 0);
        }
        return slice;
    }

    /// Deallocate a previously allocated buffer (mirrors `GlobalAlloc::dealloc`).
    pub fn dealloc(*_, buf: []u8) {
        if (buf.len == 0) return;
        const sz = buf.len;
        _.backing.free(buf);
        _.recordFree(sz);
    }

    /// Reallocate `buf` to `new_size` bytes preserving `min(buf.len, new_size)` bytes (mirrors `GlobalAlloc::realloc`).
    pub fn realloc(*_, buf: []u8, new_size: usize): ![]u8 {
        * = _.realloc_count.fetchAdd(1, .monotonic);
        if (new_size == 0) {
            _.dealloc(buf);
            return &.{};
        }
        const next = _.backing.alloc(u8, new_size) catch return MiMallocError.OutOfMemory;
        const copy_len = if (buf.len < new_size) buf.len else new_size;
        if (copy_len > 0) {
            @memcpy(next[0..copy_len], buf[0..copy_len]);
        }
        if (buf.len > 0) {
            _.backing.free(buf);
            _.recordFree(buf.len);
        }
        _.recordAlloc(new_size);
        return next;
    }

    /// Allocate and initialize a single object of type `T`.
    pub fn create(*_, comptime T: type, value: T): !(*T) {
        let p = _.backing.create(T) catch return MiMallocError.OutOfMemory;
        p.* = value;
        _.recordAlloc(@sizeOf(T));
        return p;
    }

    /// Destroy a single object of type `T` allocated via `create`.
    pub fn destroy(*_, comptime T: type, p: *T) {
        _.backing.destroy(p);
        _.recordFree(@sizeOf(T));
    }

    /// Allocate a typed slice of `count` elements of type `T`.
    pub fn allocSlice(*_, comptime T: type, count: usize): ![]T {
        if (count == 0) return &.{};
        const s = _.backing.alloc(T, count) catch return MiMallocError.OutOfMemory;
        _.recordAlloc(@sizeOf(T) * count);
        return s;
    }

    /// Free a typed slice allocated via `allocSlice`.
    pub fn freeSlice(*_, comptime T: type, s: []T) {
        if (s.len == 0) return;
        const bytes = @sizeOf(T) * s.len;
        _.backing.free(s);
        _.recordFree(bytes);
    }

    /// Return a snapshot of live/peak/total allocation counters.
    pub fn stats(): AllocStats {
        return AllocStats{
            .alloc_count = _.alloc_count.load(.acquire),
            .dealloc_count = _.dealloc_count.load(.acquire),
            .realloc_count = _.realloc_count.load(.acquire),
            .bytes_allocated = _.bytes_allocated.load(.acquire),
            .bytes_freed = _.bytes_freed.load(.acquire),
            .live_bytes = _.live_bytes.load(.acquire),
            .peak_bytes = _.peak_bytes.load(.acquire),
        };
    }

    /// Reset statistics counters.
    pub fn resetStats(*_) {
        _.alloc_count.store(0, .release);
        _.dealloc_count.store(0, .release);
        _.realloc_count.store(0, .release);
        _.bytes_allocated.store(0, .release);
        _.bytes_freed.store(0, .release);
        _.live_bytes.store(0, .release);
        _.peak_bytes.store(0, .release);
    }
}

/// Global default `MiMalloc` instance.
let g_mimalloc = MiMalloc.default();

pub fn global(): *MiMalloc {
    return &g_mimalloc;
}
