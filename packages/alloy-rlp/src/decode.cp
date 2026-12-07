// packages/alloy-rlp/src/decode.cp — RLP decoding for primitives, bytes, strings, fixed arrays, lists, and IP addresses
const std = @import("std");
import { startsWithBytes, readU16BE, readU32BE, readU64BE } from "cap:bin";
import { RlpError, RlpResult } from "./error.cp";
import { EMPTY_STRING_CODE, Header, SliceCursor } from "./header.cp";

const NON_ZERO_INTEGER_ERROR: []const u8 = "non-zero integer cannot be zero";

/// An active RLP list decoder over a decoded list payload (`alloy_rlp::Rlp`).
pub struct Rlp {
    pub payload_view: SliceCursor,

    /// Instantiate an RLP list decoder from an encoded RLP list slice.
    pub static fn init(payload: []const u8): RlpResult(Rlp) {
        let cur = SliceCursor.init(payload);
        const bytes_res = Header.decodeBytes(&cur, true);
        if (bytes_res.isErr()) {
            return RlpResult(Rlp).errVal(bytes_res.err);
        }
        return RlpResult(Rlp).okVal(Rlp{
            .payload_view = SliceCursor.init(bytes_res.value),
        });
    }

    pub fn isEmpty(): bool {
        return _.payload_view.isEmpty();
    }

    pub fn remaining(): usize {
        return _.payload_view.remaining();
    }

    pub fn nextBytes(*_): RlpResult(([]const u8)?) {
        if (_.payload_view.isEmpty()) {
            return RlpResult(([]const u8)?).okVal(null);
        }
        const res = Header.decodeBytes(&_.payload_view, false);
        if (res.isErr()) return RlpResult(([]const u8)?).errVal(res.err);
        return RlpResult(([]const u8)?).okVal(res.value);
    }

    pub fn nextStr(*_): RlpResult(([]const u8)?) {
        if (_.payload_view.isEmpty()) {
            return RlpResult(([]const u8)?).okVal(null);
        }
        const res = Header.decodeStr(&_.payload_view);
        if (res.isErr()) return RlpResult(([]const u8)?).errVal(res.err);
        return RlpResult(([]const u8)?).okVal(res.value);
    }

    pub fn nextU64(*_): RlpResult(u64?) {
        if (_.payload_view.isEmpty()) {
            return RlpResult(u64?).okVal(null);
        }
        const res = decodeU64(&_.payload_view);
        if (res.isErr()) return RlpResult(u64?).errVal(res.err);
        return RlpResult(u64?).okVal(res.value);
    }

    pub fn nextBool(*_): RlpResult(bool?) {
        if (_.payload_view.isEmpty()) {
            return RlpResult(bool?).okVal(null);
        }
        const res = decodeBool(&_.payload_view);
        if (res.isErr()) return RlpResult(bool?).errVal(res.err);
        return RlpResult(bool?).okVal(res.value);
    }
}

/// Left-pad a big-endian byte slice into a fixed-size `[N]u8`, rejecting overflow and leading zeros.
pub fn staticLeftPad(comptime N: usize, data: []const u8): RlpResult([N]u8) {
    if (data.len > N) {
        return RlpResult([N]u8).errVal(RlpError.overflow());
    }
    let out: [N]u8 = std.mem.zeroes([N]u8);
    if (data.len == 0) {
        return RlpResult([N]u8).okVal(out);
    }
    if (data[0] == 0) {
        return RlpResult([N]u8).errVal(RlpError.leadingZero());
    }
    const offset = N - data.len;
    let i: usize = 0;
    while (i < data.len) {
        out[offset + i] = data[i];
        i += 1;
    }
    return RlpResult([N]u8).okVal(out);
}

