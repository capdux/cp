// Extended FixedBytes utilities, bit-level operations, Hamming distance, trie nibble helpers,
// rkyv-like archived views, and JSON Schema metadata (matching bits/macros.rs, bits/fixed.rs, bits/rkyv.rs, bits/schemars.rs)
const std = @import("std");
import { AlloyErr, Ordering } from "./errors.cp";
import { hexEncodePrefixed, hexDecodeToSlice } from "./hex_codec.cp";
import { B8, B16, B32, B64, B96, B128, B160, B256, B512, B1024, B2048, FixedBytes, Selector } from "./fixed_bytes.cp";
import { Address } from "./address.cp";
import { U256 } from "./uint256.cp";

// Compute Hamming distance (number of differing bits) between two B256 values
pub fn b256HammingDistance(a: B256, b: B256): usize {
    return a.bitXor(b).countOnes();
}

// Compute number of matching leading bits between two B256 values (useful for Kademlia / MPT)
pub fn b256CommonPrefixBits(a: B256, b: B256): usize {
    return a.bitXor(b).leadingZeros();
}

// Compute number of matching leading nibbles (4-bit units) for Merkle Patricia Trie keys
pub fn b256CommonPrefixNibbles(a: B256, b: B256): usize {
    return b256CommonPrefixBits(a, b) / 4;
}

// Extract the i-th 4-bit nibble (0..63) of a B256 key
pub fn b256Nibble(v: B256, nibble_idx: usize): u8 {
    if (nibble_idx >= 64) { return 0; }
    const b = v.bytes[nibble_idx / 2];
    if ((nibble_idx & 1) == 0) {
        return b >> 4;
    }
    return b & 0x0f;
}

// Unpack B256 into 64 nibbles (each 0..15)
pub fn b256ToNibbles(v: B256): [64]u8 {
    let out: [64]u8 = [0; 64];
    let i: usize = 0;
    while (i < 32) {
        out[i * 2] = v.bytes[i] >> 4;
        out[i * 2 + 1] = v.bytes[i] & 0x0f;
        i += 1;
    }
    return out;
}

// Pack 64 nibbles back into a B256
pub fn b256FromNibbles(nibbles: [64]u8): B256 {
    let out = B256.zero();
    let i: usize = 0;
    while (i < 32) {
        out.bytes[i] = ((nibbles[i * 2] & 0x0f) << 4) | (nibbles[i * 2 + 1] & 0x0f);
        i += 1;
    }
    return out;
}

// Increment / decrement B256 as big-endian 256-bit counter (returns null on overflow/underflow)
pub fn b256CheckedInc(v: B256): B256? {
    const next = U256.fromB256(v).checkedAdd(U256.ONE) orelse return null;
    return next.toB256();
}

pub fn b256CheckedDec(v: B256): B256? {
    const prev = U256.fromB256(v).checkedSub(U256.ONE) orelse return null;
    return prev.toB256();
}

// Split B256 into two B128 halves (high, low)
pub struct B256Split {
    pub high: B128;
    pub low: B128;
}

pub fn b256Split(v: B256): B256Split {
    let hi = B128.zero();
    let lo = B128.zero();
    @memcpy(&hi.bytes, v.bytes[0..16]);
    @memcpy(&lo.bytes, v.bytes[16..32]);
    return B256Split{ high: hi, low: lo };
}

pub fn b256Join(high: B128, low: B128): B256 {
    let out = B256.zero();
    @memcpy(out.bytes[0..16], &high.bytes);
    @memcpy(out.bytes[16..32], &low.bytes);
    return out;
}

// Split B512 into two B256 halves (e.g., secp256k1 uncompressed pubkey X and Y coordinates)
pub struct B512Split {
    pub high: B256;
    pub low: B256;
}

pub fn b512Split(v: B512): B512Split {
    let hi = B256.zero();
    let lo = B256.zero();
    @memcpy(&hi.bytes, v.bytes[0..32]);
    @memcpy(&lo.bytes, v.bytes[32..64]);
    return B512Split{ high: hi, low: lo };
}

pub fn b512Join(high: B256, low: B256): B512 {
    let out = B512.zero();
    @memcpy(out.bytes[0..32], &high.bytes);
    @memcpy(out.bytes[32..64], &low.bytes);
    return out;
}

// Convert B64 <-> u64 (big-endian and little-endian)
pub fn b64FromU64Be(v: u64): B64 {
    let out = B64.zero();
    std.mem.writeInt(u64, &out.bytes, v, .big);
    return out;
}

pub fn b64ToU64Be(v: B64): u64 {
    return std.mem.readInt(u64, &v.bytes, .big);
}

pub fn b64FromU64Le(v: u64): B64 {
    let out = B64.zero();
    std.mem.writeInt(u64, &out.bytes, v, .little);
    return out;
}

pub fn b64ToU64Le(v: B64): u64 {
    return std.mem.readInt(u64, &v.bytes, .little);
}

