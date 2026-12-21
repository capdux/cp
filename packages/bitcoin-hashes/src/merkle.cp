// Bitcoin Merkle tree root calculation, branch proof verification, and witness commitment
// helpers built on `Sha256dHash`.

const std = @import("std");
import { Sha256dHash } from "./sha256d.cp";

/// Computes a single Bitcoin Merkle internal node: `SHA256d(left || right)`.
pub fn merkleParent(left: Sha256dHash, right: Sha256dHash): Sha256dHash {
    return Sha256dHash.hashPair(&left.bytes, &right.bytes);
}

/// Computes the Bitcoin Merkle root from a slice of leaf hashes (Txids / Wtxids).
/// Follows Satoshi's odd-leaf duplication rule: if a level has an odd number of nodes,
/// the final node is duplicated before pairing. Returns `null` if `leaves` is empty.
pub fn computeMerkleRoot(alloc: std.mem.Allocator, leaves: []const Sha256dHash): !Sha256dHash? {
    if (leaves.len == 0) return null;
    if (leaves.len == 1) return leaves[0];

    let current = try unsafe { alloc.dupe(Sha256dHash, leaves) };
    defer { unsafe { alloc.free(current); } }
    let len = current.len;

    while (len > 1) {
        let next_len: usize = 0;
        let i: usize = 0;
        while (i < len) {
            const left = current[i];
            const right = if (i + 1 < len) current[i + 1] else left;
            current[next_len] = merkleParent(left, right);
            next_len += 1;
            i += 2;
        }
        len = next_len;
    }

    return current[0];
}

/// Result of `computeMerkleRootWithMutationFlag`: includes CVE-2012-2459 duplicate-pair detection.
pub struct MerkleRootResult {
    pub root: Sha256dHash?,
    pub mutated: bool,
}

/// Computes the Bitcoin Merkle root and sets `mutated = true` if any adjacent sibling pair
/// at any level is identical (Bitcoin Core's CVE-2012-2459 malleability check).
pub fn computeMerkleRootWithMutationFlag(
    alloc: std.mem.Allocator,
    leaves: []const Sha256dHash,
): !MerkleRootResult {
    if (leaves.len == 0) {
        return MerkleRootResult{ .root = null, .mutated = false };
    }
    if (leaves.len == 1) {
        return MerkleRootResult{ .root = leaves[0], .mutated = false };
    }

    let current = try unsafe { alloc.dupe(Sha256dHash, leaves) };
    defer { unsafe { alloc.free(current); } }
    let len = current.len;
    let mutated = false;

    while (len > 1) {
        let next_len: usize = 0;
        let i: usize = 0;
        while (i < len) {
            const left = current[i];
            const has_right = (i + 1 < len);
            const right = if (has_right) current[i + 1] else left;
            if (has_right && left.eql(right)) {
                mutated = true;
            }
            current[next_len] = merkleParent(left, right);
            next_len += 1;
            i += 2;
        }
        len = next_len;
    }

    return MerkleRootResult{ .root = current[0], .mutated = mutated };
}

/// Verifies a Bitcoin Merkle inclusion proof for `leaf` at `index` against `expected_root`.
pub fn verifyMerkleProof(
    leaf: Sha256dHash,
    index: usize,
    branch: []const Sha256dHash,
    expected_root: Sha256dHash,
): bool {
    let cur = leaf;
    let idx = index;
    for (i of 0..branch.len) {
        const sibling = branch[i];
        if ((idx & 1) == 0) {
            cur = merkleParent(cur, sibling);
        } else {
            cur = merkleParent(sibling, cur);
        }
        idx >>= 1;
    }
    return cur.eql(expected_root);
}

/// Computes the BIP-141 SegWit witness commitment: `SHA256d(witness_root || witness_reserved_value)`.
pub fn computeWitnessCommitment(
    witness_root: Sha256dHash,
    witness_reserved_value: *const [32]u8,
): Sha256dHash {
    return Sha256dHash.hashPair(&witness_root.bytes, witness_reserved_value);
}
