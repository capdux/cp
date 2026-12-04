// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Deprecated 0.7 compatibility shims (`zerocopy/src/deprecated.rs`) and legacy
// `@cap/zerocopy` cursor/endian thin wrappers preserved for backward compatibility.

import {
    BigEndian,
    LittleEndian,
    BigEndianU16,
    BigEndianU32,
    BigEndianU64,
    LittleEndianU16,
    LittleEndianU32,
    LittleEndianU64,
} from "./byteorder_unsigned.cp";
import { isAlignedTo, copyBytes } from "./util.cp";
import { u16SliceAsBytes, u32SliceAsBytes, u64SliceAsBytes } from "./into_bytes.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

// ============================================================================
// Zerocopy 0.7 Deprecated Compatibility Aliases (`src/deprecated.rs`)
// ============================================================================

/// Deprecated 0.7 spelling alias for `LittleEndianU16` (legacy `@cap/zerocopy` export).
pub type U16LE = LittleEndianU16;

/// Deprecated 0.7 spelling alias for `BigEndianU16` (legacy `@cap/zerocopy` export).
pub type U16BE = BigEndianU16;

/// Deprecated 0.7 spelling alias for `LittleEndianU32` (legacy `@cap/zerocopy` export).
pub type U32LE = LittleEndianU32;

/// Deprecated 0.7 spelling alias for `BigEndianU32` (legacy `@cap/zerocopy` export).
pub type U32BE = BigEndianU32;

/// Deprecated 0.7 spelling alias for `LittleEndianU64` (legacy `@cap/zerocopy` export).
pub type U64LE = LittleEndianU64;

/// Deprecated 0.7 spelling alias for `BigEndianU64` (legacy `@cap/zerocopy` export).
pub type U64BE = BigEndianU64;

/// Legacy split bytes struct (`head` + `tail`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitBytes {
    pub head: []const u8,
    pub tail: []const u8,
}

/// Legacy prefix `u16` parse result (`value` + `rest`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PrefixU16 {
    pub value: u16,
    pub rest: []const u8,
}

/// Legacy prefix `u32` parse result (`value` + `rest`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PrefixU32 {
    pub value: u32,
    pub rest: []const u8,
}

/// Legacy prefix `u64` parse result (`value` + `rest`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PrefixU64 {
    pub value: u64,
    pub rest: []const u8,
}

