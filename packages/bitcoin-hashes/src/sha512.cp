// SHA-512, SHA-512/256, and SHA-384 hash types and streaming engines
// (`bitcoin_hashes::sha512`, `bitcoin_hashes::sha512_256`, `bitcoin_hashes::sha384`).
// Reuses `cap:crypto` (`sha512Raw`) and `std.crypto.hash.sha2`.

const std = @import("std");
import { sha512Raw } from "cap:crypto";
import { ctEq32, ctEq48, ctEq64, cmpBytes, bytesAllZero } from "./cmp.cp";
import { HashError, encodeHexLower, encodeHexUpper, decodeHexOptionalPrefix } from "./hex_codec.cp";

pub const SHA512_LEN: usize = 64;
pub const SHA512_BLOCK_SIZE: usize = 128;
pub const SHA512_256_LEN: usize = 32;
pub const SHA384_LEN: usize = 48;

/// Streaming SHA-512 hash engine (`bitcoin_hashes::sha512::HashEngine`).
pub struct Sha512Engine {
    inner: std.crypto.hash.sha2.Sha512,
    total_bytes: u64,

    pub static fn init(): Sha512Engine {
        return Sha512Engine{
            .inner = std.crypto.hash.sha2.Sha512.init(.{}),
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

    pub fn finalize(): Sha512Hash {
        let copy = _.inner;
        let digest: [SHA512_LEN]u8 = undefined;
        copy.final(&digest);
        return Sha512Hash{ .bytes = digest };
    }

    pub fn reset(*_) {
        _.inner = std.crypto.hash.sha2.Sha512.init(.{});
        _.total_bytes = 0;
    }
}

/// 64-byte SHA-512 digest (`bitcoin_hashes::sha512::Hash`).
pub struct Sha512Hash {
    pub bytes: [SHA512_LEN]u8,

    pub const LEN: usize = SHA512_LEN;
    pub const DISPLAY_BACKWARD: bool = false;

    pub static fn hash(data: []const u8): Sha512Hash {
        let out: [SHA512_LEN]u8 = undefined;
        sha512Raw(&out, data);
        return Sha512Hash{ .bytes = out };
    }

    pub static fn hashTwo(a: []const u8, b: []const u8): Sha512Hash {
        let eng = Sha512Engine.init();
        eng.input(a);
        eng.input(b);
        return eng.finalize();
    }

    pub static fn engine(): Sha512Engine {
        return Sha512Engine.init();
    }

    pub static fn fromEngine(eng: Sha512Engine): Sha512Hash {
        return eng.finalize();
    }

    pub static fn fromByteArray(bytes: [SHA512_LEN]u8): Sha512Hash {
        return Sha512Hash{ .bytes = bytes };
    }

    pub static fn fromSlice(slice: []const u8): HashError!Sha512Hash {
        if (slice.len != SHA512_LEN) return HashError.InvalidLength;
        let out: [SHA512_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return Sha512Hash{ .bytes = out };
    }

    pub static fn fromHex(hex: []const u8): HashError!Sha512Hash {
        let out: [SHA512_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, false);
        return Sha512Hash{ .bytes = out };
    }

    pub static fn allZeros(): Sha512Hash {
        let out: [SHA512_LEN]u8 = undefined;
        @memset(&out, 0);
        return Sha512Hash{ .bytes = out };
    }

    pub fn toByteArray(): [SHA512_LEN]u8 {
        return _.bytes;
    }

    pub fn asSlice(*_): []const u8 {
        return &_.bytes;
    }

    pub fn toHex(): [128]u8 {
        let out: [128]u8 = undefined;
        * = encodeHexLower(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn toUpperHex(): [128]u8 {
        let out: [128]u8 = undefined;
        * = encodeHexUpper(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn isAllZeros(): bool {
        const res = bytesAllZero(&_.bytes);
        return res;
    }

    pub fn eql(other: Sha512Hash): bool {
        const res = ctEq64(&_.bytes, &other.bytes);
        return res;
    }

    pub fn cmp(other: Sha512Hash): std.math.Order {
        const res = cmpBytes(&_.bytes, &other.bytes);
        return res;
    }
}

/// Streaming SHA-512/256 hash engine (`bitcoin_hashes::sha512_256::HashEngine`).
pub struct Sha512_256Engine {
    inner: std.crypto.hash.sha2.Sha512_256,
    total_bytes: u64,

    pub static fn init(): Sha512_256Engine {
        return Sha512_256Engine{
            .inner = std.crypto.hash.sha2.Sha512_256.init(.{}),
            .total_bytes = 0,
        };
    }

    pub fn input(*_, data: []const u8) {
        _.inner.update(data);
        _.total_bytes += @as(u64, data.len);
    }

    pub fn nBytesHashed(): u64 {
        return _.total_bytes;
    }

    pub fn finalize(): Sha512_256Hash {
        let copy = _.inner;
        let digest: [SHA512_256_LEN]u8 = undefined;
        copy.final(&digest);
        return Sha512_256Hash{ .bytes = digest };
    }

    pub fn reset(*_) {
        _.inner = std.crypto.hash.sha2.Sha512_256.init(.{});
        _.total_bytes = 0;
    }
}

/// 32-byte FIPS 180-4 SHA-512/256 digest (`bitcoin_hashes::sha512_256::Hash`).
pub struct Sha512_256Hash {
    pub bytes: [SHA512_256_LEN]u8,

    pub const LEN: usize = SHA512_256_LEN;
    pub const DISPLAY_BACKWARD: bool = false;

    pub static fn hash(data: []const u8): Sha512_256Hash {
        let eng = Sha512_256Engine.init();
        eng.input(data);
        return eng.finalize();
    }

    pub static fn engine(): Sha512_256Engine {
        return Sha512_256Engine.init();
    }

    pub static fn fromEngine(eng: Sha512_256Engine): Sha512_256Hash {
        return eng.finalize();
    }

    pub static fn fromByteArray(bytes: [SHA512_256_LEN]u8): Sha512_256Hash {
        return Sha512_256Hash{ .bytes = bytes };
    }

    pub static fn fromSlice(slice: []const u8): HashError!Sha512_256Hash {
        if (slice.len != SHA512_256_LEN) return HashError.InvalidLength;
        let out: [SHA512_256_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return Sha512_256Hash{ .bytes = out };
    }

    pub static fn fromHex(hex: []const u8): HashError!Sha512_256Hash {
        let out: [SHA512_256_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, false);
        return Sha512_256Hash{ .bytes = out };
    }

    pub static fn allZeros(): Sha512_256Hash {
        let out: [SHA512_256_LEN]u8 = undefined;
        @memset(&out, 0);
        return Sha512_256Hash{ .bytes = out };
    }

    pub fn toByteArray(): [SHA512_256_LEN]u8 {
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

    pub fn eql(other: Sha512_256Hash): bool {
        const res = ctEq32(&_.bytes, &other.bytes);
        return res;
    }

    pub fn cmp(other: Sha512_256Hash): std.math.Order {
        const res = cmpBytes(&_.bytes, &other.bytes);
        return res;
    }
}

/// Streaming SHA-384 hash engine (`bitcoin_hashes::sha384::HashEngine`).
pub struct Sha384Engine {
    inner: std.crypto.hash.sha2.Sha384,
    total_bytes: u64,

    pub static fn init(): Sha384Engine {
        return Sha384Engine{
            .inner = std.crypto.hash.sha2.Sha384.init(.{}),
            .total_bytes = 0,
        };
    }

    pub fn input(*_, data: []const u8) {
        _.inner.update(data);
        _.total_bytes += @as(u64, data.len);
    }

    pub fn nBytesHashed(): u64 {
        return _.total_bytes;
    }

    pub fn finalize(): Sha384Hash {
        let copy = _.inner;
        let digest: [SHA384_LEN]u8 = undefined;
        copy.final(&digest);
        return Sha384Hash{ .bytes = digest };
    }

    pub fn reset(*_) {
        _.inner = std.crypto.hash.sha2.Sha384.init(.{});
        _.total_bytes = 0;
    }
}

/// 48-byte FIPS 180-4 SHA-384 digest (`bitcoin_hashes::sha384::Hash`).
pub struct Sha384Hash {
    pub bytes: [SHA384_LEN]u8,

    pub const LEN: usize = SHA384_LEN;
    pub const DISPLAY_BACKWARD: bool = false;

    pub static fn hash(data: []const u8): Sha384Hash {
        let eng = Sha384Engine.init();
        eng.input(data);
        return eng.finalize();
    }

    pub static fn engine(): Sha384Engine {
        return Sha384Engine.init();
    }

    pub static fn fromEngine(eng: Sha384Engine): Sha384Hash {
        return eng.finalize();
    }

    pub static fn fromByteArray(bytes: [SHA384_LEN]u8): Sha384Hash {
        return Sha384Hash{ .bytes = bytes };
    }

    pub static fn fromSlice(slice: []const u8): HashError!Sha384Hash {
        if (slice.len != SHA384_LEN) return HashError.InvalidLength;
        let out: [SHA384_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return Sha384Hash{ .bytes = out };
    }

    pub static fn fromHex(hex: []const u8): HashError!Sha384Hash {
        let out: [SHA384_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, false);
        return Sha384Hash{ .bytes = out };
    }

    pub static fn allZeros(): Sha384Hash {
        let out: [SHA384_LEN]u8 = undefined;
        @memset(&out, 0);
        return Sha384Hash{ .bytes = out };
    }

    pub fn toByteArray(): [SHA384_LEN]u8 {
        return _.bytes;
    }

    pub fn asSlice(*_): []const u8 {
        return &_.bytes;
    }

    pub fn toHex(): [96]u8 {
        let out: [96]u8 = undefined;
        * = encodeHexLower(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn eql(other: Sha384Hash): bool {
        const res = ctEq48(&_.bytes, &other.bytes);
        return res;
    }

    pub fn cmp(other: Sha384Hash): std.math.Order {
        const res = cmpBytes(&_.bytes, &other.bytes);
        return res;
    }
}
