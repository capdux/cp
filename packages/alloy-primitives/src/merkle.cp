// Ethereum Merkle tree, Merkle Patricia Trie (MPT) compact/HP encoding, EIP-4844 versioned hashes,
// and ordered trie root computation built directly on alloy-primitives B256 / Keccak256 / RLP
const std = @import("std");
import { AlloyErr, Ordering, cmpBytes, rlpEncodeBytes, rlpEncodeLength } from "./errors.cp";
import { B256, keccak256 } from "./fixed_bytes.cp";
import { Keccak256, keccak256Raw, keccak256ConcatRaw, KECCAK256_EMPTY_BYTES } from "./keccak.cp";
import { RlpEncoder } from "./rlp_codec.cp";

// Root hash of an empty Ethereum Merkle Patricia Trie: keccak256(0x80)
// 0x56e81f171bcc55a6ff8345e692c0f86e5b48e01b996cadc001622fb5e363b421
pub const EMPTY_ROOT_HASH: B256 = B256{
    bytes: [
        0x56, 0xe8, 0x1f, 0x17, 0x1b, 0xcc, 0x55, 0xa6,
        0xff, 0x83, 0x45, 0xe6, 0x92, 0xc0, 0xf8, 0x6e,
        0x5b, 0x48, 0xe0, 0x1b, 0x99, 0x6c, 0xad, 0xc0,
        0x01, 0x62, 0x2f, 0xb5, 0xe3, 0x63, 0xb4, 0x21,
    ],
};

// Empty ommers / uncles hash: keccak256(0xc0)
// 0x1dcc4de8dec75d7aab85b567b6ccd41ad312451b948a7413f0a142fd40d49347
pub const EMPTY_OMMER_ROOT_HASH: B256 = B256{
    bytes: [
        0x1d, 0xcc, 0x4d, 0xe8, 0xde, 0xc7, 0x5d, 0x7a,
        0xab, 0x85, 0xb5, 0x67, 0xb6, 0xcc, 0xd4, 0x1a,
        0xd3, 0x12, 0x45, 0x1b, 0x94, 0x8a, 0x74, 0x13,
        0xf0, 0xa1, 0x42, 0xfd, 0x40, 0xd4, 0x93, 0x47,
    ],
};

// EIP-4844 KZG versioned hash prefix byte
pub const VERSIONED_HASH_VERSION_KZG: u8 = 0x01;

// Compute EIP-4844 versioned hash from a 48-byte KZG commitment:
// 0x01 || sha256(commitment)[1..32]
pub fn kzgToVersionedHash(commitment48: [48]u8): B256 {
    let digest: [32]u8 = [0; 32];
    std.crypto.hash.sha2.Sha256.hash(&commitment48, &digest, .{});
    digest[0] = VERSIONED_HASH_VERSION_KZG;
    return B256.fromArray(digest);
}

pub fn isValidKzgVersionedHash(h: B256): bool {
    return h.bytes[0] == VERSIONED_HASH_VERSION_KZG;
}

// Convert byte slice to nibbles (4-bit values 0..15)
pub fn bytesToNibbles(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let out = unsafe { alloc.alloc(u8, data.len * 2) }?;
    let i: usize = 0;
    while (i < data.len) {
        out[i * 2] = data[i] >> 4;
        out[i * 2 + 1] = data[i] & 0x0f;
        i += 1;
    }
    return out;
}

// Convert even-length nibbles back to bytes
pub fn nibblesToBytes(alloc: std.mem.Allocator, nibbles: []const u8): ![]u8 {
    if ((nibbles.len & 1) != 0) {
        return AlloyErr.OddLength;
    }
    const n = nibbles.len / 2;
    let out = unsafe { alloc.alloc(u8, n) }?;
    let i: usize = 0;
    while (i < n) {
        out[i] = ((nibbles[i * 2] & 0x0f) << 4) | (nibbles[i * 2 + 1] & 0x0f);
        i += 1;
    }
    return out;
}

