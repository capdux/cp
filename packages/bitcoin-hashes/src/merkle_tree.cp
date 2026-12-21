// Full Bitcoin Merkle Tree (`BitcoinMerkleTree`), inclusion proof builder (`MerkleProof`),
// and BIP-341 Taproot script tree builder & verifier (`TaprootScriptTree`).

const std = @import("std");
import { ManagedVec } from "cap:col";

import { HashError } from "./hex_codec.cp";
import { Sha256dHash } from "./sha256d.cp";
import { Sha256tHash, tapLeafHash, tapBranchHash } from "./sha256t.cp";
import { merkleParent, verifyMerkleProof } from "./merkle.cp";
import { merkleParentBatch4 } from "./sha256_simd.cp";

/// Owned Bitcoin Merkle inclusion proof for a leaf at `leaf_index`.
pub struct MerkleProof {
    pub leaf_index: usize,
    pub siblings: []Sha256dHash,
    allocator: std.mem.Allocator,

    pub fn verify(leaf: Sha256dHash, expected_root: Sha256dHash): bool {
        return verifyMerkleProof(leaf, _.leaf_index, _.siblings, expected_root);
    }

    pub fn depth(): usize {
        return _.siblings.len;
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.siblings); }
    }
}

/// Materialized Bitcoin Merkle tree storing all tree levels bottom-up for fast
/// O(log N) proof extraction. Uses 4-way SIMD `merkleParentBatch4` for large levels.
pub struct BitcoinMerkleTree {
    allocator: std.mem.Allocator,
    levels: std.ArrayList([]Sha256dHash),
    leaf_count: usize,

    /// Builds a complete Bitcoin Merkle tree from `leaves`.
    pub static fn build(alloc: std.mem.Allocator, leaves: []const Sha256dHash): !BitcoinMerkleTree {
        let levels = ManagedVec<[]Sha256dHash>.init(alloc);
        errdefer {
            for (i of 0..levels.items.len) {
                unsafe { alloc.free(levels.items[i]); }
            }
            levels.deinit();
        }

        if (leaves.len == 0) {
            return BitcoinMerkleTree{
                .allocator = alloc,
                .levels = levels,
                .leaf_count = 0,
            };
        }

        let cur = try unsafe { alloc.dupe(Sha256dHash, leaves) };
        try levels.push(cur);

        while (cur.len > 1) {
            const next_len = (cur.len + 1) / 2;
            let next = try unsafe { alloc.alloc(Sha256dHash, next_len) };
            errdefer { unsafe { alloc.free(next); } }

            let out_idx: usize = 0;
            let i: usize = 0;
            // Process 4 parent pairs at a time via 4-lane SIMD when >= 8 children remain
            while (i + 8 <= cur.len) {
                const lefts: [4]Sha256dHash = [cur[i], cur[i + 2], cur[i + 4], cur[i + 6]];
                const rights: [4]Sha256dHash = [cur[i + 1], cur[i + 3], cur[i + 5], cur[i + 7]];
                const parents = merkleParentBatch4(lefts, rights);
                next[out_idx] = parents[0];
                next[out_idx + 1] = parents[1];
                next[out_idx + 2] = parents[2];
                next[out_idx + 3] = parents[3];
                out_idx += 4;
                i += 8;
            }
            while (i < cur.len) {
                const left = cur[i];
                const right = if (i + 1 < cur.len) cur[i + 1] else left;
                next[out_idx] = merkleParent(left, right);
                out_idx += 1;
                i += 2;
            }

            try levels.push(next);
            cur = next;
        }

        return BitcoinMerkleTree{
            .allocator = alloc,
            .levels = levels,
            .leaf_count = leaves.len,
        };
    }

    /// Returns the Merkle root, or `null` if the tree was built from zero leaves.
    pub fn root(): Sha256dHash? {
        if (_.levels.items.len == 0) return null;
        const top = _.levels.items[_.levels.items.len - 1];
        return top[0];
    }

    /// Returns the number of leaves in the tree.
    pub fn leafCount(): usize {
        return _.leaf_count;
    }

    /// Returns the height (number of levels) of the tree.
    pub fn height(): usize {
        return _.levels.items.len;
    }

    /// Generates an owned `MerkleProof` for the leaf at `index`.
    pub fn generateProof(alloc: std.mem.Allocator, index: usize): !MerkleProof {
        if (index >= _.leaf_count || _.levels.items.len == 0) {
            return HashError.InvalidLength;
        }
        const proof_len = _.levels.items.len - 1;
        let siblings = try unsafe { alloc.alloc(Sha256dHash, proof_len) };
        let idx = index;
        for (lvl of 0..proof_len) {
            const level_nodes = _.levels.items[lvl];
            const sib_idx = if ((idx & 1) == 0) idx + 1 else idx - 1;
            siblings[lvl] = if (sib_idx < level_nodes.len) level_nodes[sib_idx] else level_nodes[idx];
            idx >>= 1;
        }
        return MerkleProof{
            .leaf_index = index,
            .siblings = siblings,
            .allocator = alloc,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.levels.items.len) {
            unsafe { _.allocator.free(_.levels.items[i]); }
        }
        _.levels.deinit(_.allocator);
    }
}

/// BIP-341 Taproot script leaf entry `(leaf_version, script_bytes)`.
pub struct TapLeafSpec {
    pub leaf_version: u8,
    pub script: []const u8,
}

/// Verifies a BIP-341 Taproot control-block Merkle path from `leaf_hash` to `expected_root`.
/// Because `TapBranch` sorts its children lexicographically, no direction bits are needed.
pub fn verifyTaprootMerklePath(
    leaf_hash: Sha256tHash,
    path: []const Sha256tHash,
    expected_root: Sha256tHash,
): bool {
    let cur = leaf_hash;
    for (i of 0..path.len) {
        cur = tapBranchHash(cur, path[i]);
    }
    return cur.eql(expected_root);
}

/// Computes the balanced BIP-341 Taproot script tree root from a list of `TapLeafSpec`s.
pub fn computeTaprootTreeRoot(alloc: std.mem.Allocator, specs: []const TapLeafSpec): !Sha256tHash? {
    if (specs.len == 0) return null;

    let nodes = try unsafe { alloc.alloc(Sha256tHash, specs.len) };
    defer { unsafe { alloc.free(nodes); } }
    for (i of 0..specs.len) {
        nodes[i] = tapLeafHash(specs[i].leaf_version, specs[i].script);
    }

    let len = nodes.len;
    while (len > 1) {
        let next_len: usize = 0;
        let i: usize = 0;
        while (i < len) {
            if (i + 1 < len) {
                nodes[next_len] = tapBranchHash(nodes[i], nodes[i + 1]);
            } else {
                nodes[next_len] = nodes[i];
            }
            next_len += 1;
            i += 2;
        }
        len = next_len;
    }

    return nodes[0];
}