/// Fast-path integer decoder for unsigned integers up to 128 bits.
pub fn decodeUint(comptime T: type, cursor: *SliceCursor): RlpResult(T) {
    const N: usize = @sizeOf(T);
    if (b := cursor.peekByte()) {
        if (b < EMPTY_STRING_CODE) {
            if (b == 0) {
                return RlpResult(T).errVal(RlpError.leadingZero());
            }
            * = cursor.advance(1);
            return RlpResult(T).okVal(@as(T, @intCast(b)));
        }
        if (b <= 0xB7) {
            const len: usize = @as(usize, b - EMPTY_STRING_CODE);
            if (len == 0) {
                * = cursor.advance(1);
                return RlpResult(T).okVal(0);
            }
            if (len <= N and cursor.remaining() >= 1 + len) {
                const payload = cursor.data[1..(1 + len)];
                if (len == 1) {
                    if (payload[0] < EMPTY_STRING_CODE) {
                        return RlpResult(T).errVal(RlpError.nonCanonicalSingleByte());
                    }
                } else if (payload[0] == 0) {
                    return RlpResult(T).errVal(RlpError.leadingZero());
                }
                let acc: u128 = 0;
                let i: usize = 0;
                while (i < len) {
                    acc = (acc << 8) | @as(u128, payload[i]);
                    i += 1;
                }
                * = cursor.advance(1 + len);
                return RlpResult(T).okVal(@as(T, @intCast(acc)));
            }
        }
    }

    const bytes_res = Header.decodeBytes(cursor, false);
    if (bytes_res.isErr()) {
        return RlpResult(T).errVal(bytes_res.err);
    }
    const pad_res = staticLeftPad(N, bytes_res.value);
    if (pad_res.isErr()) {
        return RlpResult(T).errVal(pad_res.err);
    }
    const arr = pad_res.value;
    if (N == 2) {
        return RlpResult(T).okVal(@as(T, @intCast(readU16BE(arr[0..2], 0) ?? 0)));
    }
    if (N == 4) {
        return RlpResult(T).okVal(@as(T, @intCast(readU32BE(arr[0..4], 0) ?? 0)));
    }
    if (N == 8) {
        return RlpResult(T).okVal(@as(T, @intCast(readU64BE(arr[0..8], 0) ?? 0)));
    }
    let acc: u128 = 0;
    let i: usize = 0;
    while (i < N) {
        acc = (acc << 8) | @as(u128, arr[i]);
        i += 1;
    }
    return RlpResult(T).okVal(@as(T, @intCast(acc)));
}

pub fn decodeU8(cursor: *SliceCursor): RlpResult(u8) { return decodeUint(u8, cursor); }
pub fn decodeU16(cursor: *SliceCursor): RlpResult(u16) { return decodeUint(u16, cursor); }
pub fn decodeU32(cursor: *SliceCursor): RlpResult(u32) { return decodeUint(u32, cursor); }
pub fn decodeU64(cursor: *SliceCursor): RlpResult(u64) { return decodeUint(u64, cursor); }
pub fn decodeUsize(cursor: *SliceCursor): RlpResult(usize) { return decodeUint(usize, cursor); }
pub fn decodeU128(cursor: *SliceCursor): RlpResult(u128) { return decodeUint(u128, cursor); }

/// Decode a non-zero `u64`, returning an error if the decoded value is 0.
pub fn decodeNonZeroU64(cursor: *SliceCursor): RlpResult(u64) {
    const res = decodeU64(cursor);
    if (res.isErr()) return res;
    if (res.value == 0) {
        return RlpResult(u64).errVal(RlpError.custom(NON_ZERO_INTEGER_ERROR));
    }
    return res;
}

/// Decode a `bool` (`0x80` -> false, `0x01` -> true).
pub fn decodeBool(cursor: *SliceCursor): RlpResult(bool) {
    const res = decodeU8(cursor);
    if (res.isErr()) return RlpResult(bool).errVal(res.err);
    if (res.value == 0) return RlpResult(bool).okVal(false);
    if (res.value == 1) return RlpResult(bool).okVal(true);
    return RlpResult(bool).errVal(RlpError.custom("invalid bool value, must be 0 or 1"));
}

/// Decode an RLP byte string slice.
pub fn decodeBytes(cursor: *SliceCursor): RlpResult([]const u8) {
    return Header.decodeBytes(cursor, false);
}

/// Decode an RLP UTF-8 string slice.
pub fn decodeStr(cursor: *SliceCursor): RlpResult([]const u8) {
    return Header.decodeStr(cursor);
}