// Yellow Paper Appendix C: Hex-Prefix (HP) compact encoding for MPT extension/leaf paths
pub fn hpEncode(alloc: std.mem.Allocator, nibbles: []const u8, is_leaf: bool): ![]u8 {
    const flag: u8 = if (is_leaf) 2 else 0;
    const is_odd = (nibbles.len & 1) == 1;
    const out_len = nibbles.len / 2 + 1;
    let out = unsafe { alloc.alloc(u8, out_len) }?;
    if (is_odd) {
        out[0] = ((flag + 1) << 4) | (nibbles[0] & 0x0f);
        let i: usize = 1;
        let out_idx: usize = 1;
        while (i + 1 < nibbles.len) {
            out[out_idx] = ((nibbles[i] & 0x0f) << 4) | (nibbles[i + 1] & 0x0f);
            i += 2;
            out_idx += 1;
        }
    } else {
        out[0] = flag << 4;
        let i: usize = 0;
        let out_idx: usize = 1;
        while (i + 1 < nibbles.len) {
            out[out_idx] = ((nibbles[i] & 0x0f) << 4) | (nibbles[i + 1] & 0x0f);
            i += 2;
            out_idx += 1;
        }
    }
    return out;
}

pub struct HpDecoded {
    pub nibbles: []u8;
    pub is_leaf: bool;
    pub alloc: std.mem.Allocator;

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.nibbles); }
    }
}

pub fn hpDecode(alloc: std.mem.Allocator, encoded: []const u8): !HpDecoded {
    if (encoded.len == 0) {
        return AlloyErr.EmptyInput;
    }
    const first_nibble = encoded[0] >> 4;
    const is_leaf = (first_nibble & 2) != 0;
    const is_odd = (first_nibble & 1) != 0;
    const nibble_count = (encoded.len - 1) * 2 + (if (is_odd) 1 as usize else 0 as usize);
    let out = unsafe { alloc.alloc(u8, nibble_count) }?;
    let pos: usize = 0;
    if (is_odd) {
        out[0] = encoded[0] & 0x0f;
        pos = 1;
    }
    let i: usize = 1;
    while (i < encoded.len) {
        out[pos] = encoded[i] >> 4;
        out[pos + 1] = encoded[i] & 0x0f;
        pos += 2;
        i += 1;
    }
    return HpDecoded{
        nibbles: out,
        is_leaf: is_leaf,
        alloc: alloc,
    };
}

// Compute common prefix length between two nibble slices
pub fn commonNibblePrefixLen(a: []const u8, b: []const u8): usize {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len && a[i] == b[i]) {
        i += 1;
    }
    return i;
}

// Binary Keccak-256 Merkle tree (OpenZeppelin / Solidity StandardMerkleTree compatible)
pub fn hashPairSorted(a: B256, b: B256): B256 {
    if (a.cmp(b).isLe()) {
        return B256.fromArray(keccak256ConcatRaw(&a.bytes, &b.bytes));
    }
    return B256.fromArray(keccak256ConcatRaw(&b.bytes, &a.bytes));
}

pub fn hashPairOrdered(left: B256, right: B256): B256 {
    return B256.fromArray(keccak256ConcatRaw(&left.bytes, &right.bytes));
}

pub struct MerkleTree {
    pub alloc: std.mem.Allocator;
    pub leaves: std.ArrayListUnmanaged(B256) = std.ArrayListUnmanaged(B256).empty,
    pub sorted_pairs: bool = true;

    pub static fn init(alloc: std.mem.Allocator, sorted_pairs: bool): MerkleTree {
        return MerkleTree{
            alloc: alloc,
            leaves: std.ArrayListUnmanaged(B256).empty,
            sorted_pairs: sorted_pairs,
        };
    }

    pub fn deinit(*_) {
        _.leaves.deinit(_.alloc);
    }

    pub fn addLeaf(*_, leaf: B256): !void {
        _.leaves.append(_.alloc, leaf)?;
    }

    pub fn addRawLeaf(*_, data: []const u8): !void {
        _.leaves.append(_.alloc, keccak256(data))?;
    }

    pub fn leafCount(): usize {
        return _.leaves.items.len;
    }

