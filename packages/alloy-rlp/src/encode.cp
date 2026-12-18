// packages/alloy-rlp/src/encode.cp — RLP encoding for primitives, bytes, strings, arrays, lists, and IP addresses
const std = @import("std");
import {
    EMPTY_STRING_CODE,
    Header,
    lengthOfLength,
    u64ToBeBytesTrimmed,
    u128ToBeBytesTrimmed,
} from "./header.cp";

/// Owned RLP output buffer with ergonomic `encode*` methods.
pub struct RlpBuf {
    pub allocator: std.mem.Allocator,
    pub buf: std.ArrayListUnmanaged(u8) = .empty,

    pub static fn init(allocator: std.mem.Allocator): RlpBuf {
        return RlpBuf{ .allocator = allocator };
    }

    pub static fn initCapacity(allocator: std.mem.Allocator, cap: usize): RlpBuf {
        let out = RlpBuf{ .allocator = allocator };
        out.buf.ensureTotalCapacity(allocator, cap) catch {};
        return out;
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn putU8(*_, b: u8): bool {
        _.buf.append(_.allocator, b) catch return false;
        return true;
    }

    pub fn putSlice(*_, data: []const u8): bool {
        _.buf.appendSlice(_.allocator, data) catch return false;
        return true;
    }

    pub fn encodeHeader(*_, hdr: Header): bool {
        return hdr.encode(_.allocator, &_.buf);
    }

    pub fn encodeBytes(*_, data: []const u8): bool {
        if (data.len != 1 or data[0] >= EMPTY_STRING_CODE) {
            const h = Header.init(false, data.len);
            if (!h.encode(_.allocator, &_.buf)) return false;
        }
        return _.putSlice(data);
    }

    pub fn encodeStr(*_, s: []const u8): bool {
        return _.encodeBytes(s);
    }

    pub fn encodeBool(*_, v: bool): bool {
        return _.putU8(if (v) 1 else EMPTY_STRING_CODE);
    }

    pub fn encodeU8(*_, x: u8): bool {
        return _.encodeU64(@as(u64, x));
    }

    pub fn encodeU16(*_, x: u16): bool {
        return _.encodeU64(@as(u64, x));
    }

    pub fn encodeU32(*_, x: u32): bool {
        return _.encodeU64(@as(u64, x));
    }

    pub fn encodeU64(*_, x: u64): bool {
        if (x == 0) {
            return _.putU8(EMPTY_STRING_CODE);
        }
        if (x < EMPTY_STRING_CODE) {
            return _.putU8(@as(u8, @intCast(x)));
        }
        let be_buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        const be = u64ToBeBytesTrimmed(x, &be_buf);
        if (!_.putU8(EMPTY_STRING_CODE + @as(u8, @intCast(be.len)))) return false;
        return _.putSlice(be);
    }

    pub fn encodeUsize(*_, x: usize): bool {
        return _.encodeU64(@as(u64, @intCast(x)));
    }

    pub fn encodeU128(*_, x: u128): bool {
        if (x == 0) {
            return _.putU8(EMPTY_STRING_CODE);
        }
        if (x < EMPTY_STRING_CODE) {
            return _.putU8(@as(u8, @intCast(x)));
        }
        let be_buf: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        const be = u128ToBeBytesTrimmed(x, &be_buf);
        if (!_.putU8(EMPTY_STRING_CODE + @as(u8, @intCast(be.len)))) return false;
        return _.putSlice(be);
    }

    pub fn encodeIpv4(*_, octets: [4]u8): bool {
        return _.encodeBytes(octets[0..4]);
    }

    pub fn encodeIpv6(*_, octets: [16]u8): bool {
        return _.encodeBytes(octets[0..16]);
    }

    /// Encode a list of byte slices as an RLP list of RLP strings.
    pub fn encodeBytesList(*_, items: []const []const u8): bool {
        let payload_len: usize = 0;
        let i: usize = 0;
        while (i < items.len) {
            payload_len += bytesEncodedLen(items[i]);
            i += 1;
        }
        if (!_.encodeHeader(Header.init(true, payload_len))) return false;
        i = 0;
        while (i < items.len) {
            if (!_.encodeBytes(items[i])) return false;
            i += 1;
        }
        return true;
    }

    /// Encode a list of `u64` values as an RLP list.
    pub fn encodeU64List(*_, items: []const u64): bool {
        let payload_len: usize = 0;
        let i: usize = 0;
        while (i < items.len) {
            payload_len += u64EncodedLen(items[i]);
            i += 1;
        }
        if (!_.encodeHeader(Header.init(true, payload_len))) return false;
        i = 0;
        while (i < items.len) {
            if (!_.encodeU64(items[i])) return false;
            i += 1;
        }
        return true;
    }

    /// Encode a list of already-RLP-encoded raw item slices under a single list header.
    pub fn encodeRawList(*_, raw_items: []const []const u8): bool {
        let payload_len: usize = 0;
        let i: usize = 0;
        while (i < raw_items.len) {
            payload_len += raw_items[i].len;
            i += 1;
        }
        if (!_.encodeHeader(Header.init(true, payload_len))) return false;
        i = 0;
        while (i < raw_items.len) {
            if (!_.putSlice(raw_items[i])) return false;
            i += 1;
        }
        return true;
    }
}

/// Encoded RLP length of a byte slice.
pub fn bytesEncodedLen(data: []const u8): usize {
    let n = data.len;
    if (n != 1 or data[0] >= EMPTY_STRING_CODE) {
        n += lengthOfLength(n);
    }
    return n;
}

/// Encoded RLP length of a bool (always 1).
pub fn boolEncodedLen(): usize {
    return 1;
}

/// Encoded RLP length of a `u8`.
pub fn u8EncodedLen(x: u8): usize {
    return if (x < EMPTY_STRING_CODE) 1 else 2;
}

/// Encoded RLP length of a `u16`.
pub fn u16EncodedLen(x: u16): usize {
    if (x < EMPTY_STRING_CODE) return 1;
    return 1 + 2 - (@as(usize, @clz(x)) / 8);
}

/// Encoded RLP length of a `u32`.
pub fn u32EncodedLen(x: u32): usize {
    if (x < EMPTY_STRING_CODE) return 1;
    return 1 + 4 - (@as(usize, @clz(x)) / 8);
}

/// Encoded RLP length of a `u64`.
pub fn u64EncodedLen(x: u64): usize {
    if (x < EMPTY_STRING_CODE) return 1;
    return 1 + 8 - (@as(usize, @clz(x)) / 8);
}

/// Encoded RLP length of a `usize`.
pub fn usizeEncodedLen(x: usize): usize {
    if (x < EMPTY_STRING_CODE) return 1;
    return 1 + @sizeOf(usize) - (@as(usize, @clz(x)) / 8);
}

/// Encoded RLP length of a `u128`.
pub fn u128EncodedLen(x: u128): usize {
    if (x < EMPTY_STRING_CODE) return 1;
    return 1 + 16 - (@as(usize, @clz(x)) / 8);
}

/// Maximum encoded RLP length of a fixed `N`-byte array (`MaxEncodedLenAssoc` for `[u8; N]`).
pub fn maxEncodedLenBytes(n: usize): usize {
    return n + lengthOfLength(n);
}

/// Total encoded length of an RLP list of byte slices.
pub fn bytesListLength(items: []const []const u8): usize {
    let payload_len: usize = 0;
    let i: usize = 0;
    while (i < items.len) {
        payload_len += bytesEncodedLen(items[i]);
        i += 1;
    }
    return payload_len + lengthOfLength(payload_len);
}

/// Total encoded length of an RLP list of `u64` values.
pub fn u64ListLength(items: []const u64): usize {
    let payload_len: usize = 0;
    let i: usize = 0;
    while (i < items.len) {
        payload_len += u64EncodedLen(items[i]);
        i += 1;
    }
    return payload_len + lengthOfLength(payload_len);
}

/// Recover the list payload length from a known total list length (`payload_length_from_length`).
pub fn payloadLengthFromLength(total_len: usize): usize {
    const header_len = lengthOfLength(total_len - 1);
    const payload_len = total_len - header_len;
    if (lengthOfLength(payload_len) == header_len) {
        return payload_len;
    }
    return payload_len + 1;
}

/// Convenience one-shot encoder for byte slices.
pub fn encodeBytes(allocator: std.mem.Allocator, data: []const u8): RlpBuf {
    let out = RlpBuf.initCapacity(allocator, bytesEncodedLen(data));
    * = out.encodeBytes(data);
    return out;
}

/// Convenience one-shot encoder for `u64`.
pub fn encodeU64(allocator: std.mem.Allocator, x: u64): RlpBuf {
    let out = RlpBuf.initCapacity(allocator, u64EncodedLen(x));
    * = out.encodeU64(x);
    return out;
}

/// Convenience one-shot encoder for `u128`.
pub fn encodeU128(allocator: std.mem.Allocator, x: u128): RlpBuf {
    let out = RlpBuf.initCapacity(allocator, u128EncodedLen(x));
    * = out.encodeU128(x);
    return out;
}

/// Convenience one-shot encoder for a list of byte slices.
pub fn encodeBytesList(allocator: std.mem.Allocator, items: []const []const u8): RlpBuf {
    let out = RlpBuf.initCapacity(allocator, bytesListLength(items));
    * = out.encodeBytesList(items);
    return out;
}
