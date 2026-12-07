// Standard Bitcoin Improvement Proposal (BIP) cryptographic hash constructions:
// - BIP-152 Compact Block short transaction IDs (`SipHash24` + `Sha256`)
// - BIP-158 Golomb-Coded Set (GCS) filter element hashing (`hashToRange`)
// - BIP-32 Hierarchical Deterministic wallet HMAC-SHA512 derivation
// - BIP-324 v2 P2P encrypted transport HKDF-SHA256 session key derivation
// - BIP-143 SegWit v0 & BIP-341 Taproot sighash preimage hashers

const std = @import("std");
import { Sha256Hash, Sha256Engine } from "./sha256.cp";
import { Sha256dHash, Sha256dEngine } from "./sha256d.cp";
import { Sha256tHash, Sha256tEngine, TAG_TAP_SIGHASH } from "./sha256t.cp";
import { HmacSha512, HmacSha512Engine } from "./hmac.cp";
import { HkdfSha256, HkdfError } from "./hkdf.cp";
import { SipHash24, SipHash24Engine } from "./siphash24.cp";
import { Txid, Wtxid, BlockHash, FilterHash, FilterHeader } from "./bitcoin_types.cp";

// ============================================================================
// BIP-152 Compact Blocks: 6-byte Short Transaction IDs
// ============================================================================

/// 128-bit SipHash-2-4 key `(k0, k1)` derived from a block header and 64-bit nonce (BIP-152).
pub struct ShortTxidKey {
    pub k0: u64,
    pub k1: u64,

    /// Derives `(k0, k1)` from `SHA256(header80 || le64(nonce))`.
    pub static fn fromHeaderAndNonce(header: []const u8, nonce: u64): ShortTxidKey {
        let eng = Sha256Engine.init();
        eng.input(header);
        eng.inputU64Le(nonce);
        const digest = eng.finalize();
        return ShortTxidKey.fromBytes(&digest.bytes);
    }

    pub static fn fromBytes(b: []const u8): ShortTxidKey {
        const k0 = @as(u64, b[0])
            | (@as(u64, b[1]) << 8)
            | (@as(u64, b[2]) << 16)
            | (@as(u64, b[3]) << 24)
            | (@as(u64, b[4]) << 32)
            | (@as(u64, b[5]) << 40)
            | (@as(u64, b[6]) << 48)
            | (@as(u64, b[7]) << 56);
        const k1 = @as(u64, b[8])
            | (@as(u64, b[9]) << 8)
            | (@as(u64, b[10]) << 16)
            | (@as(u64, b[11]) << 24)
            | (@as(u64, b[12]) << 32)
            | (@as(u64, b[13]) << 40)
            | (@as(u64, b[14]) << 48)
            | (@as(u64, b[15]) << 56);
        return ShortTxidKey{ .k0 = k0, .k1 = k1 };
    }

    /// Computes the 6-byte (48-bit) BIP-152 short transaction ID for `wtxid`.
    pub fn shortId(wtxid: Wtxid): [6]u8 {
        const sip = SipHash24.hashWithKeys(_.k0, _.k1, &wtxid.inner.bytes);
        let out: [6]u8 = undefined;
        @memcpy(&out, sip.bytes[0..6]);
        return out;
    }

    /// Computes the 6-byte short transaction ID from raw 32-byte txid/wtxid bytes.
    pub fn shortIdRaw(hash32: *const [32]u8): [6]u8 {
        const sip = SipHash24.hashWithKeys(_.k0, _.k1, hash32);
        let out: [6]u8 = undefined;
        @memcpy(&out, sip.bytes[0..6]);
        return out;
    }
}

// ============================================================================
// BIP-158 Compact Block Filters (Golomb-Coded Set Hashing)
// ============================================================================

/// BIP-158 default basic filter parameters (`P = 19`, `M = 784931`).
pub const BIP158_P: u8 = 19;
pub const BIP158_M: u64 = 784931;

