// RIPEMD-160 and Bitcoin HASH160 (`RIPEMD160(SHA256(x))`) hash types and engines
// (`bitcoin_hashes::ripemd160` and `bitcoin_hashes::hash160`).
// Reuses the existing `ripemd` package (`Ripemd160`) and `cap:crypto` (`sha256Raw`).

const std = @import("std");
import { sha256Raw } from "cap:crypto";
import { Ripemd160 } from "ripemd";
import { ctEq20, cmpBytes, bytesAllZero } from "./cmp.cp";
import { HashError, encodeHexLower, encodeHexUpper, decodeHexOptionalPrefix } from "./hex_codec.cp";
import { Sha256Engine } from "./sha256.cp";

pub const RIPEMD160_LEN: usize = 20;
pub const RIPEMD160_BLOCK_SIZE: usize = 64;
pub const HASH160_LEN: usize = 20;

/// Streaming RIPEMD-160 hash engine (`bitcoin_hashes::ripemd160::HashEngine`).
pub struct Ripemd160Engine {
    inner: Ripemd160,

    pub static fn init(): Ripemd160Engine {
        return Ripemd160Engine{ .inner = Ripemd160.new() };
    }

    pub fn input(*_, data: []const u8) {
        _.inner.updateStr(data);
    }

    pub fn inputByte(*_, b: u8) {
        const arr: [1]u8 = [b];
        _.inner.updateStr(&arr);
    }

    pub fn nBytesHashed(): u64 {
        return _.inner.total_len;
    }

    pub fn finalize(): Ripemd160Hash {
        let copy = _.inner;
        let out: [RIPEMD160_LEN]u8 = undefined;
        copy.finalize(&out);
        return Ripemd160Hash{ .bytes = out };
    }

    pub fn reset(*_) {
        _.inner.reset();
    }
}

/// 20-byte RIPEMD-160 digest (`bitcoin_hashes::ripemd160::Hash`, Bitcoin Script `OP_RIPEMD160`).
pub struct Ripemd160Hash {
    pub bytes: [RIPEMD160_LEN]u8,

    pub const LEN: usize = RIPEMD160_LEN;
    pub const DISPLAY_BACKWARD: bool = false;

    pub static fn hash(data: []const u8): Ripemd160Hash {
        let eng = Ripemd160Engine.init();
        eng.input(data);
        return eng.finalize();
    }

    pub static fn engine(): Ripemd160Engine {
        return Ripemd160Engine.init();
    }

    pub static fn fromEngine(eng: Ripemd160Engine): Ripemd160Hash {
        return eng.finalize();
    }

    pub static fn fromByteArray(bytes: [RIPEMD160_LEN]u8): Ripemd160Hash {
        return Ripemd160Hash{ .bytes = bytes };
    }

    pub static fn fromSlice(slice: []const u8): HashError!Ripemd160Hash {
        if (slice.len != RIPEMD160_LEN) return HashError.InvalidLength;
        let out: [RIPEMD160_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return Ripemd160Hash{ .bytes = out };
    }

    pub static fn fromHex(hex: []const u8): HashError!Ripemd160Hash {
        let out: [RIPEMD160_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, false);
        return Ripemd160Hash{ .bytes = out };
    }

    pub static fn allZeros(): Ripemd160Hash {
        let out: [RIPEMD160_LEN]u8 = undefined;
        @memset(&out, 0);
        return Ripemd160Hash{ .bytes = out };
    }

    pub fn toByteArray(): [RIPEMD160_LEN]u8 {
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

    pub fn eql(other: Ripemd160Hash): bool {
        const res = ctEq20(&_.bytes, &other.bytes);
        return res;
    }

    pub fn cmp(other: Ripemd160Hash): std.math.Order {
        const res = cmpBytes(&_.bytes, &other.bytes);
        return res;
    }
}

/// Streaming Bitcoin HASH160 engine (`RIPEMD160(SHA256(stream))`, `bitcoin_hashes::hash160::HashEngine`).
pub struct Hash160Engine {
    inner: Sha256Engine,

    pub static fn init(): Hash160Engine {
        return Hash160Engine{ .inner = Sha256Engine.init() };
    }

    pub fn input(*_, data: []const u8) {
        _.inner.input(data);
    }

    pub fn inputByte(*_, b: u8) {
        _.inner.inputByte(b);
    }

    pub fn nBytesHashed(): u64 {
        return _.inner.nBytesHashed();
    }

    pub fn finalize(): Hash160 {
        const sha = _.inner.finalize();
        const rmd = Ripemd160Hash.hash(&sha.bytes);
        return Hash160{ .bytes = rmd.bytes };
    }

    pub fn reset(*_) {
        _.inner.reset();
    }
}

/// 20-byte Bitcoin HASH160 digest (`RIPEMD160(SHA256(x))`, used for P2PKH / P2SH / P2WPKH addresses).
pub struct Hash160 {
    pub bytes: [HASH160_LEN]u8,

    pub const LEN: usize = HASH160_LEN;
    pub const DISPLAY_BACKWARD: bool = false;

    pub static fn hash(data: []const u8): Hash160 {
        let sha: [32]u8 = undefined;
        sha256Raw(&sha, data);
        const rmd = Ripemd160Hash.hash(&sha);
        return Hash160{ .bytes = rmd.bytes };
    }

    pub static fn engine(): Hash160Engine {
        return Hash160Engine.init();
    }

    pub static fn fromEngine(eng: Hash160Engine): Hash160 {
        return eng.finalize();
    }

    pub static fn fromByteArray(bytes: [HASH160_LEN]u8): Hash160 {
        return Hash160{ .bytes = bytes };
    }

    pub static fn fromSlice(slice: []const u8): HashError!Hash160 {
        if (slice.len != HASH160_LEN) return HashError.InvalidLength;
        let out: [HASH160_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return Hash160{ .bytes = out };
    }

    pub static fn fromHex(hex: []const u8): HashError!Hash160 {
        let out: [HASH160_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, false);
        return Hash160{ .bytes = out };
    }

    pub static fn allZeros(): Hash160 {
        let out: [HASH160_LEN]u8 = undefined;
        @memset(&out, 0);
        return Hash160{ .bytes = out };
    }

    pub fn toByteArray(): [HASH160_LEN]u8 {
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

    pub fn eql(other: Hash160): bool {
        const res = ctEq20(&_.bytes, &other.bytes);
        return res;
    }

    pub fn cmp(other: Hash160): std.math.Order {
        const res = cmpBytes(&_.bytes, &other.bytes);
        return res;
    }
}