/// Legacy sequential byte reader cursor (`ByteCursor`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ByteCursor {
    pub pos: usize,
    pub total: usize,

    pub static fn new(total_len: usize): ByteCursor {
        return ByteCursor { pos: 0, total: total_len };
    }

    pub fn remaining(): usize {
        if (_.pos >= _.total) { return 0; }
        return _.total - _.pos;
    }

    pub fn reset(*_) { _.pos = 0; }

    pub fn seek(*_, offset: usize): bool {
        if (offset > _.total) { return false; }
        _.pos = offset;
        return true;
    }

    pub fn peekU8(buf: []const u8): u8? {
        if (_.pos + 1 > buf.len || _.pos + 1 > _.total) { return null; }
        return buf[_.pos];
    }

    pub fn nextU8(*_, buf: []u8): u8? {
        if (_.pos + 1 > buf.len || _.pos + 1 > _.total) { return null; }
        const v = buf[_.pos];
        _.pos = _.pos + 1;
        return v;
    }

    pub fn nextU16Le(*_, buf: []u8): u16? {
        if (_.pos + 2 > buf.len || _.pos + 2 > _.total) { return null; }
        const v = LittleEndianU16.fromBytes(buf[_.pos..(_.pos + 2)]);
        if (val := v) { _.pos = _.pos + 2; return val.get(); }
        return null;
    }

    pub fn nextU16Be(*_, buf: []u8): u16? {
        if (_.pos + 2 > buf.len || _.pos + 2 > _.total) { return null; }
        const v = BigEndianU16.fromBytes(buf[_.pos..(_.pos + 2)]);
        if (val := v) { _.pos = _.pos + 2; return val.get(); }
        return null;
    }

    pub fn nextU32Le(*_, buf: []u8): u32? {
        if (_.pos + 4 > buf.len || _.pos + 4 > _.total) { return null; }
        const v = LittleEndianU32.fromBytes(buf[_.pos..(_.pos + 4)]);
        if (val := v) { _.pos = _.pos + 4; return val.get(); }
        return null;
    }

    pub fn nextU32Be(*_, buf: []u8): u32? {
        if (_.pos + 4 > buf.len || _.pos + 4 > _.total) { return null; }
        const v = BigEndianU32.fromBytes(buf[_.pos..(_.pos + 4)]);
        if (val := v) { _.pos = _.pos + 4; return val.get(); }
        return null;
    }

    pub fn nextU64Le(*_, buf: []u8): u64? {
        if (_.pos + 8 > buf.len || _.pos + 8 > _.total) { return null; }
        const v = LittleEndianU64.fromBytes(buf[_.pos..(_.pos + 8)]);
        if (val := v) { _.pos = _.pos + 8; return val.get(); }
        return null;
    }

    pub fn nextU64Be(*_, buf: []u8): u64? {
        if (_.pos + 8 > buf.len || _.pos + 8 > _.total) { return null; }
        const v = BigEndianU64.fromBytes(buf[_.pos..(_.pos + 8)]);
        if (val := v) { _.pos = _.pos + 8; return val.get(); }
        return null;
    }

    pub fn nextI32Le(*_, buf: []u8): i32? {
        const raw = _.nextU32Le(buf);
        if (r := raw) {
            const res: i32 = @bitCast(r);
            return res;
        }
        return null;
    }

    pub fn nextF32Le(*_, buf: []const u8): f32? {
        if (_.pos + 4 > buf.len || _.pos + 4 > _.total) { return null; }
        const v = LittleEndianU32.fromBytes(buf[_.pos..(_.pos + 4)]);
        if (val := v) {
            _.pos = _.pos + 4;
            const res: f32 = @bitCast(val.get());
            return res;
        }
        return null;
    }

    pub fn nextF64Le(*_, buf: []const u8): f64? {
        if (_.pos + 8 > buf.len || _.pos + 8 > _.total) { return null; }
        const v = LittleEndianU64.fromBytes(buf[_.pos..(_.pos + 8)]);
        if (val := v) {
            _.pos = _.pos + 8;
            const res: f64 = @bitCast(val.get());
            return res;
        }
        return null;
    }

    pub fn nextBytes(*_, buf: []const u8, n: usize): ([]const u8)? {
        if (_.pos + n > buf.len || _.pos + n > _.total) { return null; }
        const slice = buf[_.pos..(_.pos + n)];
        _.pos = _.pos + n;
        return slice;
    }

    pub fn skip(*_, n: usize): bool {
        if (_.pos + n > _.total) { return false; }
        _.pos = _.pos + n;
        return true;
    }
}

