// RLP encoding primitives and type encoders.
// 1:1 port of `fastrlp/src/encode.rs`.

import {
    EMPTY_STRING_CODE,
    EMPTY_LIST_CODE,
    Header,
    BufMut,
} from "./types.cp";

/// Trims leading zero bytes from a byte slice (`fastrlp::zeroless_view`).
pub fn zerolessView(v: []const u8): []const u8 {
    let skip: usize = 0;
    while (skip < v.len && v[skip] == 0) {
        skip += 1;
    }
    return v[skip..];
}

/// Snake-case alias matching Rust `fastrlp::zeroless_view`.
pub fn zeroless_view(v: []const u8): []const u8 {
    return zerolessView(v);
}

/// Count leading zero bytes of a `u64` value (0..=8).
fn leadingZeroBytesU64(x: u64): usize {
    if (x == 0) {
        return 8;
    }
    let count: usize = 0;
    let shift: u6 = 56;
    while (true) {
        if (((x >> shift) & 0xff) != 0) {
            return count;
        }
        count += 1;
        if (shift == 0) {
            break;
        }
        shift -= 8;
    }
    return count;
}

/// Count leading zero bytes of a `u128` value (0..=16).
fn leadingZeroBytesU128(x: u128): usize {
    if (x == 0) {
        return 16;
    }
    let count: usize = 0;
    let shift: u7 = 120;
    while (true) {
        if (((x >> shift) & 0xff) != 0) {
            return count;
        }
        count += 1;
        if (shift == 0) {
            break;
        }
        shift -= 8;
    }
    return count;
}

/// Write big-endian bytes of `x` without leading zeros into `out`, returning bytes written.
fn writeU64BeTrimmed(x: u64, out: *BufMut): usize {
    const lz = leadingZeroBytesU64(x);
    const nbytes: usize = 8 - lz;
    let i: usize = 0;
    while (i < nbytes) {
        const shift: u6 = @as(u6, @intCast((nbytes - 1 - i) * 8));
        out.putU8(@as(u8, @intCast((x >> shift) & 0xff)));
        i += 1;
    }
    return nbytes;
}

/// Write big-endian bytes of `x` without leading zeros into `out`, returning bytes written.
fn writeU128BeTrimmed(x: u128, out: *BufMut): usize {
    const lz = leadingZeroBytesU128(x);
    const nbytes: usize = 16 - lz;
    let i: usize = 0;
    while (i < nbytes) {
        const shift: u7 = @as(u7, @intCast((nbytes - 1 - i) * 8));
        out.putU8(@as(u8, @intCast((x >> shift) & 0xff)));
        i += 1;
    }
    return nbytes;
}

/// Compute the byte length of the RLP header required for `payload_length` bytes.
/// Mirrors `fastrlp::length_of_length`.
pub fn lengthOfLength(payload_length: usize): usize {
    if (payload_length < 56) {
        return 1;
    }
    return 1 + (8 - leadingZeroBytesU64(@as(u64, @intCast(payload_length))));
}

/// Snake-case alias matching Rust `fastrlp::length_of_length`.
pub fn length_of_length(payload_length: usize): usize {
    return lengthOfLength(payload_length);
}

/// Compile-time addition helper mirroring `fastrlp::const_add`.
pub fn constAdd(a: usize, b: usize): usize {
    return a + b;
}

/// Snake-case alias matching Rust `fastrlp::const_add`.
pub fn const_add(a: usize, b: usize): usize {
    return a + b;
}

/// Encode an RLP `Header` into `out` (`Header::encode`).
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

/// Return the RLP-encoded byte length of a byte slice.
pub fn lengthBytes(bytes: []const u8): usize {
    let total = bytes.len;
    if (bytes.len != 1 || bytes[0] >= EMPTY_STRING_CODE) {
        total += lengthOfLength(bytes.len);
    }
    return total;
}

/// RLP-encode a byte slice into `out`.
pub fn encodeBytes(bytes: []const u8, out: *BufMut) {
    if (bytes.len != 1 || bytes[0] >= EMPTY_STRING_CODE) {
        encodeHeader(Header.create(false, bytes.len), out);
    }
    out.putSlice(bytes);
}

/// Return the RLP-encoded byte length of a string.
pub fn lengthString(s: string): usize {
    return lengthBytes(s);
}

/// RLP-encode a string into `out`.
pub fn encodeString(s: string, out: *BufMut) {
    encodeBytes(s, out);
}

/// Return the RLP-encoded byte length of a `u8`.
pub fn lengthU8(v: u8): usize {
    if (v < EMPTY_STRING_CODE) {
        return 1;
    }
    return 2;
}

/// RLP-encode a `u8` into `out`.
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

/// Return the RLP-encoded byte length of a `bool`.
pub fn lengthBool(v: bool): usize {
    const b: u8 = if (v) 1 else 0;
    return lengthU8(b);
}

/// RLP-encode a `bool` into `out` (`false` -> `0x80`, `true` -> `0x01`).
pub fn encodeBool(v: bool, out: *BufMut) {
    const b: u8 = if (v) 1 else 0;
    encodeU8(b, out);
}

