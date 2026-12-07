// Double SHA-256 (`SHA256(SHA256(x))`, `bitcoin_hashes::sha256d`).
// Used throughout Bitcoin for Txid, Wtxid, BlockHash, and Merkle tree nodes.
// Displays and parses hex strings in reversed byte order (`DISPLAY_BACKWARD = true`)
// matching Bitcoin Core RPC and block explorer conventions.

const std = @import("std");
import { sha256Raw } from "cap:crypto";
import { ctEq32, cmpBytes, cmpBytesReversed, bytesAllZero } from "./cmp.cp";
import {
    HashError,
    encodeHexLower,
    encodeHexUpper,
    encodeHexReversedLower,
    encodeHexReversedUpper,
    decodeHexExact,
    decodeHexReversedExact,
    decodeHexOptionalPrefix,
} from "./hex_codec.cp";
import { Sha256Hash, Sha256Engine, SHA256_LEN } from "./sha256.cp";

pub const SHA256D_LEN: usize = SHA256_LEN;

/// Streaming double-SHA-256 hash engine (`bitcoin_hashes::sha256d::HashEngine`).
pub struct Sha256dEngine {
    inner: Sha256Engine,

    pub static fn init(): Sha256dEngine {
        return Sha256dEngine{ .inner = Sha256Engine.init() };
    }

    pub fn input(*_, data: []const u8) {
        _.inner.input(data);
    }

    pub fn inputByte(*_, b: u8) {
        _.inner.inputByte(b);
    }

    pub fn inputU32Le(*_, v: u32) {
        _.inner.inputU32Le(v);
    }

    pub fn inputU64Le(*_, v: u64) {
        _.inner.inputU64Le(v);
    }

    pub fn nBytesHashed(): u64 {
        return _.inner.nBytesHashed();
    }

    /// Finalizes `SHA256(SHA256(stream))`.
    pub fn finalize(): Sha256dHash {
        const first = _.inner.finalize();
        let second: [SHA256D_LEN]u8 = undefined;
        sha256Raw(&second, &first.bytes);
        return Sha256dHash{ .bytes = second };
    }

    pub fn reset(*_) {
        _.inner.reset();
    }
}

/// 32-byte double-SHA-256 digest (`bitcoin_hashes::sha256d::Hash`).
/// Note: `toHex()` and `fromHex()` use Bitcoin's reversed byte order (`DISPLAY_BACKWARD = true`).
pub struct Sha256dHash {
    pub bytes: [SHA256D_LEN]u8,

    pub const LEN: usize = SHA256D_LEN;
    pub const DISPLAY_BACKWARD: bool = true;

    /// Computes `SHA256(SHA256(data))`.
    pub static fn hash(data: []const u8): Sha256dHash {
        let first: [SHA256D_LEN]u8 = undefined;
        let second: [SHA256D_LEN]u8 = undefined;
        sha256Raw(&first, data);
        sha256Raw(&second, &first);
        return Sha256dHash{ .bytes = second };
    }

    /// Computes `SHA256(SHA256(a || b))` (used for Bitcoin Merkle tree internal nodes).
    pub static fn hashPair(a: []const u8, b: []const u8): Sha256dHash {
        let eng = Sha256dEngine.init();
        eng.input(a);
        eng.input(b);
        return eng.finalize();
    }

    pub static fn engine(): Sha256dEngine {
        return Sha256dEngine.init();
    }

    pub static fn fromEngine(eng: Sha256dEngine): Sha256dHash {
        return eng.finalize();
    }

    pub static fn fromByteArray(bytes: [SHA256D_LEN]u8): Sha256dHash {
        return Sha256dHash{ .bytes = bytes };
    }

    pub static fn fromSlice(slice: []const u8): HashError!Sha256dHash {
        if (slice.len != SHA256D_LEN) return HashError.InvalidLength;
        let out: [SHA256D_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return Sha256dHash{ .bytes = out };
    }

    /// Parses a Bitcoin display-order (reversed-byte) 64-char hex string.
    pub static fn fromHex(hex: []const u8): HashError!Sha256dHash {
        let out: [SHA256D_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, true);
        return Sha256dHash{ .bytes = out };
    }

    /// Parses a raw forward-byte-order 64-char hex string.
    pub static fn fromForwardHex(hex: []const u8): HashError!Sha256dHash {
        let out: [SHA256D_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, false);
        return Sha256dHash{ .bytes = out };
    }

    pub static fn allZeros(): Sha256dHash {
        return Sha256dHash{ .bytes = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] };
    }

    pub fn toByteArray(): [SHA256D_LEN]u8 {
        return _.bytes;
    }

    pub fn asSlice(*_): []const u8 {
        return &_.bytes;
    }

    /// Converts to raw `Sha256Hash` preserving internal byte order.
    pub fn asSha256(): Sha256Hash {
        return Sha256Hash{ .bytes = _.bytes };
    }

    /// Encodes in Bitcoin reversed-byte display order (`DISPLAY_BACKWARD = true`).
    pub fn toHex(): [64]u8 {
        let out: [64]u8 = undefined;
        * = encodeHexReversedLower(&_.bytes, &out) catch unreachable;
        return out;
    }

    /// Encodes in uppercase Bitcoin reversed-byte display order.
    pub fn toUpperHex(): [64]u8 {
        let out: [64]u8 = undefined;
        * = encodeHexReversedUpper(&_.bytes, &out) catch unreachable;
        return out;
    }

    /// Encodes in raw forward byte order.
    pub fn toForwardHex(): [64]u8 {
        let out: [64]u8 = undefined;
        * = encodeHexLower(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn isAllZeros(): bool {
        const res = bytesAllZero(&_.bytes);
        return res;
    }

    pub fn eql(other: Sha256dHash): bool {
        const res = ctEq32(&_.bytes, &other.bytes);
        return res;
    }

    pub fn cmp(other: Sha256dHash): std.math.Order {
        const res = cmpBytes(&_.bytes, &other.bytes);
        return res;
    }

    /// Compares in Bitcoin display (reversed-byte / little-endian uint256) order,
    /// used for proof-of-work target comparison (`block_hash <= target`).
    pub fn cmpTargetOrder(other: Sha256dHash): std.math.Order {
        const res = cmpBytesReversed(&_.bytes, &other.bytes);
        return res;
    }

    /// Counts leading zero bits in Bitcoin display (reversed-byte) order (PoW difficulty).
    pub fn powLeadingZeroBits(): u16 {
        let bits: u16 = 0;
        let i: usize = SHA256D_LEN;
        while (i > 0) {
            i -= 1;
            if (_.bytes[i] == 0) {
                bits += 8;
            } else {
                bits += @as(u16, @clz(_.bytes[i]));
                break;
            }
        }
        return bits;
    }
}