    pub fn computeRoot(): !B256 {
        if (_.leaves.items.len == 0) {
            return B256.ZERO;
        }
        if (_.leaves.items.len == 1) {
            return _.leaves.items[0];
        }
        let level: std.ArrayListUnmanaged(B256) = std.ArrayListUnmanaged(B256).empty;
        defer level.deinit(_.alloc);
        level.appendSlice(_.alloc, _.leaves.items)?;

        while (level.items.len > 1) {
            let next: std.ArrayListUnmanaged(B256) = std.ArrayListUnmanaged(B256).empty;
            errdefer next.deinit(_.alloc);
            let i: usize = 0;
            while (i < level.items.len) {
                if (i + 1 < level.items.len) {
                    const parent = if (_.sorted_pairs)
                        hashPairSorted(level.items[i], level.items[i + 1])
                    else
                        hashPairOrdered(level.items[i], level.items[i + 1]);
                    next.append(_.alloc, parent)?;
                } else {
                    next.append(_.alloc, level.items[i])?;
                }
                i += 2;
            }
            level.deinit(_.alloc);
            level = next;
        }
        return level.items[0];
    }

    // Generate Merkle inclusion proof for leaf at `leaf_index`
    pub fn generateProof(alloc: std.mem.Allocator, leaf_index: usize): ![]B256 {
        if (leaf_index >= _.leaves.items.len) {
            return AlloyErr.OutOfBounds;
        }
        let proof: std.ArrayListUnmanaged(B256) = std.ArrayListUnmanaged(B256).empty;
        errdefer proof.deinit(alloc);
        if (_.leaves.items.len <= 1) {
            return proof.toOwnedSlice(alloc);
        }

        let level: std.ArrayListUnmanaged(B256) = std.ArrayListUnmanaged(B256).empty;
        defer level.deinit(alloc);
        level.appendSlice(alloc, _.leaves.items)?;
        let idx = leaf_index;

        while (level.items.len > 1) {
            const sibling = if ((idx & 1) == 0) idx + 1 else idx - 1;
            if (sibling < level.items.len) {
                proof.append(alloc, level.items[sibling])?;
            }
            let next: std.ArrayListUnmanaged(B256) = std.ArrayListUnmanaged(B256).empty;
            errdefer next.deinit(alloc);
            let i: usize = 0;
            while (i < level.items.len) {
                if (i + 1 < level.items.len) {
                    const parent = if (_.sorted_pairs)
                        hashPairSorted(level.items[i], level.items[i + 1])
                    else
                        hashPairOrdered(level.items[i], level.items[i + 1]);
                    next.append(alloc, parent)?;
                } else {
                    next.append(alloc, level.items[i])?;
                }
                i += 2;
            }
            level.deinit(alloc);
            level = next;
            idx /= 2;
        }
        return proof.toOwnedSlice(alloc);
    }
}

// Verify a sorted-pair Merkle proof against expected root
pub fn verifyMerkleProofSorted(root: B256, leaf: B256, proof: []const B256): bool {
    let computed = leaf;
    let i: usize = 0;
    while (i < proof.len) {
        computed = hashPairSorted(computed, proof[i]);
        i += 1;
    }
    return computed.eql(root);
}

// Verify a positional (ordered) Merkle proof against expected root
pub fn verifyMerkleProofOrdered(root: B256, leaf: B256, leaf_index: usize, proof: []const B256): bool {
    let computed = leaf;
    let idx = leaf_index;
    let i: usize = 0;
    while (i < proof.len) {
        if ((idx & 1) == 0) {
            computed = hashPairOrdered(computed, proof[i]);
        } else {
            computed = hashPairOrdered(proof[i], computed);
        }
        idx /= 2;
        i += 1;
    }
    return computed.eql(root);
}

// Compute Ethereum storage slot for Solidity mapping(K => V) at base_slot:
// keccak256(abi.encode(key_word, base_slot))
pub fn mappingStorageSlot(key_word: B256, base_slot: B256): B256 {
    return B256.fromArray(keccak256ConcatRaw(&key_word.bytes, &base_slot.bytes));
}

// Compute Ethereum storage slot for dynamic array elements at base_slot:
// keccak256(base_slot) + index
pub fn arrayElementSlot(base_slot: B256, index: u64): B256 {
    const start_hash = keccak256(&base_slot.bytes);
    let arr: [32]u8 = start_hash.bytes;
    let carry: u64 = index;
    let i: usize = 32;
    while (i > 0 && carry > 0) {
        i -= 1;
        const sum = (arr[i] as u64) + (carry & 0xff);
        arr[i] = (sum & 0xff) as u8;
        carry = (carry >> 8) + (sum >> 8);
    }
    return B256.fromArray(arr);
}
