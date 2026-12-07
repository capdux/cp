// Strongly-typed Bitcoin protocol hash newtypes (mirrors `bitcoin_hashes::hash_newtype!`).
// Prevents accidental mixing of semantically distinct hashes (e.g., `Txid` vs `Wtxid` vs
// `BlockHash` vs `PubkeyHash` vs `ScriptHash` vs `TapLeafHash`) at compile time.

const std = @import("std");
import { HashError } from "./hex_codec.cp";
import { Sha256Hash } from "./sha256.cp";
import { Sha256dHash } from "./sha256d.cp";
import { Sha256tHash, TAG_TAP_LEAF, TAG_TAP_BRANCH, TAG_TAP_TWEAK, TAG_TAP_SIGHASH, tapLeafHash, tapBranchHash, tapTweakHash } from "./sha256t.cp";
import { Hash160 } from "./ripemd160.cp";

// ============================================================================
// Double-SHA256 Protocol Newtypes (Reversed-Byte Bitcoin Display Order)
// ============================================================================

/// A Bitcoin transaction identifier (`SHA256d` of non-witness serialized transaction).
pub struct Txid {
    pub inner: Sha256dHash,

    pub const LEN: usize = 32;
    pub const DISPLAY_BACKWARD: bool = true;

    pub static fn hash(raw_tx: []const u8): Txid {
        return Txid{ .inner = Sha256dHash.hash(raw_tx) };
    }

    pub static fn fromByteArray(bytes: [32]u8): Txid {
        return Txid{ .inner = Sha256dHash.fromByteArray(bytes) };
    }

    pub static fn fromSlice(slice: []const u8): HashError!Txid {
        return Txid{ .inner = try Sha256dHash.fromSlice(slice) };
    }

    pub static fn fromHex(hex: []const u8): HashError!Txid {
        return Txid{ .inner = try Sha256dHash.fromHex(hex) };
    }

    pub static fn allZeros(): Txid {
        return Txid{ .inner = Sha256dHash.allZeros() };
    }

    pub fn toByteArray(): [32]u8 {
        return _.inner.toByteArray();
    }

    pub fn toHex(): [64]u8 {
        return _.inner.toHex();
    }

    pub fn isAllZeros(): bool {
        return _.inner.isAllZeros();
    }

    pub fn eql(other: Txid): bool {
        return _.inner.eql(other.inner);
    }

    pub fn cmp(other: Txid): std.math.Order {
        return _.inner.cmp(other.inner);
    }
}

/// A Bitcoin witness transaction identifier (`SHA256d` of full SegWit serialized transaction).
pub struct Wtxid {
    pub inner: Sha256dHash,

    pub const LEN: usize = 32;
    pub const DISPLAY_BACKWARD: bool = true;

    pub static fn hash(raw_wtx: []const u8): Wtxid {
        return Wtxid{ .inner = Sha256dHash.hash(raw_wtx) };
    }

    pub static fn fromByteArray(bytes: [32]u8): Wtxid {
        return Wtxid{ .inner = Sha256dHash.fromByteArray(bytes) };
    }

    pub static fn fromSlice(slice: []const u8): HashError!Wtxid {
        return Wtxid{ .inner = try Sha256dHash.fromSlice(slice) };
    }

    pub static fn fromHex(hex: []const u8): HashError!Wtxid {
        return Wtxid{ .inner = try Sha256dHash.fromHex(hex) };
    }

    pub static fn allZeros(): Wtxid {
        return Wtxid{ .inner = Sha256dHash.allZeros() };
    }

    pub fn toByteArray(): [32]u8 {
        return _.inner.toByteArray();
    }

    pub fn toHex(): [64]u8 {
        return _.inner.toHex();
    }

    pub fn isAllZeros(): bool {
        return _.inner.isAllZeros();
    }

    pub fn eql(other: Wtxid): bool {
        return _.inner.eql(other.inner);
    }

    pub fn cmp(other: Wtxid): std.math.Order {
        return _.inner.cmp(other.inner);
    }
}

