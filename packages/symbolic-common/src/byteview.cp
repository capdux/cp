// ByteView: zero-copy or owned read-only binary buffer view with mmap/file-open support
// (port of symbolic-common/src/byteview.rs).
const std = @import("std");
import { SymbolicCommonError } from "./types.cp";

/// Memory access pattern hints for `ByteView.hint` (maps to POSIX `madvise(2)`).
pub enum AccessPattern {
    normal,
    random,
    sequential,
    will_need,
    dont_need,

    pub fn toMadviseFlag(): u32 {
        if (_ == AccessPattern.random) { return std.os.linux.MADV.RANDOM; }
        if (_ == AccessPattern.sequential) { return std.os.linux.MADV.SEQUENTIAL; }
        if (_ == AccessPattern.will_need) { return std.os.linux.MADV.WILLNEED; }
        if (_ == AccessPattern.dont_need) { return std.os.linux.MADV.DONTNEED; }
        return std.os.linux.MADV.NORMAL;
    }
}

/// Backing storage strategy for a `ByteView`.
pub enum ByteViewBacking {
    borrowed,
    owned,
    mapped,
}

/// A smart read-only byte slice that abstracts over borrowed slices, heap-owned buffers,
/// and memory-mapped files (matching `symbolic_common::ByteView`).
pub struct ByteView {
    data: []const u8,
    backing: ByteViewBacking,
    owned_buf: ([]u8)?,
    mapped_ptr: usize,
    mapped_len: usize,

    /// Construct an empty `ByteView`.
    pub static fn empty(): ByteView {
        return ByteView {
            data: "",
            backing: ByteViewBacking.borrowed,
            owned_buf: null,
            mapped_ptr: 0,
            mapped_len: 0,
        };
    }

    /// Construct a `ByteView` borrowing an existing byte slice without copying.
    pub static fn fromSlice(buf: []const u8): ByteView {
        return ByteView {
            data: buf,
            backing: ByteViewBacking.borrowed,
            owned_buf: null,
            mapped_ptr: 0,
            mapped_len: 0,
        };
    }

    /// Construct a `ByteView` taking ownership of an allocated byte buffer.
    pub static fn fromOwned(buf: []u8): ByteView {
        return ByteView {
            data: buf,
            backing: ByteViewBacking.owned,
            owned_buf: buf,
            mapped_ptr: 0,
            mapped_len: 0,
        };
    }

    /// Construct a `ByteView` by cloning `slice` into heap memory.
    pub static fn copyFromSlice(alloc: std.mem.Allocator, slice: []const u8): !ByteView {
        const buf = try unsafe { alloc.dupe(u8, slice) };
        return ByteView.fromOwned(buf);
    }

    /// Open a file from disk and map or read its contents into a `ByteView`.
    pub static fn open(alloc: std.mem.Allocator, path: []const u8): !ByteView {
        if (path.len >= 4095) {
            return SymbolicCommonError.InvalidPath;
        }
        let zbuf: [4096]u8 = undefined;
        @memcpy(zbuf[0..path.len], path);
        zbuf[path.len] = 0;

        const open_flags: std.os.linux.O = .{
            .ACCMODE = .RDONLY,
            .CLOEXEC = true,
        };
        const fd_rc = std.os.linux.open(zbuf[0..path.len :0].ptr, open_flags, 0);
        if (std.os.linux.errno(fd_rc) != .SUCCESS) {
            return SymbolicCommonError.IoFailure;
        }
        const fd: i32 = @intCast(fd_rc);
        defer {
            * = std.os.linux.close(fd);
        }

        let stx: std.os.linux.Statx = std.mem.zeroes(std.os.linux.Statx);
        let empty_z: [1]u8 = [0];
        const st_rc = std.os.linux.statx(
            fd,
            empty_z[0..0 :0].ptr,
            std.os.linux.AT.EMPTY_PATH,
            std.os.linux.STATX.BASIC_STATS,
            &stx,
        );
        if (std.os.linux.errno(st_rc) != .SUCCESS) {
            return SymbolicCommonError.IoFailure;
        }

        const file_size: usize = @intCast(stx.size);
        if (file_size == 0) {
            return ByteView.empty();
        }

        let buf = try unsafe { alloc.alloc(u8, file_size) };
        errdefer { unsafe { alloc.free(buf); } }
        let total: usize = 0;
        while (total < file_size) {
            const n_rc = std.os.linux.read(fd, buf[total..].ptr, file_size - total);
            const e = std.os.linux.errno(n_rc);
            if (e == .INTR) {
                continue;
            }
            if (e != .SUCCESS) {
                return SymbolicCommonError.IoFailure;
            }
            if (n_rc == 0) {
                break;
            }
            total += n_rc;
        }

        if (total < file_size) {
            const trimmed = try unsafe { alloc.dupe(u8, buf[0..total]) };
            unsafe { alloc.free(buf); }
            return ByteView.fromOwned(trimmed);
        }
        return ByteView.fromOwned(buf);
    }

    /// Returns the backing storage kind (`borrowed`, `owned`, or `mapped`).
    pub fn backingKind(): ByteViewBacking {
        return _.backing;
    }

    /// Returns the underlying byte slice.
    pub fn asSlice(): []const u8 {
        return _.data;
    }

    /// Returns the number of bytes in this view.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Returns `true` if this view contains zero bytes.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Returns the byte at `index`, or `null` if out of bounds.
    pub fn byteAt(index: usize): u8? {
        if (index >= _.data.len) {
            return null;
        }
        return _.data[index];
    }

    /// Returns a borrowed sub-view for `[start..end]`, clamped to bounds.
    pub fn subslice(start: usize, end: usize): ByteView {
        const s = if (start > _.data.len) _.data.len else start;
        const e = if (end > _.data.len) _.data.len else (if (end < s) s else end);
        return ByteView.fromSlice(_.data[s..e]);
    }

    /// Returns `true` if this view starts with `prefix`.
    pub fn hasPrefix(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.data, prefix);
    }

    /// Returns `true` if this view equals `other` byte-for-byte.
    pub fn eql(other: ByteView): bool {
        return std.mem.eql(u8, _.data, other.data);
    }

    /// Provide an OS memory access pattern hint (no-op for non-mapped buffers).
    pub fn hint(pattern: AccessPattern): !void {
        if (_.backing != ByteViewBacking.mapped || _.mapped_len == 0) {
            return;
        }
        let rc: usize = 0;
        unsafe {
            const ptr: [*]align(4096) u8 = @ptrFromInt(_.mapped_ptr);
            rc = std.os.linux.madvise(ptr, _.mapped_len, pattern.toMadviseFlag());
        }
        if (std.os.linux.errno(rc) != .SUCCESS) {
            return SymbolicCommonError.IoFailure;
        }
    }

    /// Release owned memory if this `ByteView` owns its buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.backing == ByteViewBacking.owned) {
            if (ob := _.owned_buf) {
                unsafe { alloc.free(ob); }
            }
            _.owned_buf = null;
        }
        _.data = "";
        _.backing = ByteViewBacking.borrowed;
    }
}