/// Maps an arbitrary scriptPubKey element into `[0, range_f)` using SipHash-2-4
/// keyed by the first 16 bytes of the block hash, followed by Lemire's fast-range reduction.
pub fn bip158HashToRange(block_hash: BlockHash, element: []const u8, range_f: u64): u64 {
    const key = ShortTxidKey.fromBytes(&block_hash.inner.bytes);
    const h = SipHash24.hashWithKeys(key.k0, key.k1, element).asU64();
    const wide: u128 = @as(u128, h) * @as(u128, range_f);
    return @intCast(wide >> 64);
}

/// Computes the BIP-157 filter header chain step: `SHA256d(filter_hash || prev_header)`.
pub fn bip157NextFilterHeader(filter_bytes: []const u8, prev_header: FilterHeader): FilterHeader {
    const fh = FilterHash.hash(filter_bytes);
    return FilterHeader.compute(fh, prev_header);
}

// ============================================================================
// BIP-32 Hierarchical Deterministic Wallet HMAC-SHA512 Derivation
// ============================================================================

/// Split 64-byte BIP-32 HMAC-SHA512 output `(IL, IR)` = `(key_tweak, chain_code)`.
pub struct Bip32HashSplit {
    pub left: [32]u8,
    pub right: [32]u8,

    pub static fn fromHmac(mac: HmacSha512): Bip32HashSplit {
        let l: [32]u8 = undefined;
        let r: [32]u8 = undefined;
        @memcpy(&l, mac.bytes[0..32]);
        @memcpy(&r, mac.bytes[32..64]);
        return Bip32HashSplit{ .left = l, .right = r };
    }
}

/// Computes the BIP-32 master key HMAC: `HMAC-SHA512(key="Bitcoin seed", data=seed)`.
pub fn bip32MasterHash(seed: []const u8): Bip32HashSplit {
    const mac = HmacSha512.compute("Bitcoin seed", seed);
    return Bip32HashSplit.fromHmac(mac);
}

/// Computes a BIP-32 hardened child derivation HMAC:
/// `HMAC-SHA512(key=chain_code, data=0x00 || parent_privkey32 || be32(index))`.
pub fn bip32HardenedChildHash(
    chain_code: *const [32]u8,
    parent_privkey: *const [32]u8,
    index: u32,
): Bip32HashSplit {
    let eng = HmacSha512Engine.init(chain_code);
    eng.inputByte(0x00);
    eng.input(parent_privkey);
    const be_idx: [4]u8 = [
        @intCast((index >> 24) & 0xff),
        @intCast((index >> 16) & 0xff),
        @intCast((index >> 8) & 0xff),
        @intCast(index & 0xff),
    ];
    eng.input(&be_idx);
    return Bip32HashSplit.fromHmac(eng.finalize());
}

/// Computes a BIP-32 normal (non-hardened) child derivation HMAC:
/// `HMAC-SHA512(key=chain_code, data=parent_pubkey33 || be32(index))`.
pub fn bip32NormalChildHash(
    chain_code: *const [32]u8,
    parent_pubkey33: *const [33]u8,
    index: u32,
): Bip32HashSplit {
    let eng = HmacSha512Engine.init(chain_code);
    eng.input(parent_pubkey33);
    const be_idx: [4]u8 = [
        @intCast((index >> 24) & 0xff),
        @intCast((index >> 16) & 0xff),
        @intCast((index >> 8) & 0xff),
        @intCast(index & 0xff),
    ];
    eng.input(&be_idx);
    return Bip32HashSplit.fromHmac(eng.finalize());
}

// ============================================================================
// BIP-324 v2 P2P Encrypted Transport HKDF-SHA256 Key Derivation
// ============================================================================

/// Session key bundle derived by BIP-324 HKDF-SHA256 from shared ECDH secret + network magic.
pub struct Bip324SessionKeys {
    pub initiator_l: [32]u8,
    pub initiator_p: [32]u8,
    pub responder_l: [32]u8,
    pub responder_p: [32]u8,
    pub garbage_terminators: [32]u8,
    pub session_id: [32]u8,
}