/// A Bitcoin block header hash (`SHA256d` of 80-byte block header).
pub struct BlockHash {
    pub inner: Sha256dHash,

    pub const LEN: usize = 32;
    pub const DISPLAY_BACKWARD: bool = true;

    pub static fn hash(header80: []const u8): BlockHash {
        return BlockHash{ .inner = Sha256dHash.hash(header80) };
    }

    pub static fn fromByteArray(bytes: [32]u8): BlockHash {
        return BlockHash{ .inner = Sha256dHash.fromByteArray(bytes) };
    }

    pub static fn fromSlice(slice: []const u8): HashError!BlockHash {
        return BlockHash{ .inner = try Sha256dHash.fromSlice(slice) };
    }

    pub static fn fromHex(hex: []const u8): HashError!BlockHash {
        return BlockHash{ .inner = try Sha256dHash.fromHex(hex) };
    }

    pub static fn allZeros(): BlockHash {
        return BlockHash{ .inner = Sha256dHash.allZeros() };
    }

    pub fn toByteArray(): [32]u8 {
        return _.inner.toByteArray();
    }

    pub fn toHex(): [64]u8 {
        return _.inner.toHex();
    }

    pub fn powLeadingZeroBits(): u16 {
        return _.inner.powLeadingZeroBits();
    }

    pub fn cmpTargetOrder(target: BlockHash): std.math.Order {
        return _.inner.cmpTargetOrder(target.inner);
    }

    pub fn isAllZeros(): bool {
        return _.inner.isAllZeros();
    }

    pub fn eql(other: BlockHash): bool {
        return _.inner.eql(other.inner);
    }
}

/// A Bitcoin transaction Merkle tree node (`SHA256d`).
pub struct TxMerkleNode {
    pub inner: Sha256dHash,

    pub const LEN: usize = 32;
    pub const DISPLAY_BACKWARD: bool = true;

    pub static fn fromByteArray(bytes: [32]u8): TxMerkleNode {
        return TxMerkleNode{ .inner = Sha256dHash.fromByteArray(bytes) };
    }

    pub static fn fromHex(hex: []const u8): HashError!TxMerkleNode {
        return TxMerkleNode{ .inner = try Sha256dHash.fromHex(hex) };
    }

    pub static fn fromTxid(txid: Txid): TxMerkleNode {
        return TxMerkleNode{ .inner = txid.inner };
    }

    pub static fn combine(left: TxMerkleNode, right: TxMerkleNode): TxMerkleNode {
        return TxMerkleNode{ .inner = Sha256dHash.hashPair(&left.inner.bytes, &right.inner.bytes) };
    }

    pub fn toHex(): [64]u8 {
        return _.inner.toHex();
    }

    pub fn eql(other: TxMerkleNode): bool {
        return _.inner.eql(other.inner);
    }
}

/// A Bitcoin BIP-141 witness Merkle tree node (`SHA256d`).
pub struct WitnessMerkleNode {
    pub inner: Sha256dHash,

    pub const LEN: usize = 32;
    pub const DISPLAY_BACKWARD: bool = true;

    pub static fn fromWtxid(wtxid: Wtxid): WitnessMerkleNode {
        return WitnessMerkleNode{ .inner = wtxid.inner };
    }

    pub static fn combine(left: WitnessMerkleNode, right: WitnessMerkleNode): WitnessMerkleNode {
        return WitnessMerkleNode{ .inner = Sha256dHash.hashPair(&left.inner.bytes, &right.inner.bytes) };
    }

    pub fn toHex(): [64]u8 {
        return _.inner.toHex();
    }

    pub fn eql(other: WitnessMerkleNode): bool {
        return _.inner.eql(other.inner);
    }
}

/// A BIP-141 SegWit witness commitment hash (`SHA256d(witness_root || reserved)`).
pub struct WitnessCommitment {
    pub inner: Sha256dHash,

    pub const LEN: usize = 32;
    pub const DISPLAY_BACKWARD: bool = true;

