// Legacy `(&mut [u8], usize)` generator primitives mirroring crates.io/cookie-factory@0.3.3 `src/gen.rs`.
// Provides direct offset-tracked buffer writers (`setBeU*`, `setLeU*`, `genSlice`, `genSkip`,
// `genAlign`, `genAtOffset`, `genCond`, `genManyRef`, and `legacyWrap`).
const std = @import("std");
import { GenError, SliceWriter } from "./io_compat.cp";
import { WriteContext } from "./internal.cp";

/// Legacy `(buf, offset)` state pair mirroring cookie-factory 0.2 `(&mut [u8], usize)`.
pub struct LegacyBuf {
    pub buf: []u8,
    pub offset: usize,

    /// Create a `LegacyBuf` starting at offset 0.
    pub static fn init(buf: []u8): LegacyBuf {
        return LegacyBuf { buf: buf, offset: 0 };
    }

    /// Create a `LegacyBuf` starting at an explicit `offset`.
    pub static fn initAt(buf: []u8, offset: usize): LegacyBuf {
        return LegacyBuf { buf: buf, offset: offset };
    }

    /// Return remaining unwritten capacity.
    pub fn remaining(): usize {
        if (_.offset >= _.buf.len) return 0;
        return _.buf.len - _.offset;
    }

    /// Return the slice written so far (`buf[0..offset]`).
    pub fn written(): []const u8 {
        const n = @min(_.offset, _.buf.len);
        return _.buf[0..n];
    }
}

/// Wrap a modern `cookie-factory` serializer so it operates on a `LegacyBuf` `(buf, offset)` pair.
pub fn legacyWrap(serializer: anytype, input: LegacyBuf): GenError!LegacyBuf {
    if (input.offset > input.buf.len) {
        return GenError.InvalidOffset;
    }
    let ctx = WriteContext(SliceWriter).from(SliceWriter.init(input.buf[input.offset..]));
    try serializer.apply(&ctx);
    return LegacyBuf {
        buf: input.buf,
        offset: input.offset + @as(usize, @intCast(ctx.position)),
    };
}

/// Write a `u8` in big-endian order at `x.offset`.
pub fn setBeU8(x: LegacyBuf, v: u8): GenError!LegacyBuf {
    if (x.offset + 1 > x.buf.len) return GenError.BufferTooSmall;
    let b = x.buf;
    b[x.offset] = v;
    return LegacyBuf { buf: b, offset: x.offset + 1 };
}

/// Write a `u16` in big-endian order at `x.offset`.
pub fn setBeU16(x: LegacyBuf, v: u16): GenError!LegacyBuf {
    if (x.offset + 2 > x.buf.len) return GenError.BufferTooSmall;
    std.mem.writeInt(u16, x.buf[x.offset..][0..2], v, .big);
    return LegacyBuf { buf: x.buf, offset: x.offset + 2 };
}

/// Write a 24-bit unsigned integer in big-endian order at `x.offset`.
pub fn setBeU24(x: LegacyBuf, v: u32): GenError!LegacyBuf {
    if (x.offset + 3 > x.buf.len) return GenError.BufferTooSmall;
    let b = x.buf;
    b[x.offset] = @as(u8, @truncate(v >> 16));
    b[x.offset + 1] = @as(u8, @truncate(v >> 8));
    b[x.offset + 2] = @as(u8, @truncate(v));
    return LegacyBuf { buf: b, offset: x.offset + 3 };
}

/// Write a `u32` in big-endian order at `x.offset`.
pub fn setBeU32(x: LegacyBuf, v: u32): GenError!LegacyBuf {
    if (x.offset + 4 > x.buf.len) return GenError.BufferTooSmall;
    std.mem.writeInt(u32, x.buf[x.offset..][0..4], v, .big);
    return LegacyBuf { buf: x.buf, offset: x.offset + 4 };
}

