// packages/no-std-io2/src/binary.cp — Endian-aware binary Read/Write helpers & varint codecs over AnyReader/AnyWriter
const std = @import("std");
import {
    IoError,
    ErrorKind,
    UnitResult,
    SizeResult,
} from "./error.cp";
import {
    AnyReader,
    AnyWriter,
} from "./traits.cp";

/// Generic binary read result for fixed-size scalar types.
pub struct BinU8Result {
    pub value: u8,
    pub err: IoError?,
    pub static fn ok(v: u8): BinU8Result { return BinU8Result { value: v, err: null }; }
    pub static fn fail(e: IoError): BinU8Result { return BinU8Result { value: 0, err: e }; }
    pub fn isOk(): bool { return _.err == null; }
}

pub struct BinU16Result {
    pub value: u16,
    pub err: IoError?,
    pub static fn ok(v: u16): BinU16Result { return BinU16Result { value: v, err: null }; }
    pub static fn fail(e: IoError): BinU16Result { return BinU16Result { value: 0, err: e }; }
    pub fn isOk(): bool { return _.err == null; }
}

pub struct BinU32Result {
    pub value: u32,
    pub err: IoError?,
    pub static fn ok(v: u32): BinU32Result { return BinU32Result { value: v, err: null }; }
    pub static fn fail(e: IoError): BinU32Result { return BinU32Result { value: 0, err: e }; }
    pub fn isOk(): bool { return _.err == null; }
}

pub struct BinU64Result {
    pub value: u64,
    pub err: IoError?,
    pub static fn ok(v: u64): BinU64Result { return BinU64Result { value: v, err: null }; }
    pub static fn fail(e: IoError): BinU64Result { return BinU64Result { value: 0, err: e }; }
    pub fn isOk(): bool { return _.err == null; }
}

pub struct BinF32Result {
    pub value: f32,
    pub err: IoError?,
    pub static fn ok(v: f32): BinF32Result { return BinF32Result { value: v, err: null }; }
    pub static fn fail(e: IoError): BinF32Result { return BinF32Result { value: 0.0, err: e }; }
    pub fn isOk(): bool { return _.err == null; }
}

pub struct BinF64Result {
    pub value: f64,
    pub err: IoError?,
    pub static fn ok(v: f64): BinF64Result { return BinF64Result { value: v, err: null }; }
    pub static fn fail(e: IoError): BinF64Result { return BinF64Result { value: 0.0, err: e }; }
    pub fn isOk(): bool { return _.err == null; }
}

/// Read a single unsigned byte.
pub fn readU8(r: AnyReader): BinU8Result {
    let b: [1]u8 = std.mem.zeroes([1]u8);
    const res = r.readExact(b[0..]);
    if (err := res.err) return BinU8Result.fail(err);
    return BinU8Result.ok(b[0]);
}

/// Write a single unsigned byte.
pub fn writeU8(w: AnyWriter, v: u8): UnitResult {
    const b: [1]u8 = [v];
    return w.writeAll(b[0..]);
}

/// Read a little-endian `u16`.
pub fn readU16Le(r: AnyReader): BinU16Result {
    let b: [2]u8 = std.mem.zeroes([2]u8);
    const res = r.readExact(b[0..]);
    if (err := res.err) return BinU16Result.fail(err);
    return BinU16Result.ok(std.mem.readInt(u16, &b, .little));
}

/// Read a big-endian `u16`.
pub fn readU16Be(r: AnyReader): BinU16Result {
    let b: [2]u8 = std.mem.zeroes([2]u8);
    const res = r.readExact(b[0..]);
    if (err := res.err) return BinU16Result.fail(err);
    return BinU16Result.ok(std.mem.readInt(u16, &b, .big));
}

/// Write a little-endian `u16`.
pub fn writeU16Le(w: AnyWriter, v: u16): UnitResult {
    let b: [2]u8 = std.mem.zeroes([2]u8);
    std.mem.writeInt(u16, &b, v, .little);
    return w.writeAll(b[0..]);
}

