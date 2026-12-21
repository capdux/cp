// lib/col/raiiContainers.cp
// Allocator-injectable, zero-leak RAII containers for Safe CP (`cap:col`).
// Provides `OwnedBytes` (aliased as `OwnedStr`) and `ManagedVec<T>` with
// deterministic, idempotent `~init()` cleanup so callers never write
// manual `alloc.free` or `errdefer`.

import std from "std";

pub err RaiiColError {
    OutOfMemory,
}

/// Allocator-aware, growable owned byte buffer with deterministic `~init()` RAII cleanup.
pub struct OwnedBytes {
    pub alloc: std.mem.Allocator,
    pub buf: []u8 = &.{},
    pub len: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): OwnedBytes {
        return OwnedBytes{
            alloc: alloc,
            buf: &.{},
            len: 0,
        };
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, src: []const u8): RaiiColError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        if (src.len > 0) {
            out.appendSlice(src)?;
        }
        return out;
    }

    pub fn asSlice(): []const u8 {
        if (_.len == 0) return &.{};
        return _.buf[0.._.len];
    }

    pub fn length(): usize {
        return _.len;
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn reserve(*_, additional: usize): RaiiColError!void {
        const needed = std.math.add(usize, _.len, additional) catch return RaiiColError.OutOfMemory;
        if (needed <= _.buf.len) return;

        let new_cap: usize = if (_.buf.len == 0) 8 else _.buf.len;
        while (new_cap < needed) {
            new_cap = std.math.mul(usize, new_cap, 2) catch {
                new_cap = needed;
                break;
            };
        }

        const new_buf = unsafe { _.alloc.alloc(u8, new_cap) } catch return RaiiColError.OutOfMemory;

        if (_.len > 0) {
            @memcpy(new_buf[0.._.len], _.buf[0.._.len]);
        }
        if (_.buf.len > 0) {
            unsafe {
                _.alloc.free(_.buf);
            }
        }
        _.buf = new_buf;
    }

    pub fn appendByte(*_, b: u8): RaiiColError!void {
        if (_.len >= _.buf.len) {
            _.reserve(1)?;
        }
        _.buf[_.len] = b;
        _.len += 1;
    }

    pub fn appendSlice(*_, data: []const u8): RaiiColError!void {
        if (data.len == 0) return;
        _.reserve(data.len)?;
        @memcpy(_.buf[_.len .. _.len + data.len], data);
        _.len += data.len;
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    ~init() {
        if (_.buf.len > 0) {
            unsafe {
                _.alloc.free(_.buf);
            }
            _.buf = _.buf[0..0];
        }
        _.len = 0;
    }
}

pub type OwnedStr = OwnedBytes;

/// Generic allocator-aware growable vector with deterministic `~init()` RAII cleanup.
pub struct ManagedVec<T> {
    pub alloc: std.mem.Allocator,
    pub buf: []T = &.{},
    pub len: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): ManagedVec<T> {
        return ManagedVec<T>{
            alloc: alloc,
            buf: &.{},
            len: 0,
        };
    }

    pub fn length(): usize {
        return _.len;
    }

    pub fn capacity(): usize {
        return _.buf.len;
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn asSlice(): []const T {
        if (_.len == 0) return &.{};
        return _.buf[0.._.len];
    }

    pub fn reserve(*_, additional: usize): RaiiColError!void {
        const needed = std.math.add(usize, _.len, additional) catch return RaiiColError.OutOfMemory;
        if (needed <= _.buf.len) return;

        let new_cap: usize = if (_.buf.len == 0) 8 else _.buf.len;
        while (new_cap < needed) {
            new_cap = std.math.mul(usize, new_cap, 2) catch {
                new_cap = needed;
                break;
            };
        }

        const new_buf = unsafe { _.alloc.alloc(T, new_cap) } catch return RaiiColError.OutOfMemory;

        if (_.len > 0) {
            @memcpy(new_buf[0.._.len], _.buf[0.._.len]);
        }
        if (_.buf.len > 0) {
            unsafe {
                _.alloc.free(_.buf);
            }
        }
        _.buf = new_buf;
    }

    pub fn push(*_, item: T): RaiiColError!void {
        if (_.len >= _.buf.len) {
            _.reserve(1)?;
        }
        _.buf[_.len] = item;
        _.len += 1;
    }

    pub fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        return _.buf[_.len];
    }

    pub fn get(idx: usize): T? {
        if (idx >= _.len) return null;
        return _.buf[idx];
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    ~init() {
        if (_.buf.len > 0) {
            unsafe {
                _.alloc.free(_.buf);
            }
            _.buf = _.buf[0..0];
        }
        _.len = 0;
    }
}