/// Decode a fixed-size `[N]u8` byte array with canonical fast paths.
pub fn decodeFixedBytes(comptime N: usize, cursor: *SliceCursor): RlpResult([N]u8) {
    if (N > 1 and N < 56) {
        if (cursor.remaining() >= 1 + N and cursor.data[0] == EMPTY_STRING_CODE + @as(u8, @intCast(N))) {
            * = cursor.advance(1);
            const slice = cursor.advance(N);
            let out: [N]u8 = std.mem.zeroes([N]u8);
            let i: usize = 0;
            while (i < N) {
                out[i] = slice[i];
                i += 1;
            }
            return RlpResult([N]u8).okVal(out);
        }
    }
    if (N >= 56 and N <= 0xFFFF) {
        const hi: u8 = @intCast((N >> 8) & 0xFF);
        const lo: u8 = @intCast(N & 0xFF);
        if (N <= 0xFF) {
            const hdr2: [2]u8 = [0xB8, lo];
            if (startsWithBytes(cursor.data, hdr2[0..2]) and cursor.remaining() >= 2 + N) {
                * = cursor.advance(2);
                const slice = cursor.advance(N);
                let out: [N]u8 = std.mem.zeroes([N]u8);
                let i: usize = 0;
                while (i < N) { out[i] = slice[i]; i += 1; }
                return RlpResult([N]u8).okVal(out);
            }
        } else {
            const hdr3: [3]u8 = [0xB9, hi, lo];
            if (startsWithBytes(cursor.data, hdr3[0..3]) and cursor.remaining() >= 3 + N) {
                * = cursor.advance(3);
                const slice = cursor.advance(N);
                let out: [N]u8 = std.mem.zeroes([N]u8);
                let i: usize = 0;
                while (i < N) { out[i] = slice[i]; i += 1; }
                return RlpResult([N]u8).okVal(out);
            }
        }
    }

    const bytes_res = Header.decodeBytes(cursor, false);
    if (bytes_res.isErr()) return RlpResult([N]u8).errVal(bytes_res.err);
    if (bytes_res.value.len != N) {
        return RlpResult([N]u8).errVal(RlpError.unexpectedLength());
    }
    let out: [N]u8 = std.mem.zeroes([N]u8);
    let i: usize = 0;
    while (i < N) {
        out[i] = bytes_res.value[i];
        i += 1;
    }
    return RlpResult([N]u8).okVal(out);
}

pub fn decodeIpv4(cursor: *SliceCursor): RlpResult([4]u8) {
    return decodeFixedBytes(4, cursor);
}

pub fn decodeIpv6(cursor: *SliceCursor): RlpResult([16]u8) {
    return decodeFixedBytes(16, cursor);
}

/// Decode an RLP list of byte slices and append them into `out`.
pub fn decodeAppendBytes(
    allocator: std.mem.Allocator,
    cursor: *SliceCursor,
    out: *std.ArrayListUnmanaged([]const u8),
): RlpError {
    const list_res = Header.decodeBytes(cursor, true);
    if (list_res.isErr()) return list_res.err;
    let sub = SliceCursor.init(list_res.value);
    while (!sub.isEmpty()) {
        const item_res = Header.decodeBytes(&sub, false);
        if (item_res.isErr()) return item_res.err;
        out.append(allocator, item_res.value) catch return RlpError.custom("out of memory");
    }
    return RlpError{};
}

/// Decode an RLP list of `u64` values and append them into `out`.
pub fn decodeAppendU64(
    allocator: std.mem.Allocator,
    cursor: *SliceCursor,
    out: *std.ArrayListUnmanaged(u64),
): RlpError {
    const list_res = Header.decodeBytes(cursor, true);
    if (list_res.isErr()) return list_res.err;
    let sub = SliceCursor.init(list_res.value);
    while (!sub.isEmpty()) {
        const item_res = decodeU64(&sub);
        if (item_res.isErr()) return item_res.err;
        out.append(allocator, item_res.value) catch return RlpError.custom("out of memory");
    }
    return RlpError{};
}

/// Decode exact byte string, rejecting trailing bytes.
pub fn decodeExactBytes(src: []const u8): RlpResult([]const u8) {
    let cur = SliceCursor.init(src);
    const res = decodeBytes(&cur);
    if (res.isErr()) return res;
    if (!cur.isEmpty()) return RlpResult([]const u8).errVal(RlpError.unexpectedLength());
    return res;
}

/// Decode exact `u64`, rejecting trailing bytes.
pub fn decodeExactU64(src: []const u8): RlpResult(u64) {
    let cur = SliceCursor.init(src);
    const res = decodeU64(&cur);
    if (res.isErr()) return res;
    if (!cur.isEmpty()) return RlpResult(u64).errVal(RlpError.unexpectedLength());
    return res;
}

/// Decode exact `u128`, rejecting trailing bytes.
pub fn decodeExactU128(src: []const u8): RlpResult(u128) {
    let cur = SliceCursor.init(src);
    const res = decodeU128(&cur);
    if (res.isErr()) return res;
    if (!cur.isEmpty()) return RlpResult(u128).errVal(RlpError.unexpectedLength());
    return res;
}

/// Decode exact `bool`, rejecting trailing bytes.
pub fn decodeExactBool(src: []const u8): RlpResult(bool) {
    let cur = SliceCursor.init(src);
    const res = decodeBool(&cur);
    if (res.isErr()) return res;
    if (!cur.isEmpty()) return RlpResult(bool).errVal(RlpError.unexpectedLength());
    return res;
}