/// Write a big-endian `u16`.
pub fn writeU16Be(w: AnyWriter, v: u16): UnitResult {
    let b: [2]u8 = std.mem.zeroes([2]u8);
    std.mem.writeInt(u16, &b, v, .big);
    return w.writeAll(b[0..]);
}

/// Read a little-endian `u32`.
pub fn readU32Le(r: AnyReader): BinU32Result {
    let b: [4]u8 = std.mem.zeroes([4]u8);
    const res = r.readExact(b[0..]);
    if (err := res.err) return BinU32Result.fail(err);
    return BinU32Result.ok(std.mem.readInt(u32, &b, .little));
}

/// Read a big-endian `u32`.
pub fn readU32Be(r: AnyReader): BinU32Result {
    let b: [4]u8 = std.mem.zeroes([4]u8);
    const res = r.readExact(b[0..]);
    if (err := res.err) return BinU32Result.fail(err);
    return BinU32Result.ok(std.mem.readInt(u32, &b, .big));
}

/// Write a little-endian `u32`.
pub fn writeU32Le(w: AnyWriter, v: u32): UnitResult {
    let b: [4]u8 = std.mem.zeroes([4]u8);
    std.mem.writeInt(u32, &b, v, .little);
    return w.writeAll(b[0..]);
}

/// Write a big-endian `u32`.
pub fn writeU32Be(w: AnyWriter, v: u32): UnitResult {
    let b: [4]u8 = std.mem.zeroes([4]u8);
    std.mem.writeInt(u32, &b, v, .big);
    return w.writeAll(b[0..]);
}

/// Read a little-endian `u64`.
pub fn readU64Le(r: AnyReader): BinU64Result {
    let b: [8]u8 = std.mem.zeroes([8]u8);
    const res = r.readExact(b[0..]);
    if (err := res.err) return BinU64Result.fail(err);
    return BinU64Result.ok(std.mem.readInt(u64, &b, .little));
}

/// Read a big-endian `u64`.
pub fn readU64Be(r: AnyReader): BinU64Result {
    let b: [8]u8 = std.mem.zeroes([8]u8);
    const res = r.readExact(b[0..]);
    if (err := res.err) return BinU64Result.fail(err);
    return BinU64Result.ok(std.mem.readInt(u64, &b, .big));
}

/// Write a little-endian `u64`.
pub fn writeU64Le(w: AnyWriter, v: u64): UnitResult {
    let b: [8]u8 = std.mem.zeroes([8]u8);
    std.mem.writeInt(u64, &b, v, .little);
    return w.writeAll(b[0..]);
}

/// Write a big-endian `u64`.
pub fn writeU64Be(w: AnyWriter, v: u64): UnitResult {
    let b: [8]u8 = std.mem.zeroes([8]u8);
    std.mem.writeInt(u64, &b, v, .big);
    return w.writeAll(b[0..]);
}

/// Read a little-endian IEEE 754 `f32`.
pub fn readF32Le(r: AnyReader): BinF32Result {
    const bits = readU32Le(r);
    if (err := bits.err) return BinF32Result.fail(err);
    return BinF32Result.ok(@bitCast(bits.value));
}

/// Read a big-endian IEEE 754 `f32`.
pub fn readF32Be(r: AnyReader): BinF32Result {
    const bits = readU32Be(r);
    if (err := bits.err) return BinF32Result.fail(err);
    return BinF32Result.ok(@bitCast(bits.value));
}

/// Write a little-endian IEEE 754 `f32`.
pub fn writeF32Le(w: AnyWriter, v: f32): UnitResult {
    return writeU32Le(w, @bitCast(v));
}

/// Write a big-endian IEEE 754 `f32`.
pub fn writeF32Be(w: AnyWriter, v: f32): UnitResult {
    return writeU32Be(w, @bitCast(v));
}

/// Read a little-endian IEEE 754 `f64`.
pub fn readF64Le(r: AnyReader): BinF64Result {
    const bits = readU64Le(r);
    if (err := bits.err) return BinF64Result.fail(err);
    return BinF64Result.ok(@bitCast(bits.value));
}