// Convert B32 / Selector <-> u32
pub fn selectorFromU32Be(v: u32): Selector {
    let out = Selector.zero();
    std.mem.writeInt(u32, &out.bytes, v, .big);
    return out;
}

pub fn selectorToU32Be(s: Selector): u32 {
    return std.mem.readInt(u32, &s.bytes, .big);
}

// Convert B256 <-> [4]u64 big-endian words
pub fn b256ToU64WordsBe(v: B256): [4]u64 {
    return [
        std.mem.readInt(u64, v.bytes[0..8], .big),
        std.mem.readInt(u64, v.bytes[8..16], .big),
        std.mem.readInt(u64, v.bytes[16..24], .big),
        std.mem.readInt(u64, v.bytes[24..32], .big),
    ];
}

pub fn b256FromU64WordsBe(words: [4]u64): B256 {
    let out = B256.zero();
    std.mem.writeInt(u64, out.bytes[0..8], words[0], .big);
    std.mem.writeInt(u64, out.bytes[8..16], words[1], .big);
    std.mem.writeInt(u64, out.bytes[16..24], words[2], .big);
    std.mem.writeInt(u64, out.bytes[24..32], words[3], .big);
    return out;
}

// Zero-copy archived views (matching bits/rkyv.rs)
pub struct ArchivedAddress {
    pub raw: []const u8;

    pub static fn fromBytes(buf: []const u8): !ArchivedAddress {
        if (buf.len < 20) {
            return AlloyErr.InvalidAddressLength;
        }
        return ArchivedAddress{ raw: buf[0..20] };
    }

    pub fn toAddress(): Address {
        let a = Address.zero();
        @memcpy(&a.bytes, _.raw[0..20]);
        return a;
    }

    pub fn eqlAddress(other: Address): bool {
        return std.mem.eql(u8, _.raw[0..20], &other.bytes);
    }
}

pub struct ArchivedB256 {
    pub raw: []const u8;

    pub static fn fromBytes(buf: []const u8): !ArchivedB256 {
        if (buf.len < 32) {
            return AlloyErr.InvalidFixedBytesLength;
        }
        return ArchivedB256{ raw: buf[0..32] };
    }

    pub fn toB256(): B256 {
        let b = B256.zero();
        @memcpy(&b.bytes, _.raw[0..32]);
        return b;
    }

    pub fn eqlB256(other: B256): bool {
        return std.mem.eql(u8, _.raw[0..32], &other.bytes);
    }
}

// JSON Schema descriptors for Ethereum primitive types (matching bits/schemars.rs)
pub struct SchemaDescriptor {
    pub title: string;
    pub json_type: string;
    pub pattern: string;
    pub min_length: usize;
    pub max_length: usize;
}

pub fn schemaForAddress(): SchemaDescriptor {
    return SchemaDescriptor{
        title: "Address",
        json_type: "string",
        pattern: "^0x[0-9a-fA-F]{40}$",
        min_length: 42,
        max_length: 42,
    };
}

pub fn schemaForB256(): SchemaDescriptor {
    return SchemaDescriptor{
        title: "B256",
        json_type: "string",
        pattern: "^0x[0-9a-fA-F]{64}$",
        min_length: 66,
        max_length: 66,
    };
}

pub fn schemaForSelector(): SchemaDescriptor {
    return SchemaDescriptor{
        title: "Selector",
        json_type: "string",
        pattern: "^0x[0-9a-fA-F]{8}$",
        min_length: 10,
        max_length: 10,
    };
}

pub fn schemaForBytes(): SchemaDescriptor {
    return SchemaDescriptor{
        title: "Bytes",
        json_type: "string",
        pattern: "^0x([0-9a-fA-F]{2})*$",
        min_length: 2,
        max_length: 0,
    };
}

pub fn schemaForBloom(): SchemaDescriptor {
    return SchemaDescriptor{
        title: "Bloom",
        json_type: "string",
        pattern: "^0x[0-9a-fA-F]{512}$",
        min_length: 514,
        max_length: 514,
    };
}

// Check if a FixedBytes-sized ASCII string is printable ASCII
pub fn isAsciiPrintable(data: []const u8): bool {
    let i: usize = 0;
    while (i < data.len) {
        if (data[i] < 0x20 || data[i] > 0x7e) {
            return false;
        }
        i += 1;
    }
    return true;
}

// Encode short ASCII string into right-padded B256 (Solidity bytes32 literal)
pub fn bytes32FromAscii(s: string): !B256 {
    if (s.len > 32) {
        return AlloyErr.InvalidFixedBytesLength;
    }
    return B256.rightPaddingFrom(s);
}

// Extract null-trimmed ASCII string from a right-padded B256
pub fn bytes32ToAsciiSlice(b: *const B256): []const u8 {
    let end: usize = 32;
    while (end > 0 && b.bytes[end - 1] == 0) {
        end -= 1;
    }
    return b.bytes[0..end];
}
