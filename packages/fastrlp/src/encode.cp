// RLP encoding primitives and type encoders.
import { EMPTY_STRING_CODE, EMPTY_LIST_CODE, Header, BufMut } from "./types.cp";

pub fn zerolessView(v: []const u8): []const u8 {
    let skip: usize = 0;
    while (skip < v.len && v[skip] == 0) skip += 1;
    return v[skip..];
}

pub fn zeroless_view(v: []const u8): []const u8 {
    return zerolessView(v);
}

fn leadingZeroBytesU64(x: u64): usize {
    return @as(usize, @clz(x)) / 8;
}

fn leadingZeroBytesU128(x: u128): usize {
    return @as(usize, @clz(x)) / 8;
}

fn writeU64BeTrimmed(x: u64, out: *BufMut): usize {
    const nbytes: usize = 8 - leadingZeroBytesU64(x);
    let i: usize = 0;
    while (i < nbytes) {
        const shift: u6 = @as(u6, @intCast((nbytes - 1 - i) * 8));
        out.putU8(@as(u8, @intCast((x >> shift) & 0xff)));
        i += 1;
    }
    return nbytes;
}

fn writeU128BeTrimmed(x: u128, out: *BufMut): usize {
    const nbytes: usize = 16 - leadingZeroBytesU128(x);
    let i: usize = 0;
    while (i < nbytes) {
        const shift: u7 = @as(u7, @intCast((nbytes - 1 - i) * 8));
        out.putU8(@as(u8, @intCast((x >> shift) & 0xff)));
        i += 1;
    }
    return nbytes;
}

pub fn lengthOfLength(payload_length: usize): usize {
    if (payload_length < 56) return 1;
    return 1 + (8 - leadingZeroBytesU64(@as(u64, @intCast(payload_length))));
}

pub fn length_of_length(payload_length: usize): usize {
    return lengthOfLength(payload_length);
}

pub fn constAdd(a: usize, b: usize): usize {
    return a + b;
}

pub fn const_add(a: usize, b: usize): usize {
    return a + b;
}

pub fn encodeHeader(h: Header, out: *BufMut) {
    if (h.payload_length < 56) {
        const code: u8 = if (h.list) EMPTY_LIST_CODE else EMPTY_STRING_CODE;
        out.putU8(code + @as(u8, @intCast(h.payload_length)));
    } else {
        const lenU64: u64 = @as(u64, @intCast(h.payload_length));
        const lenOfLen: usize = 8 - leadingZeroBytesU64(lenU64);
        const code: u8 = if (h.list) 0xF7 else 0xB7;
        out.putU8(code + @as(u8, @intCast(lenOfLen)));
        * = writeU64BeTrimmed(lenU64, out);
    }
}

pub fn lengthBytes(bytes: []const u8): usize {
    let total = bytes.len;
    if (bytes.len != 1 || bytes[0] >= EMPTY_STRING_CODE) {
        total += lengthOfLength(bytes.len);
    }
    return total;
}

pub fn encodeBytes(bytes: []const u8, out: *BufMut) {
    if (bytes.len != 1 || bytes[0] >= EMPTY_STRING_CODE) {
        encodeHeader(Header.create(false, bytes.len), out);
    }
    out.putSlice(bytes);
}

pub fn lengthString(s: string): usize {
    return lengthBytes(s);
}

pub fn encodeString(s: string, out: *BufMut) {
    encodeBytes(s, out);
}

pub fn lengthU8(v: u8): usize {
    return if (v < EMPTY_STRING_CODE) 1 else 2;
}

pub fn encodeU8(v: u8, out: *BufMut) {
    if (v == 0) {
        out.putU8(EMPTY_STRING_CODE);
    } else if (v < EMPTY_STRING_CODE) {
        out.putU8(v);
    } else {
        out.putU8(EMPTY_STRING_CODE + 1);
        out.putU8(v);
    }
}

pub fn lengthBool(v: bool): usize {
    return lengthU8(if (v) 1 else 0);
}

pub fn encodeBool(v: bool, out: *BufMut) {
    encodeU8(if (v) 1 else 0, out);
}

pub fn lengthU64(v: u64): usize {
    if (v < @as(u64, EMPTY_STRING_CODE)) return 1;
    return 1 + (8 - leadingZeroBytesU64(v));
}

pub fn encodeU64(v: u64, out: *BufMut) {
    if (v == 0) {
        out.putU8(EMPTY_STRING_CODE);
    } else if (v < @as(u64, EMPTY_STRING_CODE)) {
        out.putU8(@as(u8, @intCast(v)));
    } else {
        const len = 8 - leadingZeroBytesU64(v);
        out.putU8(EMPTY_STRING_CODE + @as(u8, @intCast(len)));
        * = writeU64BeTrimmed(v, out);
    }
}

pub fn lengthU16(v: u16): usize { return lengthU64(@as(u64, v)); }
pub fn encodeU16(v: u16, out: *BufMut) { encodeU64(@as(u64, v), out); }
pub fn lengthU32(v: u32): usize { return lengthU64(@as(u64, v)); }
pub fn encodeU32(v: u32, out: *BufMut) { encodeU64(@as(u64, v), out); }
pub fn lengthUsize(v: usize): usize { return lengthU64(@as(u64, @intCast(v))); }
pub fn encodeUsize(v: usize, out: *BufMut) { encodeU64(@as(u64, @intCast(v)), out); }

pub fn lengthU128(v: u128): usize {
    if (v < @as(u128, EMPTY_STRING_CODE)) return 1;
    return 1 + (16 - leadingZeroBytesU128(v));
}

pub fn encodeU128(v: u128, out: *BufMut) {
    if (v == 0) {
        out.putU8(EMPTY_STRING_CODE);
    } else if (v < @as(u128, EMPTY_STRING_CODE)) {
        out.putU8(@as(u8, @intCast(v)));
    } else {
        const len = 16 - leadingZeroBytesU128(v);
        out.putU8(EMPTY_STRING_CODE + @as(u8, @intCast(len)));
        * = writeU128BeTrimmed(v, out);
    }
}

pub fn lengthU256Be(beBytes: []const u8): usize {
    return lengthBytes(zerolessView(beBytes));
}

pub fn encodeU256Be(beBytes: []const u8, out: *BufMut) {
    encodeBytes(zerolessView(beBytes), out);
}

pub fn listLengthBytes(items: []const []const u8): usize {
    let payload_length: usize = 0;
    for (item of items) payload_length += lengthBytes(item);
    return lengthOfLength(payload_length) + payload_length;
}

pub fn encodeListBytes(items: []const []const u8, out: *BufMut) {
    let payload_length: usize = 0;
    for (item of items) payload_length += lengthBytes(item);
    encodeHeader(Header.create(true, payload_length), out);
    for (item of items) encodeBytes(item, out);
}

pub fn listLengthU64(items: []const u64): usize {
    let payload_length: usize = 0;
    for (item of items) payload_length += lengthU64(item);
    return lengthOfLength(payload_length) + payload_length;
}

pub fn encodeListU64(items: []const u64, out: *BufMut) {
    let payload_length: usize = 0;
    for (item of items) payload_length += lengthU64(item);
    encodeHeader(Header.create(true, payload_length), out);
    for (item of items) encodeU64(item, out);
}

pub fn encodeListRaw(encodedPayload: []const u8, out: *BufMut) {
    encodeHeader(Header.create(true, encodedPayload.len), out);
    out.putSlice(encodedPayload);
}