/// Legacy sequential byte writer cursor (`ByteWriterCursor`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ByteWriterCursor {
    pub pos: usize,
    pub cap: usize,

    pub static fn new(cap_len: usize): ByteWriterCursor {
        return ByteWriterCursor { pos: 0, cap: cap_len };
    }

    pub fn written(): usize { return _.pos; }

    pub fn remaining(): usize {
        if (_.pos >= _.cap) { return 0; }
        return _.cap - _.pos;
    }

    pub fn reset(*_) { _.pos = 0; }

    pub fn putU8(*_, out: []u8, v: u8): bool {
        if (_.pos + 1 > out.len || _.pos + 1 > _.cap) { return false; }
        out[_.pos] = v;
        _.pos = _.pos + 1;
        return true;
    }

    pub fn putU16Le(*_, out: []u8, v: u16): bool {
        if (_.pos + 2 > out.len || _.pos + 2 > _.cap) { return false; }
        const b = LittleEndianU16.new(v).toBytes();
        out[_.pos] = b[0];
        out[_.pos + 1] = b[1];
        _.pos = _.pos + 2;
        return true;
    }

    pub fn putU16Be(*_, out: []u8, v: u16): bool {
        if (_.pos + 2 > out.len || _.pos + 2 > _.cap) { return false; }
        const b = BigEndianU16.new(v).toBytes();
        out[_.pos] = b[0];
        out[_.pos + 1] = b[1];
        _.pos = _.pos + 2;
        return true;
    }

    pub fn putU32Le(*_, out: []u8, v: u32): bool {
        if (_.pos + 4 > out.len || _.pos + 4 > _.cap) { return false; }
        const b = LittleEndianU32.new(v).toBytes();
        let i: usize = 0;
        while (i < 4) : (i += 1) { out[_.pos + i] = b[i]; }
        _.pos = _.pos + 4;
        return true;
    }

    pub fn putU32Be(*_, out: []u8, v: u32): bool {
        if (_.pos + 4 > out.len || _.pos + 4 > _.cap) { return false; }
        const b = BigEndianU32.new(v).toBytes();
        let i: usize = 0;
        while (i < 4) : (i += 1) { out[_.pos + i] = b[i]; }
        _.pos = _.pos + 4;
        return true;
    }

    pub fn putU64Le(*_, out: []u8, v: u64): bool {
        if (_.pos + 8 > out.len || _.pos + 8 > _.cap) { return false; }
        const b = LittleEndianU64.new(v).toBytes();
        let i: usize = 0;
        while (i < 8) : (i += 1) { out[_.pos + i] = b[i]; }
        _.pos = _.pos + 8;
        return true;
    }

    pub fn putU64Be(*_, out: []u8, v: u64): bool {
        if (_.pos + 8 > out.len || _.pos + 8 > _.cap) { return false; }
        const b = BigEndianU64.new(v).toBytes();
        let i: usize = 0;
        while (i < 8) : (i += 1) { out[_.pos + i] = b[i]; }
        _.pos = _.pos + 8;
        return true;
    }

    pub fn putI32Le(*_, out: []u8, v: i32): bool {
        const bits: u32 = @bitCast(v);
        return _.putU32Le(out, bits);
    }

    pub fn putF32Le(*_, out: []u8, v: f32): bool {
        const bits: u32 = @bitCast(v);
        return _.putU32Le(out, bits);
    }

    pub fn putF64Le(*_, out: []u8, v: f64): bool {
        const bits: u64 = @bitCast(v);
        return _.putU64Le(out, bits);
    }

    pub fn putBytes(*_, out: []u8, src: []const u8): bool {
        if (_.pos + src.len > out.len || _.pos + src.len > _.cap) { return false; }
        if (!copyBytes(out[_.pos..out.len], src)) { return false; }
        _.pos = _.pos + src.len;
        return true;
    }
}

/// Legacy alignment check helper (`isAlignedSlice`).
pub fn isAlignedSlice(byte_len: usize, elem_size: usize, addr: usize, align_req: usize): bool {
    if (elem_size == 0) { return false; }
    if ((byte_len % elem_size) != 0) { return false; }
    return isAlignedTo(addr, align_req);
}

/// Splits `n` bytes from the front of `buf`.
pub fn readFromPrefix(buf: []const u8, n: usize): SplitBytes? {
    if (buf.len < n) { return null; }
    return SplitBytes { head: buf[0..n], tail: buf[n..buf.len] };
}

/// Splits `n` bytes from the end of `buf`.
pub fn readFromSuffix(buf: []const u8, n: usize): SplitBytes? {
    if (buf.len < n) { return null; }
    const split = buf.len - n;
    return SplitBytes { head: buf[0..split], tail: buf[split..buf.len] };
}

pub fn readU16LeFromPrefix(buf: []const u8): PrefixU16? {
    if (v := LittleEndianU16.fromBytes(buf)) {
        return PrefixU16 { value: v.get(), rest: buf[2..buf.len] };
    }
    return null;
}

