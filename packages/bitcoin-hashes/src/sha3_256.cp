// FIPS 202 SHA3-256 hash type and streaming engine (`bitcoin_hashes::sha3_256`).
// Reuses `std.crypto.hash.sha3.Sha3_256`.

const std = @import("std");
import { ctEq32, cmpBytes, bytesAllZero } from "./cmp.cp";
import { HashError, encodeHexLower, encodeHexUpper, decodeHexOptionalPrefix } from "./hex_codec.cp";

pub const SHA3_256_LEN: usize = 32;
pub const SHA3_256_RATE: usize = 136;

/// Streaming SHA3-256 hash engine (`bitcoin_hashes::sha3_256::HashEngine`).
pub struct Sha3_256Engine {
    inner: std.crypto.hash.sha3.Sha3_256,
    total_bytes: u64,

    pub static fn init(): Sha3_256Engine {
        return Sha3_256Engine{
            .inner = std.crypto.hash.sha3.Sha3_256.init(.{}),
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

    pub fn finalize(): Sha3_256Hash {
        let copy = _.inner;
        let digest: [SHA3_256_LEN]u8 = undefined;
        copy.final(&digest);
        return Sha3_256Hash{ .bytes = digest };
    }

    pub fn reset(*_) {
        _.inner = std.crypto.hash.sha3.Sha3_256.init(.{});
        _.total_bytes = 0;
    }
}

/// 32-byte FIPS 202 SHA3-256 digest (`bitcoin_hashes::sha3_256::Hash`).
pub struct Sha3_256Hash {
    pub bytes: [SHA3_256_LEN]u8,

    pub const LEN: usize = SHA3_256_LEN;
    pub const DISPLAY_BACKWARD: bool = false;

    pub static fn hash(data: []const u8): Sha3_256Hash {
        let eng = Sha3_256Engine.init();
        eng.input(data);
        return eng.finalize();
    }

    pub static fn engine(): Sha3_256Engine {
        return Sha3_256Engine.init();
    }

    pub static fn fromEngine(eng: Sha3_256Engine): Sha3_256Hash {
        return eng.finalize();
    }

    pub static fn fromByteArray(bytes: [SHA3_256_LEN]u8): Sha3_256Hash {
        return Sha3_256Hash{ .bytes = bytes };
    }

    pub static fn fromSlice(slice: []const u8): HashError!Sha3_256Hash {
        if (slice.len != SHA3_256_LEN) return HashError.InvalidLength;
        let out: [SHA3_256_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return Sha3_256Hash{ .bytes = out };
    }

    pub static fn fromHex(hex: []const u8): HashError!Sha3_256Hash {
        let out: [SHA3_256_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, false);
        return Sha3_256Hash{ .bytes = out };
    }

    pub static fn allZeros(): Sha3_256Hash {
        let out: [SHA3_256_LEN]u8 = undefined;
        @memset(&out, 0);
        return Sha3_256Hash{ .bytes = out };
    }

    pub fn toByteArray(): [SHA3_256_LEN]u8 {
        return _.bytes;
    }

    pub fn asSlice(*_): []const u8 {
        return &_.bytes;
    }

    pub fn toHex(): [64]u8 {
        let out: [64]u8 = undefined;
        * = encodeHexLower(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn toUpperHex(): [64]u8 {
        let out: [64]u8 = undefined;
        * = encodeHexUpper(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn isAllZeros(): bool {
        const res = bytesAllZero(&_.bytes);
        return res;
    }

    pub fn eql(other: Sha3_256Hash): bool {
        const res = ctEq32(&_.bytes, &other.bytes);
        return res;
    }

    pub fn cmp(other: Sha3_256Hash): std.math.Order {
        const res = cmpBytes(&_.bytes, &other.bytes);
        return res;
    }
}