/// Write a `u64` in big-endian order at `x.offset`.
pub fn setBeU64(x: LegacyBuf, v: u64): GenError!LegacyBuf {
    if (x.offset + 8 > x.buf.len) return GenError.BufferTooSmall;
    std.mem.writeInt(u64, x.buf[x.offset..][0..8], v, .big);
    return LegacyBuf { buf: x.buf, offset: x.offset + 8 };
}

/// Write a `u8` in little-endian order at `x.offset`.
pub fn setLeU8(x: LegacyBuf, v: u8): GenError!LegacyBuf {
    return setBeU8(x, v);
}

/// Write a `u16` in little-endian order at `x.offset`.
pub fn setLeU16(x: LegacyBuf, v: u16): GenError!LegacyBuf {
    if (x.offset + 2 > x.buf.len) return GenError.BufferTooSmall;
    std.mem.writeInt(u16, x.buf[x.offset..][0..2], v, .little);
    return LegacyBuf { buf: x.buf, offset: x.offset + 2 };
}

/// Write a 24-bit unsigned integer in little-endian order at `x.offset`.
pub fn setLeU24(x: LegacyBuf, v: u32): GenError!LegacyBuf {
    if (x.offset + 3 > x.buf.len) return GenError.BufferTooSmall;
    let b = x.buf;
    b[x.offset] = @as(u8, @truncate(v));
    b[x.offset + 1] = @as(u8, @truncate(v >> 8));
    b[x.offset + 2] = @as(u8, @truncate(v >> 16));
    return LegacyBuf { buf: b, offset: x.offset + 3 };
}

/// Write a `u32` in little-endian order at `x.offset`.
pub fn setLeU32(x: LegacyBuf, v: u32): GenError!LegacyBuf {
    if (x.offset + 4 > x.buf.len) return GenError.BufferTooSmall;
    std.mem.writeInt(u32, x.buf[x.offset..][0..4], v, .little);
    return LegacyBuf { buf: x.buf, offset: x.offset + 4 };
}

/// Write a `u64` in little-endian order at `x.offset`.
pub fn setLeU64(x: LegacyBuf, v: u64): GenError!LegacyBuf {
    if (x.offset + 8 > x.buf.len) return GenError.BufferTooSmall;
    std.mem.writeInt(u64, x.buf[x.offset..][0..8], v, .little);
    return LegacyBuf { buf: x.buf, offset: x.offset + 8 };
}

/// Write an `i8` in big-endian order at `x.offset`.
pub fn setBeI8(x: LegacyBuf, v: i8): GenError!LegacyBuf {
    return setBeU8(x, @as(u8, @bitCast(v)));
}

/// Write an `i16` in big-endian order at `x.offset`.
pub fn setBeI16(x: LegacyBuf, v: i16): GenError!LegacyBuf {
    return setBeU16(x, @as(u16, @bitCast(v)));
}

/// Write an `i32` in big-endian order at `x.offset`.
pub fn setBeI32(x: LegacyBuf, v: i32): GenError!LegacyBuf {
    return setBeU32(x, @as(u32, @bitCast(v)));
}

/// Write an `i64` in big-endian order at `x.offset`.
pub fn setBeI64(x: LegacyBuf, v: i64): GenError!LegacyBuf {
    return setBeU64(x, @as(u64, @bitCast(v)));
}

/// Write an `i8` in little-endian order at `x.offset`.
pub fn setLeI8(x: LegacyBuf, v: i8): GenError!LegacyBuf {
    return setLeU8(x, @as(u8, @bitCast(v)));
}

/// Write an `i16` in little-endian order at `x.offset`.
pub fn setLeI16(x: LegacyBuf, v: i16): GenError!LegacyBuf {
    return setLeU16(x, @as(u16, @bitCast(v)));
}

/// Write an `i32` in little-endian order at `x.offset`.
pub fn setLeI32(x: LegacyBuf, v: i32): GenError!LegacyBuf {
    return setLeU32(x, @as(u32, @bitCast(v)));
}

/// Write an `i64` in little-endian order at `x.offset`.
pub fn setLeI64(x: LegacyBuf, v: i64): GenError!LegacyBuf {
    return setLeU64(x, @as(u64, @bitCast(v)));
}

