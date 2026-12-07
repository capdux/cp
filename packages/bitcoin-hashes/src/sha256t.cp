// BIP-340 Tagged SHA-256 hashes (`bitcoin_hashes::sha256t`).
// Computes `SHA256(SHA256(tag) || SHA256(tag) || msg)` using a precomputed `Midstate`
// so domain-separated Bitcoin hashes (Taproot, Schnorr BIP-340, TapSighash) avoid
// re-hashing the 64-byte tag prefix on every invocation.

const std = @import("std");
import { ctEq32, cmpBytes, bytesAllZero } from "./cmp.cp";
import { HashError, encodeHexLower, encodeHexUpper, decodeHexOptionalPrefix } from "./hex_codec.cp";
import { Sha256Hash, Sha256Engine, Midstate, SHA256_LEN } from "./sha256.cp";

pub const SHA256T_LEN: usize = SHA256_LEN;

/// Domain-separated tagged SHA-256 hash engine (`bitcoin_hashes::sha256t::HashEngine`).
pub struct Sha256tEngine {
    inner: Sha256Engine,

    /// Initializes a tagged engine from a domain tag string (computes tag midstate).
    pub static fn fromTag(tag: []const u8): Sha256tEngine {
        const ms = Midstate.hashTag(tag);
        return Sha256tEngine{ .inner = Sha256Engine.fromMidstate(ms) };
    }

    /// Initializes a tagged engine directly from a precomputed `Midstate`.
    pub static fn fromMidstate(ms: Midstate): Sha256tEngine {
        return Sha256tEngine{ .inner = Sha256Engine.fromMidstate(ms) };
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

    pub fn finalize(): Sha256tHash {
        const h = _.inner.finalize();
        return Sha256tHash{ .bytes = h.bytes };
    }
}

/// 32-byte tagged SHA-256 digest (`bitcoin_hashes::sha256t::Hash`).
pub struct Sha256tHash {
    pub bytes: [SHA256T_LEN]u8,

    pub const LEN: usize = SHA256T_LEN;
    pub const DISPLAY_BACKWARD: bool = false;

    /// Computes a BIP-340 tagged hash `SHA256(SHA256(tag) || SHA256(tag) || data)`.
    pub static fn hashWithTag(tag: []const u8, data: []const u8): Sha256tHash {
        let eng = Sha256tEngine.fromTag(tag);
        eng.input(data);
        return eng.finalize();
    }

    /// Computes a tagged hash from a precomputed `Midstate`.
    pub static fn hashWithMidstate(ms: Midstate, data: []const u8): Sha256tHash {
        let eng = Sha256tEngine.fromMidstate(ms);
        eng.input(data);
        return eng.finalize();
    }

    /// Computes a tagged hash over two concatenated byte slices `a || b`.
    pub static fn hashTwoWithTag(tag: []const u8, a: []const u8, b: []const u8): Sha256tHash {
        let eng = Sha256tEngine.fromTag(tag);
        eng.input(a);
        eng.input(b);
        return eng.finalize();
    }

    /// Computes a tagged hash over three concatenated byte slices `a || b || c`.
    pub static fn hashThreeWithTag(tag: []const u8, a: []const u8, b: []const u8, c: []const u8): Sha256tHash {
        let eng = Sha256tEngine.fromTag(tag);
        eng.input(a);
        eng.input(b);
        eng.input(c);
        return eng.finalize();
    }

    pub static fn fromByteArray(bytes: [SHA256T_LEN]u8): Sha256tHash {
        return Sha256tHash{ .bytes = bytes };
    }

    pub static fn fromSlice(slice: []const u8): HashError!Sha256tHash {
        if (slice.len != SHA256T_LEN) return HashError.InvalidLength;
        let out: [SHA256T_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return Sha256tHash{ .bytes = out };
    }

    pub static fn fromHex(hex: []const u8): HashError!Sha256tHash {
        let out: [SHA256T_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, false);
        return Sha256tHash{ .bytes = out };
    }

    pub static fn allZeros(): Sha256tHash {
        return Sha256tHash{ .bytes = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] };
    }

    pub fn toByteArray(): [SHA256T_LEN]u8 {
        return _.bytes;
    }

    pub fn asSlice(*_): []const u8 {
        return &_.bytes;
    }

    pub fn asSha256(): Sha256Hash {
        return Sha256Hash{ .bytes = _.bytes };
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

    pub fn eql(other: Sha256tHash): bool {
        const res = ctEq32(&_.bytes, &other.bytes);
        return res;
    }

    pub fn cmp(other: Sha256tHash): std.math.Order {
        const res = cmpBytes(&_.bytes, &other.bytes);
        return res;
    }
}

/// Standard BIP-340 / BIP-341 / BIP-342 Bitcoin tagged-hash domain names.
pub const TAG_BIP340_AUX: []const u8 = "BIP0340/aux";
pub const TAG_BIP340_NONCE: []const u8 = "BIP0340/nonce";
pub const TAG_BIP340_CHALLENGE: []const u8 = "BIP0340/challenge";
pub const TAG_TAP_LEAF: []const u8 = "TapLeaf";
pub const TAG_TAP_BRANCH: []const u8 = "TapBranch";
pub const TAG_TAP_TWEAK: []const u8 = "TapTweak";
pub const TAG_TAP_SIGHASH: []const u8 = "TapSighash";

/// Computes a BIP-340 Schnorr challenge hash: `H_BIP0340/challenge(rx || pk || msg)`.
pub fn bip340Challenge(rx: []const u8, pk: []const u8, msg: []const u8): Sha256tHash {
    return Sha256tHash.hashThreeWithTag(TAG_BIP340_CHALLENGE, rx, pk, msg);
}

/// Computes a BIP-341 TapLeaf hash: `H_TapLeaf(leaf_version || compact_size(script) || script)`.
pub fn tapLeafHash(leaf_version: u8, script: []const u8): Sha256tHash {
    let eng = Sha256tEngine.fromTag(TAG_TAP_LEAF);
    eng.inputByte(leaf_version);
    // CompactSize encoding for script length
    if (script.len < 0xfd) {
        eng.inputByte(@intCast(script.len));
    } else if (script.len <= 0xffff) {
        eng.inputByte(0xfd);
        eng.inputByte(@intCast(script.len & 0xff));
        eng.inputByte(@intCast((script.len >> 8) & 0xff));
    } else {
        eng.inputByte(0xfe);
        eng.inputU32Le(@intCast(script.len));
    }
    eng.input(script);
    return eng.finalize();
}

/// Computes a BIP-341 TapBranch hash by lexicographically sorting `left` and `right` first.
pub fn tapBranchHash(a: Sha256tHash, b: Sha256tHash): Sha256tHash {
    if (a.cmp(b) == .gt) {
        return Sha256tHash.hashTwoWithTag(TAG_TAP_BRANCH, &b.bytes, &a.bytes);
    }
    return Sha256tHash.hashTwoWithTag(TAG_TAP_BRANCH, &a.bytes, &b.bytes);
}

/// Computes a BIP-341 TapTweak hash: `H_TapTweak(internal_key || merkle_root_opt)`.
pub fn tapTweakHash(internal_key: []const u8, merkle_root: ([]const u8)?): Sha256tHash {
    let eng = Sha256tEngine.fromTag(TAG_TAP_TWEAK);
    eng.input(internal_key);
    if (root := merkle_root) {
        eng.input(root);
    }
    return eng.finalize();
}