/// Derives BIP-324 v2 P2P transport session keys using HKDF-SHA256.
pub fn bip324DeriveSessionKeys(
    network_magic: [4]u8,
    ecdh_secret: *const [32]u8,
): HkdfError!Bip324SessionKeys {
    const prefix = "bitcoin_v2_shared_secret";
    let salt: [28]u8 = undefined;
    @memcpy(salt[0..24], prefix);
    @memcpy(salt[24..28], &network_magic);

    const kdf = HkdfSha256.init(&salt, ecdh_secret);
    let keys: Bip324SessionKeys = undefined;
    try kdf.expand("initiator_L", &keys.initiator_l);
    try kdf.expand("initiator_P", &keys.initiator_p);
    try kdf.expand("responder_L", &keys.responder_l);
    try kdf.expand("responder_P", &keys.responder_p);
    try kdf.expand("garbage_terminators", &keys.garbage_terminators);
    try kdf.expand("session_id", &keys.session_id);
    return keys;
}

// ============================================================================
// BIP-143 SegWit v0 & BIP-341 Taproot Sighash Preimage Hashers
// ============================================================================

/// Streaming BIP-143 SegWit v0 sighash preimage builder (`SHA256d`).
pub struct SegwitV0SighashEngine {
    inner: Sha256dEngine,

    pub static fn init(): SegwitV0SighashEngine {
        return SegwitV0SighashEngine{ .inner = Sha256dEngine.init() };
    }

    pub fn writeVersion(*_, version: u32) {
        _.inner.inputU32Le(version);
    }

    pub fn writeHashPrevouts(*_, hash_prevouts: Sha256dHash) {
        _.inner.input(&hash_prevouts.bytes);
    }

    pub fn writeHashSequence(*_, hash_sequence: Sha256dHash) {
        _.inner.input(&hash_sequence.bytes);
    }

    pub fn writeOutpoint(*_, txid: Txid, vout: u32) {
        _.inner.input(&txid.inner.bytes);
        _.inner.inputU32Le(vout);
    }

    pub fn writeScriptCode(*_, script_code: []const u8) {
        writeCompactSizeSha256d(&_.inner, script_code.len);
        _.inner.input(script_code);
    }

    pub fn writeValue(*_, sats: u64) {
        _.inner.inputU64Le(sats);
    }

    pub fn writeSequence(*_, seq: u32) {
        _.inner.inputU32Le(seq);
    }

    pub fn writeHashOutputs(*_, hash_outputs: Sha256dHash) {
        _.inner.input(&hash_outputs.bytes);
    }

    pub fn writeLocktime(*_, locktime: u32) {
        _.inner.inputU32Le(locktime);
    }

    pub fn writeSighashType(*_, sighash_type: u32) {
        _.inner.inputU32Le(sighash_type);
    }

    pub fn finalize(): Sha256dHash {
        return _.inner.finalize();
    }
}

/// Streaming BIP-341 Taproot sighash preimage builder (`H_TapSighash`).
pub struct TaprootSighashEngine {
    inner: Sha256tEngine,

    pub static fn init(epoch: u8, hash_type: u8): TaprootSighashEngine {
        let eng = Sha256tEngine.fromTag(TAG_TAP_SIGHASH);
        eng.inputByte(epoch);
        eng.inputByte(hash_type);
        return TaprootSighashEngine{ .inner = eng };
    }

    pub fn writeVersion(*_, version: u32) {
        _.inner.inputU32Le(version);
    }

    pub fn writeLocktime(*_, locktime: u32) {
        _.inner.inputU32Le(locktime);
    }

    pub fn writeSha256(*_, h: Sha256Hash) {
        _.inner.input(&h.bytes);
    }

    pub fn writeSpendType(*_, spend_type: u8) {
        _.inner.inputByte(spend_type);
    }

    pub fn writeInputIndex(*_, idx: u32) {
        _.inner.inputU32Le(idx);
    }

    pub fn writeBytes(*_, data: []const u8) {
        _.inner.input(data);
    }

    pub fn finalize(): Sha256tHash {
        return _.inner.finalize();
    }
}

fn writeCompactSizeSha256d(eng: *Sha256dEngine, n: usize) {
    if (n < 0xfd) {
        eng.inputByte(@intCast(n));
    } else if (n <= 0xffff) {
        eng.inputByte(0xfd);
        eng.inputByte(@intCast(n & 0xff));
        eng.inputByte(@intCast((n >> 8) & 0xff));
    } else {
        eng.inputByte(0xfe);
        eng.inputU32Le(@intCast(n));
    }
}