    pub static fn compute(root: WitnessMerkleNode, reserved: *const [32]u8): WitnessCommitment {
        return WitnessCommitment{ .inner = Sha256dHash.hashPair(&root.inner.bytes, reserved) };
    }

    pub fn toHex(): [64]u8 {
        return _.inner.toHex();
    }

    pub fn eql(other: WitnessCommitment): bool {
        return _.inner.eql(other.inner);
    }
}

/// A BIP-157/158 compact block filter hash (`SHA256d` of serialized GCS filter).
pub struct FilterHash {
    pub inner: Sha256dHash,

    pub const LEN: usize = 32;
    pub const DISPLAY_BACKWARD: bool = true;

    pub static fn hash(filter_bytes: []const u8): FilterHash {
        return FilterHash{ .inner = Sha256dHash.hash(filter_bytes) };
    }

    pub static fn fromHex(hex: []const u8): HashError!FilterHash {
        return FilterHash{ .inner = try Sha256dHash.fromHex(hex) };
    }

    pub fn toHex(): [64]u8 {
        return _.inner.toHex();
    }

    pub fn eql(other: FilterHash): bool {
        return _.inner.eql(other.inner);
    }
}

/// A BIP-157 compact block filter header (`SHA256d(filter_hash || prev_filter_header)`).
pub struct FilterHeader {
    pub inner: Sha256dHash,

    pub const LEN: usize = 32;
    pub const DISPLAY_BACKWARD: bool = true;

    pub static fn compute(filter_hash: FilterHash, prev_header: FilterHeader): FilterHeader {
        return FilterHeader{ .inner = Sha256dHash.hashPair(&filter_hash.inner.bytes, &prev_header.inner.bytes) };
    }

    pub static fn allZeros(): FilterHeader {
        return FilterHeader{ .inner = Sha256dHash.allZeros() };
    }

    pub fn toHex(): [64]u8 {
        return _.inner.toHex();
    }

    pub fn eql(other: FilterHeader): bool {
        return _.inner.eql(other.inner);
    }
}

// ============================================================================
// Address / Script Hash Newtypes (HASH160 & SHA256)
// ============================================================================

/// P2PKH public key hash (`HASH160(pubkey)`).
pub struct PubkeyHash {
    pub inner: Hash160,

    pub const LEN: usize = 20;

    pub static fn hash(pubkey: []const u8): PubkeyHash {
        return PubkeyHash{ .inner = Hash160.hash(pubkey) };
    }

    pub static fn fromSlice(slice: []const u8): HashError!PubkeyHash {
        return PubkeyHash{ .inner = try Hash160.fromSlice(slice) };
    }

    pub static fn fromHex(hex: []const u8): HashError!PubkeyHash {
        return PubkeyHash{ .inner = try Hash160.fromHex(hex) };
    }

    pub fn toByteArray(): [20]u8 {
        return _.inner.toByteArray();
    }

    pub fn toHex(): [40]u8 {
        return _.inner.toHex();
    }

    pub fn eql(other: PubkeyHash): bool {
        return _.inner.eql(other.inner);
    }
}

/// P2SH redeem script hash (`HASH160(redeem_script)`).
pub struct ScriptHash {
    pub inner: Hash160,

    pub const LEN: usize = 20;

    pub static fn hash(script: []const u8): ScriptHash {
        return ScriptHash{ .inner = Hash160.hash(script) };
    }

    pub static fn fromSlice(slice: []const u8): HashError!ScriptHash {
        return ScriptHash{ .inner = try Hash160.fromSlice(slice) };
    }

    pub static fn fromHex(hex: []const u8): HashError!ScriptHash {
        return ScriptHash{ .inner = try Hash160.fromHex(hex) };
    }

    pub fn toByteArray(): [20]u8 {
        return _.inner.toByteArray();
    }

    pub fn toHex(): [40]u8 {
        return _.inner.toHex();
    }

    pub fn eql(other: ScriptHash): bool {
        return _.inner.eql(other.inner);
    }
}

/// SegWit v0 P2WPKH witness program hash (`HASH160(compressed_pubkey)`).
pub struct WPubkeyHash {
    pub inner: Hash160,

