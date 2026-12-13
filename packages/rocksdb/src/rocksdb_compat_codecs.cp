// packages/rocksdb/src/rocksdb_compat_codecs.cp — Key Encoders, Timestamp Codecs, Lexicographic Comparators & Integrity Validators

const std = @import("std");
import { bytesCompare, bytesEqual, crc32cCompute, fnv1aHash64 } from "./error.cp";

pub fn encodeU64Be(val: u64, out: *[8]u8) {
    out[0] = @as(u8, @truncate(val >> 56));
    out[1] = @as(u8, @truncate(val >> 48));
    out[2] = @as(u8, @truncate(val >> 40));
    out[3] = @as(u8, @truncate(val >> 32));
    out[4] = @as(u8, @truncate(val >> 24));
    out[5] = @as(u8, @truncate(val >> 16));
    out[6] = @as(u8, @truncate(val >> 8));
    out[7] = @as(u8, @truncate(val));
}

pub fn decodeU64Be(buf: []const u8): u64 {
    if (buf.len < 8) { return 0; }
    return (@as(u64, buf[0]) << 56) | (@as(u64, buf[1]) << 48) | (@as(u64, buf[2]) << 40) | (@as(u64, buf[3]) << 32) |
           (@as(u64, buf[4]) << 24) | (@as(u64, buf[5]) << 16) | (@as(u64, buf[6]) << 8) | @as(u64, buf[7]);
}

pub fn encodeI64OrderPreserving(val: i64, out: *[8]u8) {
    let bits: u64 = @bitCast(val);
    encodeU64Be(bits ^ 0x8000000000000000, out);
}

pub fn decodeI64OrderPreserving(buf: []const u8): i64 {
    let flipped = decodeU64Be(buf) ^ 0x8000000000000000;
    return @bitCast(flipped);
}

pub fn encodeU32Be(val: u32, out: *[4]u8) {
    out[0] = @as(u8, @truncate(val >> 24));
    out[1] = @as(u8, @truncate(val >> 16));
    out[2] = @as(u8, @truncate(val >> 8));
    out[3] = @as(u8, @truncate(val));
}

pub fn decodeU32Be(buf: []const u8): u32 {
    if (buf.len < 4) { return 0; }
    return (@as(u32, buf[0]) << 24) | (@as(u32, buf[1]) << 16) | (@as(u32, buf[2]) << 8) | @as(u32, buf[3]);
}

pub fn computePrefixUpperBound(prefix: []const u8, out: []u8): (usize)? {
    if (prefix.len == 0 || prefix.len > out.len) { return null; }
    @memcpy(out[0..prefix.len], prefix);
    let i: i64 = @as(i64, @intCast(prefix.len)) - 1;
    while (i >= 0) {
        let idx = @as(usize, @intCast(i));
        if (out[idx] < 0xFF) {
            out[idx] += 1;
            return idx + 1;
        }
        i -= 1;
    }
    return null;
}

pub fn findShortestSeparator(start: []const u8, limit: []const u8, out: []u8): usize {
    let min_l = if (start.len < limit.len) start.len else limit.len;
    let diff: usize = 0;
    while (diff < min_l && start[diff] == limit[diff]) { diff += 1; }
    if (diff < min_l) {
        let db = start[diff];
        if (db < 0xFF && db + 1 < limit[diff]) {
            let n = if (diff + 1 <= out.len) diff + 1 else out.len;
            @memcpy(out[0..n], start[0..n]);
            if (diff < n) { out[diff] = db + 1; }
            return n;
        }
    }
    let n2 = if (start.len <= out.len) start.len else out.len;
    @memcpy(out[0..n2], start[0..n2]);
    return n2;
}

pub fn findShortSuccessor(key: []const u8, out: []u8): usize {
    let i: usize = 0;
    while (i < key.len && i < out.len) {
        if (key[i] != 0xFF) {
            @memcpy(out[0..i + 1], key[0..i + 1]);
            out[i] = key[i] + 1;
            return i + 1;
        }
        i += 1;
    }
    let n = if (key.len <= out.len) key.len else out.len;
    @memcpy(out[0..n], key[0..n]);
    return n;
}

pub fn xxhash64Simple(data: []const u8, seed: u64): u64 {
    let h = seed ^ 0x27D4EB2F165667C5 ^ @as(u64, data.len);
    let i: usize = 0;
    while (i < data.len) {
        h ^= @as(u64, data[i]) *% 0x9E3779B185EBCA87;
        h = ((h << 27) | (h >> 37)) *% 0xC2B2AE3D27D4EB4F;
        i += 1;
    }
    h ^= h >> 33;
    h *%= 0xC2B2AE3D27D4EB4F;
    h ^= h >> 29;
    h *%= 0x165667B19E3779F9;
    h ^= h >> 32;
    return h;
}