/// Return the RLP-encoded byte length of a `u16`.
pub fn lengthU16(v: u16): usize {
    if (v < @as(u16, EMPTY_STRING_CODE)) {
        return 1;
    }
    return 1 + (8 - leadingZeroBytesU64(@as(u64, v)));
}

/// RLP-encode a `u16` into `out`.
pub fn encodeU16(v: u16, out: *BufMut) {
    if (v == 0) {
        out.putU8(EMPTY_STRING_CODE);
    } else if (v < @as(u16, EMPTY_STRING_CODE)) {
        out.putU8(@as(u8, @intCast(v)));
    } else {
        const len = 8 - leadingZeroBytesU64(@as(u64, v));
        out.putU8(EMPTY_STRING_CODE + @as(u8, @intCast(len)));
        * = writeU64BeTrimmed(@as(u64, v), out);
    }
}

/// Return the RLP-encoded byte length of a `u32`.
pub fn lengthU32(v: u32): usize {
    if (v < @as(u32, EMPTY_STRING_CODE)) {
        return 1;
    }
    return 1 + (8 - leadingZeroBytesU64(@as(u64, v)));
}

/// RLP-encode a `u32` into `out`.
pub fn encodeU32(v: u32, out: *BufMut) {
    if (v == 0) {
        out.putU8(EMPTY_STRING_CODE);
    } else if (v < @as(u32, EMPTY_STRING_CODE)) {
        out.putU8(@as(u8, @intCast(v)));
    } else {
        const len = 8 - leadingZeroBytesU64(@as(u64, v));
        out.putU8(EMPTY_STRING_CODE + @as(u8, @intCast(len)));
        * = writeU64BeTrimmed(@as(u64, v), out);
    }
}

/// Return the RLP-encoded byte length of a `u64`.
pub fn lengthU64(v: u64): usize {
    if (v < @as(u64, EMPTY_STRING_CODE)) {
        return 1;
    }
    return 1 + (8 - leadingZeroBytesU64(v));
}

/// RLP-encode a `u64` into `out`.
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

/// Return the RLP-encoded byte length of a `usize`.
pub fn lengthUsize(v: usize): usize {
    return lengthU64(@as(u64, @intCast(v)));
}

/// RLP-encode a `usize` into `out`.
pub fn encodeUsize(v: usize, out: *BufMut) {
    encodeU64(@as(u64, @intCast(v)), out);
}

/// Return the RLP-encoded byte length of a `u128`.
pub fn lengthU128(v: u128): usize {
    if (v < @as(u128, EMPTY_STRING_CODE)) {
        return 1;
    }
    return 1 + (16 - leadingZeroBytesU128(v));
}

/// RLP-encode a `u128` into `out`.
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

/// Return the RLP-encoded byte length of a big-endian 256-bit unsigned integer (`[32]u8`).
pub fn lengthU256Be(beBytes: []const u8): usize {
    const trimmed = zerolessView(beBytes);
    return lengthBytes(trimmed);
}

/// RLP-encode a big-endian 256-bit unsigned integer (`[32]u8`) by trimming leading zeros.
pub fn encodeU256Be(beBytes: []const u8, out: *BufMut) {
    const trimmed = zerolessView(beBytes);
    encodeBytes(trimmed, out);
}

/// Compute total RLP byte length for a list of byte-slice items (`fastrlp::list_length`).
pub fn listLengthBytes(items: []const []const u8): usize {
    let payload_length: usize = 0;
    let i: usize = 0;
    while (i < items.len) {
        payload_length += lengthBytes(items[i]);
        i += 1;
    }
    return lengthOfLength(payload_length) + payload_length;
}

/// Encode a list of byte-slice items into `out` (`fastrlp::encode_list`).
pub fn encodeListBytes(items: []const []const u8, out: *BufMut) {
    let payload_length: usize = 0;
    let i: usize = 0;
    while (i < items.len) {
        payload_length += lengthBytes(items[i]);
        i += 1;
    }
    encodeHeader(Header.create(true, payload_length), out);
    let j: usize = 0;
    while (j < items.len) {
        encodeBytes(items[j], out);
        j += 1;
    }
}

/// Compute total RLP byte length for a list of `u64` items.
pub fn listLengthU64(items: []const u64): usize {
    let payload_length: usize = 0;
    let i: usize = 0;
    while (i < items.len) {
        payload_length += lengthU64(items[i]);
        i += 1;
    }
    return lengthOfLength(payload_length) + payload_length;
}

/// Encode a list of `u64` items into `out`.
pub fn encodeListU64(items: []const u64, out: *BufMut) {
    let payload_length: usize = 0;
    let i: usize = 0;
    while (i < items.len) {
        payload_length += lengthU64(items[i]);
        i += 1;
    }
    encodeHeader(Header.create(true, payload_length), out);
    let j: usize = 0;
    while (j < items.len) {
        encodeU64(items[j], out);
        j += 1;
    }
}

/// Encode a pre-encoded list payload (already RLP-encoded elements concatenated) by prepending
/// its list header into `out`.
pub fn encodeListRaw(encodedPayload: []const u8, out: *BufMut) {
    encodeHeader(Header.create(true, encodedPayload.len), out);
    out.putSlice(encodedPayload);
}
