import { clampIsize } from "./codec.cp";
const std = @import("std");

pub error TypedArrayError {
    RangeError,
    ByteOffsetOutOfRange,
    UnalignedByteOffset,
    UnalignedByteLength,
    OutOfBounds,
    TooLarge,
    OutOfMemory,
}

pub struct SubarrayRange {
    pub start: usize,
    pub length: usize,
}

pub fn normalizeSubarrayRange(total_len: usize, start_arg: isize?, end_arg: isize?): SubarrayRange {
    const len_i: isize = @intCast(total_len);
    let s: isize = start_arg ?? 0;
    let e: isize = end_arg ?? len_i;
    if (s < 0) {
        s = len_i + s;
    }
    if (e < 0) {
        e = len_i + e;
    }
    s = clampIsize(s, 0, len_i);
    e = clampIsize(e, 0, len_i);
    const out_len: isize = if (e > s) e - s else 0;
    return SubarrayRange{
        .start = @intCast(s),
        .length = @intCast(out_len),
    };
}

pub struct ArrayBuffer {
    pub byteLength: usize,
    pub bytes: []u8,
    allocator: std.mem.Allocator,
    owns_memory: bool,

    pub fn init(allocator: std.mem.Allocator, byte_length: usize): !ArrayBuffer {
        const buf = unsafe { allocator.alloc(u8, byte_length) } catch return TypedArrayError.OutOfMemory;
        @memset(buf, 0);
        return ArrayBuffer{
            .byteLength = byte_length,
            .bytes = buf,
            .allocator = allocator,
            .owns_memory = true,
        };
    }

    pub static fn fromBytes(allocator: std.mem.Allocator, src: []const u8): !ArrayBuffer {
        const buf = unsafe { allocator.alloc(u8, src.len) } catch return TypedArrayError.OutOfMemory;
        @memcpy(buf, src);
        return ArrayBuffer{
            .byteLength = src.len,
            .bytes = buf,
            .allocator = allocator,
            .owns_memory = true,
        };
    }

    pub static fn wrapSlice(allocator: std.mem.Allocator, backing: []u8): ArrayBuffer {
        return ArrayBuffer{
            .byteLength = backing.len,
            .bytes = backing,
            .allocator = allocator,
            .owns_memory = false,
        };
    }

    pub fn slice(allocator: std.mem.Allocator, start_arg: isize?, end_arg: isize?): !ArrayBuffer {
        const r = normalizeSubarrayRange(_.byteLength, start_arg, end_arg);
        return ArrayBuffer.fromBytes(allocator, _.bytes[r.start .. r.start + r.length]);
    }

    pub fn deinit(*_) {
        if (_.owns_memory and _.bytes.len > 0) {
            unsafe { _.allocator.free(_.bytes); }
        }
        _.bytes = &.{};
        _.byteLength = 0;
        _.owns_memory = false;
    }
}
