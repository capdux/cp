// SHA-1 hash type and streaming engine (`bitcoin_hashes::sha1`).
// Reuses `cap:crypto` (`sha1Raw`) for one-shot hashing and `std.crypto.hash.Sha1` for streaming.

const std = @import("std");
import { sha1Raw } from "cap:crypto";
import { ctEq20, cmpBytes, bytesAllZero } from "./cmp.cp";
import { HashError, encodeHexLower, encodeHexUpper, decodeHexOptionalPrefix } from "./hex_codec.cp";

pub const SHA1_LEN: usize = 20;
pub const SHA1_BLOCK_SIZE: usize = 64;

/// Streaming SHA-1 hash engine (`bitcoin_hashes::sha1::HashEngine`).
pub struct Sha1Engine {
    inner: std.crypto.hash.Sha1,
    total_bytes: u64,

    pub static fn init(): Sha1Engine {
        return Sha1Engine{
            .inner = std.crypto.hash.Sha1.init(.{}),
            .total_bytes = 0,
        };
    }

    pub fn input(*_, data: []const u8) {
        _.inner.update(data);
        _.total_bytes += @as(u64, data.len);
    }

    pub fn inputByte(*_, b: u8) {
        const arr: [1]u8 = [b];
        _.input(&arr);
    }

    pub fn nBytesHashed(): u64 {
        return _.total_bytes;
    }

    pub fn finalize(): Sha1Hash {
        let copy = _.inner;
        let digest: [SHA1_LEN]u8 = undefined;
        copy.final(&digest);
        return Sha1Hash{ .bytes = digest };
    }

    pub fn reset(*_) {
        _.inner = std.crypto.hash.Sha1.init(.{});
        _.total_bytes = 0;
    }
}

/// 20-byte SHA-1 digest (`bitcoin_hashes::sha1::Hash`, used by Bitcoin Script `OP_SHA1`).
pub struct Sha1Hash {
    pub bytes: [SHA1_LEN]u8,

    pub const LEN: usize = SHA1_LEN;
    pub const DISPLAY_BACKWARD: bool = false;

    pub static fn hash(data: []const u8): Sha1Hash {
        let out: [SHA1_LEN]u8 = undefined;
        sha1Raw(&out, data);
        return Sha1Hash{ .bytes = out };
    }

    pub static fn engine(): Sha1Engine {
        return Sha1Engine.init();
    }

    pub static fn fromEngine(eng: Sha1Engine): Sha1Hash {
        return eng.finalize();
    }

    pub static fn fromByteArray(bytes: [SHA1_LEN]u8): Sha1Hash {
        return Sha1Hash{ .bytes = bytes };
    }

    pub static fn fromSlice(slice: []const u8): HashError!Sha1Hash {
        if (slice.len != SHA1_LEN) return HashError.InvalidLength;
        let out: [SHA1_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return Sha1Hash{ .bytes = out };
    }

    pub static fn fromHex(hex: []const u8): HashError!Sha1Hash {
        let out: [SHA1_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, false);
        return Sha1Hash{ .bytes = out };
    }

    pub static fn allZeros(): Sha1Hash {
        let out: [SHA1_LEN]u8 = undefined;
        @memset(&out, 0);
        return Sha1Hash{ .bytes = out };
    }

    pub fn toByteArray(): [SHA1_LEN]u8 {
        return _.bytes;
    }

    pub fn asSlice(*_): []const u8 {
        return &_.bytes;
    }

    pub fn toHex(): [40]u8 {
        let out: [40]u8 = undefined;
        * = encodeHexLower(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn toUpperHex(): [40]u8 {
        let out: [40]u8 = undefined;
        * = encodeHexUpper(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn isAllZeros(): bool {
        const res = bytesAllZero(&_.bytes);
        return res;
    }

    pub fn eql(other: Sha1Hash): bool {
        const res = ctEq20(&_.bytes, &other.bytes);
        return res;
    }

    pub fn cmp(other: Sha1Hash): std.math.Order {
        const res = cmpBytes(&_.bytes, &other.bytes);
        return res;
    }
}