pub fn readU16BeFromPrefix(buf: []const u8): PrefixU16? {
    if (v := BigEndianU16.fromBytes(buf)) {
        return PrefixU16 { value: v.get(), rest: buf[2..buf.len] };
    }
    return null;
}

pub fn readU32LeFromPrefix(buf: []const u8): PrefixU32? {
    if (v := LittleEndianU32.fromBytes(buf)) {
        return PrefixU32 { value: v.get(), rest: buf[4..buf.len] };
    }
    return null;
}

pub fn readU32BeFromPrefix(buf: []const u8): PrefixU32? {
    if (v := BigEndianU32.fromBytes(buf)) {
        return PrefixU32 { value: v.get(), rest: buf[4..buf.len] };
    }
    return null;
}

pub fn readU64LeFromPrefix(buf: []const u8): PrefixU64? {
    if (v := LittleEndianU64.fromBytes(buf)) {
        return PrefixU64 { value: v.get(), rest: buf[8..buf.len] };
    }
    return null;
}

pub fn readU64BeFromPrefix(buf: []const u8): PrefixU64? {
    if (v := BigEndianU64.fromBytes(buf)) {
        return PrefixU64 { value: v.get(), rest: buf[8..buf.len] };
    }
    return null;
}

pub fn readU16LeFromSuffix(buf: []const u8): PrefixU16? {
    if (buf.len < 2) { return null; }
    const split = buf.len - 2;
    if (v := LittleEndianU16.fromBytes(buf[split..buf.len])) {
        return PrefixU16 { value: v.get(), rest: buf[0..split] };
    }
    return null;
}

pub fn readU32LeFromSuffix(buf: []const u8): PrefixU32? {
    if (buf.len < 4) { return null; }
    const split = buf.len - 4;
    if (v := LittleEndianU32.fromBytes(buf[split..buf.len])) {
        return PrefixU32 { value: v.get(), rest: buf[0..split] };
    }
    return null;
}

pub fn readU64LeFromSuffix(buf: []const u8): PrefixU64? {
    if (buf.len < 8) { return null; }
    const split = buf.len - 8;
    if (v := LittleEndianU64.fromBytes(buf[split..buf.len])) {
        return PrefixU64 { value: v.get(), rest: buf[0..split] };
    }
    return null;
}

pub fn writeToPrefix(dst: []u8, src: []const u8): ([]u8)? {
    if (dst.len < src.len) { return null; }
    if (!copyBytes(dst, src)) { return null; }
    return dst[src.len..dst.len];
}

pub fn writeToSuffix(dst: []u8, src: []const u8): ([]u8)? {
    if (dst.len < src.len) { return null; }
    const start = dst.len - src.len;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        dst[start + i] = src[i];
    }
    return dst[0..start];
}

pub fn refFromBytesU16(buf: []const u8): u16? {
    unsafe {
        const ptr_addr = @intFromPtr(buf.ptr);
        if (buf.len != 2 || !isAlignedTo(ptr_addr, 2)) { return null; }
        const ptr: *const u16 = @ptrCast(@alignCast(buf.ptr));
        return ptr.*;
    }
}

pub fn refFromBytesU32(buf: []const u8): u32? {
    unsafe {
        const ptr_addr = @intFromPtr(buf.ptr);
        if (buf.len != 4 || !isAlignedTo(ptr_addr, 4)) { return null; }
        const ptr: *const u32 = @ptrCast(@alignCast(buf.ptr));
        return ptr.*;
    }
}

pub fn refFromBytesU64(buf: []const u8): u64? {
    unsafe {
        const ptr_addr = @intFromPtr(buf.ptr);
        if (buf.len != 8 || !isAlignedTo(ptr_addr, 8)) { return null; }
        const ptr: *const u64 = @ptrCast(@alignCast(buf.ptr));
        return ptr.*;
    }
}