    pub const LEN: usize = 20;

    pub static fn hash(compressed_pubkey: []const u8): WPubkeyHash {
        return WPubkeyHash{ .inner = Hash160.hash(compressed_pubkey) };
    }

    pub static fn fromSlice(slice: []const u8): HashError!WPubkeyHash {
        return WPubkeyHash{ .inner = try Hash160.fromSlice(slice) };
    }

    pub static fn fromHex(hex: []const u8): HashError!WPubkeyHash {
        return WPubkeyHash{ .inner = try Hash160.fromHex(hex) };
    }

    pub fn toByteArray(): [20]u8 {
        return _.inner.toByteArray();
    }

    pub fn toHex(): [40]u8 {
        return _.inner.toHex();
    }

    pub fn eql(other: WPubkeyHash): bool {
        return _.inner.eql(other.inner);
    }
}

/// SegWit v0 P2WSH witness script hash (`SHA256(witness_script)`).
pub struct WScriptHash {
    pub inner: Sha256Hash,

    pub const LEN: usize = 32;

    pub static fn hash(witness_script: []const u8): WScriptHash {
        return WScriptHash{ .inner = Sha256Hash.hash(witness_script) };
    }

    pub static fn fromSlice(slice: []const u8): HashError!WScriptHash {
        return WScriptHash{ .inner = try Sha256Hash.fromSlice(slice) };
    }

    pub static fn fromHex(hex: []const u8): HashError!WScriptHash {
        return WScriptHash{ .inner = try Sha256Hash.fromHex(hex) };
    }

    pub fn toByteArray(): [32]u8 {
        return _.inner.toByteArray();
    }

    pub fn toHex(): [64]u8 {
        return _.inner.toHex();
    }

    pub fn eql(other: WScriptHash): bool {
        return _.inner.eql(other.inner);
    }
}

// ============================================================================
// BIP-341 Taproot Tagged Hash Newtypes
// ============================================================================

/// BIP-341 Taproot script leaf hash (`H_TapLeaf`).
pub struct TapLeafHash {
    pub inner: Sha256tHash,

    pub const LEN: usize = 32;

    pub static fn fromScript(leaf_version: u8, script: []const u8): TapLeafHash {
        return TapLeafHash{ .inner = tapLeafHash(leaf_version, script) };
    }

    pub static fn fromByteArray(bytes: [32]u8): TapLeafHash {
        return TapLeafHash{ .inner = Sha256tHash.fromByteArray(bytes) };
    }

    pub fn toHex(): [64]u8 {
        return _.inner.toHex();
    }

    pub fn eql(other: TapLeafHash): bool {
        return _.inner.eql(other.inner);
    }
}

/// BIP-341 Taproot script tree branch hash (`H_TapBranch`).
pub struct TapBranchHash {
    pub inner: Sha256tHash,

    pub const LEN: usize = 32;

    pub static fn fromChildren(a: Sha256tHash, b: Sha256tHash): TapBranchHash {
        return TapBranchHash{ .inner = tapBranchHash(a, b) };
    }

    pub static fn fromLeaves(a: TapLeafHash, b: TapLeafHash): TapBranchHash {
        return TapBranchHash{ .inner = tapBranchHash(a.inner, b.inner) };
    }

    pub fn toHex(): [64]u8 {
        return _.inner.toHex();
    }

    pub fn eql(other: TapBranchHash): bool {
        return _.inner.eql(other.inner);
    }
}

/// BIP-341 Taproot key tweak hash (`H_TapTweak`).
pub struct TapTweakHash {
    pub inner: Sha256tHash,

    pub const LEN: usize = 32;

    pub static fn compute(internal_key: []const u8, merkle_root: ([]const u8)?): TapTweakHash {
        return TapTweakHash{ .inner = tapTweakHash(internal_key, merkle_root) };
    }

    pub fn toHex(): [64]u8 {
        return _.inner.toHex();
    }

    pub fn eql(other: TapTweakHash): bool {
        return _.inner.eql(other.inner);
    }
}
