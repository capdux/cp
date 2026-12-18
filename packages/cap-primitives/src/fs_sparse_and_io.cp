// Vectored I/O slices, positional cursor, and sparse-file data/hole region tracking.
const std = @import("std");
import { CapIoError } from "./errors.cp";

/// Immutable scatter/gather I/O buffer slice (`IoSlice`).
pub struct IoSlice {
    ptr: []const u8;

    pub static fn init(buf: []const u8): IoSlice {
        return .{ .ptr = buf };
    }

    pub fn len(): usize {
        return _.ptr.len;
    }

    pub fn asSlice(): []const u8 {
        return _.ptr;
    }

    pub fn advance(*_, n: usize) {
        if (n >= _.ptr.len) {
            _.ptr = _.ptr[_.ptr.len..];
        } else {
            _.ptr = _.ptr[n..];
        }
    }
}

/// Mutable scatter/gather I/O buffer slice (`IoSliceMut`).
pub struct IoSliceMut {
    ptr: []u8;

    pub static fn init(buf: []u8): IoSliceMut {
        return .{ .ptr = buf };
    }

    pub fn len(): usize {
        return _.ptr.len;
    }

    pub fn asSlice(): []u8 {
        return _.ptr;
    }

    pub fn advance(*_, n: usize) {
        if (n >= _.ptr.len) {
            _.ptr = _.ptr[_.ptr.len..];
        } else {
            _.ptr = _.ptr[n..];
        }
    }
}

/// Compute total byte length across a list of `IoSlice` buffers.
pub fn totalIoSliceLen(slices: []const IoSlice): usize {
    let total: usize = 0;
    let i: usize = 0;
    while (i < slices.len) {
        total += slices[i].len();
        i += 1;
    }
    return total;
}

/// Scatter bytes from `src` into multiple `IoSliceMut` buffers, returning bytes copied.
pub fn scatterCopy(src: []const u8, dsts: []IoSliceMut): usize {
    let copied: usize = 0;
    let i: usize = 0;
    while (i < dsts.len && copied < src.len) {
        const dst = dsts[i].asSlice();
        const avail = src.len - copied;
        const n = @min(avail, dst.len);
        if (n > 0) {
            @memcpy(dst[0..n], src[copied..copied + n]);
            copied += n;
        }
        i += 1;
    }
    return copied;
}

/// Gather bytes from multiple `IoSlice` buffers into `dst`, returning bytes copied.
pub fn gatherCopy(srcs: []const IoSlice, dst: []u8): usize {
    let copied: usize = 0;
    let i: usize = 0;
    while (i < srcs.len && copied < dst.len) {
        const src = srcs[i].asSlice();
        const avail = dst.len - copied;
        const n = @min(avail, src.len);
        if (n > 0) {
            @memcpy(dst[copied..copied + n], src[0..n]);
            copied += n;
        }
        i += 1;
    }
    return copied;
}

/// Seek origin matching `std::io::SeekFrom`.
pub const SeekFrom = union(enum) {
    start: u64,
    end: i64,
    current: i64,
};

/// In-memory byte cursor supporting `read`, `write`, `pread`, `pwrite`, and `seek`.
pub struct MemoryCursor {
    allocator: std.mem.Allocator;
    data: std.ArrayListUnmanaged(u8);
    pos: u64;

    pub static fn init(allocator: std.mem.Allocator): MemoryCursor {
        return .{
            .allocator = allocator,
            .data = .empty,
            .pos = 0,
        };
    }

    pub fn deinit(*_) {
        _.data.deinit(_.allocator);
    }

    pub fn len(): u64 {
        return @intCast(_.data.items.len);
    }

    pub fn position(): u64 {
        return _.pos;
    }

    pub fn asSlice(): []const u8 {
        return _.data.items;
    }

    pub fn seek(*_, from_pos: SeekFrom): u64! {
        const base: i128 = switch (from_pos) {
            .start => |v| @as(i128, v),
            .end => |d| @as(i128, @intCast(_.data.items.len)) + @as(i128, d),
            .current => |d| @as(i128, _.pos) + @as(i128, d),
        };
        if (base < 0) {
            return CapIoError.InvalidInput;
        }
        _.pos = @intCast(base);
        return _.pos;
    }

    pub fn pread(buf: []u8, offset: u64): usize {
        if (offset >= _.data.items.len) {
            return 0;
        }
        const off: usize = @intCast(offset);
        const avail = _.data.items.len - off;
        const n = @min(avail, buf.len);
        @memcpy(buf[0..n], _.data.items[off..off + n]);
        return n;
    }

    pub fn read(*_, buf: []u8): usize {
        const n = _.pread(buf, _.pos);
        _.pos += @as(u64, @intCast(n));
        return n;
    }

    pub fn pwrite(*_, bytes: []const u8, offset: u64): usize! {
        const end_u64 = offset + @as(u64, @intCast(bytes.len));
        const end: usize = @intCast(end_u64);
        if (end > _.data.items.len) {
            const old_len = _.data.items.len;
            try _.data.resize(_.allocator, end);
            @memset(_.data.items[old_len..end], 0);
        }
        const off: usize = @intCast(offset);
        @memcpy(_.data.items[off..off + bytes.len], bytes);
        return bytes.len;
    }

    pub fn write(*_, bytes: []const u8): usize! {
        const n = try _.pwrite(bytes, _.pos);
        _.pos += @as(u64, @intCast(n));
        return n;
    }

    pub fn setLen(*_, new_len: u64): void! {
        const target: usize = @intCast(new_len);
        const old_len = _.data.items.len;
        try _.data.resize(_.allocator, target);
        if (target > old_len) {
            @memset(_.data.items[old_len..target], 0);
        }
    }
}

/// Kind of region in a sparse file (`SEEK_DATA` / `SEEK_HOLE` model).
pub const SparseRegionKind = enum(u8) {
    data,
    hole,
};

pub struct SparseRegion {
    offset: u64;
    len: u64;
    kind: SparseRegionKind;
}

/// Scan a byte buffer into alternating `data` and `hole` regions of at least `min_hole_len` zero bytes.
pub fn scanSparseRegions(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    min_hole_len: usize,
): std.ArrayListUnmanaged(SparseRegion)! {
    let out: std.ArrayListUnmanaged(SparseRegion) = .empty;
    errdefer out.deinit(allocator);

    const threshold = if (min_hole_len == 0) 64 else min_hole_len;
    let i: usize = 0;
    let data_start: usize = 0;

    while (i < bytes.len) {
        if (bytes[i] == 0) {
            let z_end = i;
            while (z_end < bytes.len && bytes[z_end] == 0) {
                z_end += 1;
            }
            const z_len = z_end - i;
            if (z_len >= threshold) {
                if (i > data_start) {
                    try out.append(allocator, .{
                        .offset = @intCast(data_start),
                        .len = @intCast(i - data_start),
                        .kind = .data,
                    });
                }
                try out.append(allocator, .{
                    .offset = @intCast(i),
                    .len = @intCast(z_len),
                    .kind = .hole,
                });
                i = z_end;
                data_start = z_end;
                continue;
            }
            i = z_end;
        } else {
            i += 1;
        }
    }

    if (data_start < bytes.len) {
        try out.append(allocator, .{
            .offset = @intCast(data_start),
            .len = @intCast(bytes.len - data_start),
            .kind = .data,
        });
    }
    return out;
}