pub fn refFromBytesSliceU32(buf: []const u8): ([]const u32)? {
    unsafe {
        const ptr_addr = @intFromPtr(buf.ptr);
        if ((buf.len % 4) != 0 || !isAlignedTo(ptr_addr, 4)) { return null; }
        const count = buf.len / 4;
        if (count == 0) {
            const empty: []const u32 = [];
            return empty;
        }
        const ptr: [*]const u32 = @ptrCast(@alignCast(buf.ptr));
        return ptr[0..count];
    }
}

pub fn sliceAsBytesU16(src: []const u16): []const u8 {
    return u16SliceAsBytes(src);
}

pub fn sliceAsBytesU32(src: []const u32): []const u8 {
    return u32SliceAsBytes(src);
}

pub fn sliceAsBytesU64(src: []const u64): []const u8 {
    return u64SliceAsBytes(src);
}

// ============================================================================
// Extended 0.7 Legacy Signed/Float Prefix/Suffix & Typed Ref Wrappers
// ============================================================================

/// Legacy prefix `i16` parse result.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PrefixI16 {
    pub value: i16,
    pub rest: []const u8,
}

/// Legacy prefix `i32` parse result.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PrefixI32 {
    pub value: i32,
    pub rest: []const u8,
}

/// Legacy prefix `i64` parse result.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PrefixI64 {
    pub value: i64,
    pub rest: []const u8,
}

/// Legacy prefix `f32` parse result.
@[Copy, Clone, PartialEq, Debug]
pub struct PrefixF32 {
    pub value: f32,
    pub rest: []const u8,
}

/// Legacy prefix `f64` parse result.
@[Copy, Clone, PartialEq, Debug]
pub struct PrefixF64 {
    pub value: f64,
    pub rest: []const u8,
}

pub fn readI16LeFromPrefix(buf: []const u8): PrefixI16? {
    if (r := readU16LeFromPrefix(buf)) {
        const sv: i16 = @bitCast(r.value);
        return PrefixI16 { value: sv, rest: r.rest };
    }
    return null;
}

pub fn readI16BeFromPrefix(buf: []const u8): PrefixI16? {
    if (r := readU16BeFromPrefix(buf)) {
        const sv: i16 = @bitCast(r.value);
        return PrefixI16 { value: sv, rest: r.rest };
    }
    return null;
}

pub fn readI32LeFromPrefix(buf: []const u8): PrefixI32? {
    if (r := readU32LeFromPrefix(buf)) {
        const sv: i32 = @bitCast(r.value);
        return PrefixI32 { value: sv, rest: r.rest };
    }
    return null;
}

pub fn readI32BeFromPrefix(buf: []const u8): PrefixI32? {
    if (r := readU32BeFromPrefix(buf)) {
        const sv: i32 = @bitCast(r.value);
        return PrefixI32 { value: sv, rest: r.rest };
    }
    return null;
}

pub fn readI64LeFromPrefix(buf: []const u8): PrefixI64? {
    if (r := readU64LeFromPrefix(buf)) {
        const sv: i64 = @bitCast(r.value);
        return PrefixI64 { value: sv, rest: r.rest };
    }
    return null;
}

pub fn readI64BeFromPrefix(buf: []const u8): PrefixI64? {
    if (r := readU64BeFromPrefix(buf)) {
        const sv: i64 = @bitCast(r.value);
        return PrefixI64 { value: sv, rest: r.rest };
    }
    return null;
}

pub fn readF32LeFromPrefix(buf: []const u8): PrefixF32? {
    if (r := readU32LeFromPrefix(buf)) {
        const fv: f32 = @bitCast(r.value);
        return PrefixF32 { value: fv, rest: r.rest };
    }
    return null;
}

pub fn readF32BeFromPrefix(buf: []const u8): PrefixF32? {
    if (r := readU32BeFromPrefix(buf)) {
        const fv: f32 = @bitCast(r.value);
        return PrefixF32 { value: fv, rest: r.rest };
    }
    return null;
}

