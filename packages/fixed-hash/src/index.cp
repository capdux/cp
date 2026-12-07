// Source: crates.io/fixed-hash@0.8.0 (https://github.com/paritytech/parity-common, MIT OR Apache-2.0) | Upstream LOC: 846 -> CP LOC: 734 (86.8%)
// Fixed-size hash byte arrays H32/H64/H128/H160/H256/H512 with hex, bitwise, cmp, byteorder, zero, and random.

export {
    FixedHashError,
    Ordering,
    ByteOrder,
    HashRng,
    Unstructured,
    isHostBigEndian,
    hexNibble,
    parseHexInto,
    readU64WithOrder,
    writeU64WithOrder,
    compareBytes,
    fnv1a64,
    popCountBytes,
    leadingZeroBits,
    trailingZeroBits,
    commonPrefixBits,
} from "./ops.cp";

export {
    FixedHash,
    H32,
    H64,
    H128,
    H160,
    H256,
    H512,
} from "./hash.cp";

/// Comptime helper returning the byte length for a fixed hash size.
pub fn fixedHashSize(comptime n_bytes: usize): usize {
    return n_bytes;
}