/// Write an `f32` in big-endian IEEE-754 order at `x.offset`.
pub fn setBeF32(x: LegacyBuf, v: f32): GenError!LegacyBuf {
    return setBeU32(x, @as(u32, @bitCast(v)));
}

/// Write an `f64` in big-endian IEEE-754 order at `x.offset`.
pub fn setBeF64(x: LegacyBuf, v: f64): GenError!LegacyBuf {
    return setBeU64(x, @as(u64, @bitCast(v)));
}

/// Write an `f32` in little-endian IEEE-754 order at `x.offset`.
pub fn setLeF32(x: LegacyBuf, v: f32): GenError!LegacyBuf {
    return setLeU32(x, @as(u32, @bitCast(v)));
}

/// Write an `f64` in little-endian IEEE-754 order at `x.offset`.
pub fn setLeF64(x: LegacyBuf, v: f64): GenError!LegacyBuf {
    return setLeU64(x, @as(u64, @bitCast(v)));
}

/// Copy byte slice `data` into `x` at `x.offset` (mirrors `gen_slice!`).
pub fn genSlice(x: LegacyBuf, data: []const u8): GenError!LegacyBuf {
    if (x.offset + data.len > x.buf.len) return GenError.BufferTooSmall;
    if (data.len > 0) {
        @memcpy(x.buf[x.offset .. x.offset + data.len], data);
    }
    return LegacyBuf { buf: x.buf, offset: x.offset + data.len };
}

/// Copy `len` bytes from `data` into `x` at `x.offset` (mirrors `gen_copy!`).
pub fn genCopy(x: LegacyBuf, data: []const u8, len: usize): GenError!LegacyBuf {
    if (len > data.len || x.offset + len > x.buf.len) return GenError.BufferTooSmall;
    if (len > 0) {
        @memcpy(x.buf[x.offset .. x.offset + len], data[0..len]);
    }
    return LegacyBuf { buf: x.buf, offset: x.offset + len };
}

/// Advance `x.offset` by `len` bytes without modifying buffer contents (mirrors `gen_skip!`).
pub fn genSkip(x: LegacyBuf, len: usize): GenError!LegacyBuf {
    if (x.offset + len > x.buf.len) return GenError.BufferTooSmall;
    return LegacyBuf { buf: x.buf, offset: x.offset + len };
}

/// Zero-pad `x` until `x.offset` is aligned to a multiple of `align_to` (mirrors `gen_align!`).
pub fn genAlign(x: LegacyBuf, align_to: usize): GenError!LegacyBuf {
    if (align_to == 0) return x;
    const rem = x.offset % align_to;
    if (rem == 0) return x;
    const pad = align_to - rem;
    if (x.offset + pad > x.buf.len) return GenError.BufferTooSmall;
    @memset(x.buf[x.offset .. x.offset + pad], 0);
    return LegacyBuf { buf: x.buf, offset: x.offset + pad };
}

/// Write using `serializer` at an explicit byte `target_offset`, then restore `x.offset`
/// (mirrors `gen_at_offset!`).
pub fn genAtOffset(x: LegacyBuf, target_offset: usize, serializer: anytype): GenError!LegacyBuf {
    if (target_offset > x.buf.len) return GenError.InvalidOffset;
    * = try legacyWrap(serializer, LegacyBuf.initAt(x.buf, target_offset));
    return x;
}

/// Conditionally apply `serializer` to `x` if `condition` is `true` (mirrors `gen_cond!`).
pub fn genCond(x: LegacyBuf, condition: bool, serializer: anytype): GenError!LegacyBuf {
    if (!condition) return x;
    return legacyWrap(serializer, x);
}

/// Apply `generator(item)` to every item in `items`, threading `LegacyBuf` (mirrors `gen_many_ref!`).
pub fn genManyRef(comptime E: type, x: LegacyBuf, items: []const E, generator: anytype): GenError!LegacyBuf {
    let cur = x;
    for (i of 0..items.len) {
        cur = try legacyWrap(generator(items[i]), cur);
    }
    return cur;
}