pub fn readF64LeFromPrefix(buf: []const u8): PrefixF64? {
    if (r := readU64LeFromPrefix(buf)) {
        const fv: f64 = @bitCast(r.value);
        return PrefixF64 { value: fv, rest: r.rest };
    }
    return null;
}

pub fn readF64BeFromPrefix(buf: []const u8): PrefixF64? {
    if (r := readU64BeFromPrefix(buf)) {
        const fv: f64 = @bitCast(r.value);
        return PrefixF64 { value: fv, rest: r.rest };
    }
    return null;
}

pub fn readU16BeFromSuffix(buf: []const u8): PrefixU16? {
    if (buf.len < 2) { return null; }
    const split = buf.len - 2;
    if (v := BigEndianU16.fromBytes(buf[split..buf.len])) {
        return PrefixU16 { value: v.get(), rest: buf[0..split] };
    }
    return null;
}

pub fn readU32BeFromSuffix(buf: []const u8): PrefixU32? {
    if (buf.len < 4) { return null; }
    const split = buf.len - 4;
    if (v := BigEndianU32.fromBytes(buf[split..buf.len])) {
        return PrefixU32 { value: v.get(), rest: buf[0..split] };
    }
    return null;
}

pub fn readU64BeFromSuffix(buf: []const u8): PrefixU64? {
    if (buf.len < 8) { return null; }
    const split = buf.len - 8;
    if (v := BigEndianU64.fromBytes(buf[split..buf.len])) {
        return PrefixU64 { value: v.get(), rest: buf[0..split] };
    }
    return null;
}

pub fn writeU16LeToPrefix(dst: []u8, v: u16): ([]u8)? {
    const b = LittleEndianU16.new(v).toBytes();
    return writeToPrefix(dst, b[0..2]);
}

pub fn writeU16BeToPrefix(dst: []u8, v: u16): ([]u8)? {
    const b = BigEndianU16.new(v).toBytes();
    return writeToPrefix(dst, b[0..2]);
}

pub fn writeU32LeToPrefix(dst: []u8, v: u32): ([]u8)? {
    const b = LittleEndianU32.new(v).toBytes();
    return writeToPrefix(dst, b[0..4]);
}

pub fn writeU32BeToPrefix(dst: []u8, v: u32): ([]u8)? {
    const b = BigEndianU32.new(v).toBytes();
    return writeToPrefix(dst, b[0..4]);
}

pub fn writeU64LeToPrefix(dst: []u8, v: u64): ([]u8)? {
    const b = LittleEndianU64.new(v).toBytes();
    return writeToPrefix(dst, b[0..8]);
}

pub fn writeU64BeToPrefix(dst: []u8, v: u64): ([]u8)? {
    const b = BigEndianU64.new(v).toBytes();
    return writeToPrefix(dst, b[0..8]);
}

pub fn refFromBytesI16(buf: []const u8): i16? {
    if (raw := refFromBytesU16(buf)) { const r: i16 = @bitCast(raw); return r; }
    return null;
}

pub fn refFromBytesI32(buf: []const u8): i32? {
    if (raw := refFromBytesU32(buf)) { const r: i32 = @bitCast(raw); return r; }
    return null;
}

pub fn refFromBytesI64(buf: []const u8): i64? {
    if (raw := refFromBytesU64(buf)) { const r: i64 = @bitCast(raw); return r; }
    return null;
}

pub fn refFromBytesF32(buf: []const u8): f32? {
    if (raw := refFromBytesU32(buf)) { const r: f32 = @bitCast(raw); return r; }
    return null;
}

pub fn refFromBytesF64(buf: []const u8): f64? {
    if (raw := refFromBytesU64(buf)) { const r: f64 = @bitCast(raw); return r; }
    return null;
}

/// Deprecated 0.7 spelling check (`FromZeroes` -> `FromZeros`).
@cfg(FEATURE_STD)
pub fn deprecated07CompatEnabled(): bool {
    return true;
}