/// Read a big-endian IEEE 754 `f64`.
pub fn readF64Be(r: AnyReader): BinF64Result {
    const bits = readU64Be(r);
    if (err := bits.err) return BinF64Result.fail(err);
    return BinF64Result.ok(@bitCast(bits.value));
}

/// Write a little-endian IEEE 754 `f64`.
pub fn writeF64Le(w: AnyWriter, v: f64): UnitResult {
    return writeU64Le(w, @bitCast(v));
}

/// Write a big-endian IEEE 754 `f64`.
pub fn writeF64Be(w: AnyWriter, v: f64): UnitResult {
    return writeU64Be(w, @bitCast(v));
}

/// Write an unsigned LEB128 varint `u64`, returning number of bytes written.
pub fn writeVarintU64(w: AnyWriter, val: u64): SizeResult {
    let v = val;
    let buf: [10]u8 = std.mem.zeroes([10]u8);
    let len: usize = 0;
    while (true) {
        let byte: u8 = @intCast(v & 0x7F);
        v >>= 7;
        if (v != 0) {
            byte |= 0x80;
        }
        buf[len] = byte;
        len += 1;
        if (v == 0) break;
    }
    const res = w.writeAll(buf[0..len]);
    if (err := res.err) return SizeResult.fail(err);
    return SizeResult.ok(len);
}

/// Read an unsigned LEB128 varint `u64` (up to 10 bytes).
pub fn readVarintU64(r: AnyReader): BinU64Result {
    let acc: u64 = 0;
    let shift: u6 = 0;
    let count: usize = 0;
    while (count < 10) {
        const br = readU8(r);
        if (err := br.err) return BinU64Result.fail(err);
        const b = br.value;
        if (count == 9 and b > 1) {
            return BinU64Result.fail(IoError.new(.InvalidData, "varint overflow"));
        }
        acc |= @as(u64, b & 0x7F) << shift;
        if ((b & 0x80) == 0) {
            return BinU64Result.ok(acc);
        }
        if (shift < 63) {
            shift += 7;
        }
        count += 1;
    }
    return BinU64Result.fail(IoError.new(.InvalidData, "varint too long"));
}

/// Write a `u32` little-endian length-prefixed byte payload.
pub fn writeLengthPrefixed(w: AnyWriter, payload: []const u8): UnitResult {
    const hdr = writeU32Le(w, @intCast(payload.len));
    if (hdr.isErr()) return hdr;
    return w.writeAll(payload);
}

/// Read a `u32` little-endian length-prefixed byte payload into `out`,
/// enforcing `maxLen` to prevent unbounded allocation.
pub fn readLengthPrefixed(
    r: AnyReader,
    maxLen: usize,
    out: *std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
): SizeResult {
    const lenRes = readU32Le(r);
    if (err := lenRes.err) return SizeResult.fail(err);
    const n: usize = @intCast(lenRes.value);
    if (n > maxLen) {
        return SizeResult.fail(IoError.new(.InvalidData, "length-prefixed payload exceeds maxLen"));
    }
    const startLen = out.items.len;
    out.resize(allocator, startLen + n) catch {
        return SizeResult.failKind(.OutOfMemory);
    };
    const body = r.readExact(out.items[startLen..startLen + n]);
    if (err := body.err) {
        out.items.len = startLen;
        return SizeResult.fail(err);
    }
    return SizeResult.ok(n);
}

/// Read a NUL-terminated C string from `r` into `out` (excluding the trailing `\0`).
pub fn readCString(
    r: AnyReader,
    maxLen: usize,
    out: *std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
): SizeResult {
    let readCount: usize = 0;
    while (readCount <= maxLen) {
        const br = readU8(r);
        if (err := br.err) return SizeResult.fail(err);
        if (br.value == 0) return SizeResult.ok(readCount);
        if (readCount == maxLen) {
            return SizeResult.fail(IoError.new(.InvalidData, "C string exceeds maxLen"));
        }
        out.append(allocator, br.value) catch {
            return SizeResult.failKind(.OutOfMemory);
        };
        readCount += 1;
    }
    return SizeResult.failKind(.InvalidData);
}
