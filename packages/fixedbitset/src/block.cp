// Source: crates.io/fixedbitset (https://github.com/petgraph/fixedbitset)
// packages/fixedbitset/src/block.cp
// 256-bit SIMD `SimdBlock` backing store (`@Vector(4, u64)`), comptime bit/popcount LUTs,
// hardware bit-scan utilities, and `@cfg` target-architecture SIMD backend metadata.
// 1:1 parity with Rust `fixedbitset` v0.5.9 (`src/block/{mod,default,sse2,avx,avx2,wasm}.rs`).

import { ALL_ONES_U64, BITS } from "./range.cp";

/// Scalar bitset word type (`u64`, 64 bits).
pub type Block = u64;

/// 4-lane 64-bit SIMD vector type (256 bits total).
pub type BitVec4u64 = @Vector(4, u64);

/// Number of `u64` words per [`SimdBlock`].
pub const SIMD_U64_COUNT: usize = 4;

/// Total number of bits per [`SimdBlock`] (`256`).
pub const SIMD_BLOCK_BITS: usize = 256;

/// Builds the 64-entry single-bit mask lookup table at compile time.
fn buildBitMaskLut() -> [64]u64 {
    @setEvalBranchQuota(20000);
    let lut: [64]u64 = undefined;
    let i: usize = 0;
    while (i < 64) {
        lut[i] = (1 as u64) << (i as u6);
        i += 1;
    }
    return lut;
}

/// Builds the 256-entry byte popcount lookup table at compile time.
fn buildPopcount8Lut() -> [256]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256]u8 = undefined;
    let i: usize = 0;
    while (i < 256) {
        let x: usize = i;
        let c: u8 = 0;
        while (x != 0) {
            c += (x & 1) as u8;
            x = x >> 1;
        }
        lut[i] = c;
        i += 1;
    }
    return lut;
}

/// Comptime-generated single-bit mask table (`BIT_MASK_LUT[i] == 1 << i`).
pub const BIT_MASK_LUT: [64]u64 = buildBitMaskLut();

/// Comptime-generated 8-bit popcount lookup table.
pub const POPCOUNT8_LUT: [256]u8 = buildPopcount8Lut();

/// Counts the number of set (`1`) bits in a 64-bit word.
pub fn popcount64(x: u64) -> usize {
    return (POPCOUNT8_LUT[(x & (0xFF as u64)) as usize] as usize)
        + (POPCOUNT8_LUT[((x >> (8 as u6)) & (0xFF as u64)) as usize] as usize)
        + (POPCOUNT8_LUT[((x >> (16 as u6)) & (0xFF as u64)) as usize] as usize)
        + (POPCOUNT8_LUT[((x >> (24 as u6)) & (0xFF as u64)) as usize] as usize)
        + (POPCOUNT8_LUT[((x >> (32 as u6)) & (0xFF as u64)) as usize] as usize)
        + (POPCOUNT8_LUT[((x >> (40 as u6)) & (0xFF as u64)) as usize] as usize)
        + (POPCOUNT8_LUT[((x >> (48 as u6)) & (0xFF as u64)) as usize] as usize)
        + (POPCOUNT8_LUT[((x >> (56 as u6)) & (0xFF as u64)) as usize] as usize);
}

/// Counts trailing zero bits in a non-zero 64-bit word (`0..=63`, or `64` if `w_in == 0`).
pub fn ctz64(w_in: u64) -> usize {
    if (w_in == (0 as u64)) {
        return 64;
    }
    let w = w_in;
    let tz: usize = 0;
    if ((w & (0xFFFFFFFF as u64)) == (0 as u64)) {
        tz += 32;
        w = w >> (32 as u6);
    }
    if ((w & (0xFFFF as u64)) == (0 as u64)) {
        tz += 16;
        w = w >> (16 as u6);
    }
    if ((w & (0xFF as u64)) == (0 as u64)) {
        tz += 8;
        w = w >> (8 as u6);
    }
    if ((w & (0xF as u64)) == (0 as u64)) {
        tz += 4;
        w = w >> (4 as u6);
    }
    if ((w & (0x3 as u64)) == (0 as u64)) {
        tz += 2;
        w = w >> (2 as u6);
    }
    if ((w & (0x1 as u64)) == (0 as u64)) {
        tz += 1;
    }
    return tz;
}

/// Counts leading zero bits in a 64-bit word (`0..=64`).
pub fn clz64(w_in: u64) -> usize {
    if (w_in == (0 as u64)) {
        return 64;
    }
    return @clz(w_in) as usize;
}

/// Bulk-sets all bits in `[start, hi)` within a mutable slice of 64-bit words.
pub fn setRangeWords(words: []u64, start: usize, hi: usize) {
    if (start >= hi) {
        return;
    }
    const sw = start >> 6;
    const sb = start & 63;
    const ew = (hi - 1) >> 6;
    const eb = (hi - 1) & 63;
    const low_mask: u64 = ALL_ONES_U64 << (sb as u6);
    const high_mask: u64 = ALL_ONES_U64 >> ((63 - eb) as u6);
    if (sw == ew) {
        words[sw] = words[sw] | (low_mask & high_mask);
        return;
    }
    words[sw] = words[sw] | low_mask;
    let wi: usize = sw + 1;
    while (wi < ew) {
        words[wi] = ALL_ONES_U64;
        wi += 1;
    }
    words[ew] = words[ew] | high_mask;
}

/// Bulk-clears all bits in `[start, hi)` within a mutable slice of 64-bit words.
pub fn clearRangeWords(words: []u64, start: usize, hi: usize) {
    if (start >= hi) {
        return;
    }
    const sw = start >> 6;
    const sb = start & 63;
    const ew = (hi - 1) >> 6;
    const eb = (hi - 1) & 63;
    const low_mask: u64 = ALL_ONES_U64 << (sb as u6);
    const high_mask: u64 = ALL_ONES_U64 >> ((63 - eb) as u6);
    if (sw == ew) {
        words[sw] = words[sw] & (~(low_mask & high_mask));
        return;
    }
    words[sw] = words[sw] & (~low_mask);
    let wi: usize = sw + 1;
    while (wi < ew) {
        words[wi] = 0 as u64;
        wi += 1;
    }
    words[ew] = words[ew] & (~high_mask);
}

/// Bulk-toggles all bits in `[start, hi)` within a mutable slice of 64-bit words.
pub fn toggleRangeWords(words: []u64, start: usize, hi: usize) {
    if (start >= hi) {
        return;
    }
    const sw = start >> 6;
    const sb = start & 63;
    const ew = (hi - 1) >> 6;
    const eb = (hi - 1) & 63;
    const low_mask: u64 = ALL_ONES_U64 << (sb as u6);
    const high_mask: u64 = ALL_ONES_U64 >> ((63 - eb) as u6);
    if (sw == ew) {
        words[sw] = words[sw] ^ (low_mask & high_mask);
        return;
    }
    words[sw] = words[sw] ^ low_mask;
    let wi: usize = sw + 1;
    while (wi < ew) {
        words[wi] = ~words[wi];
        wi += 1;
    }
    words[ew] = words[ew] ^ high_mask;
}

/// Counts set (`1`) bits in `[start, hi)` within a read-only slice of 64-bit words.
pub fn countOnesRangeWords(words: []const u64, start: usize, hi: usize) -> usize {
    if (start >= hi) {
        return 0;
    }
    const sw = start >> 6;
    const sb = start & 63;
    const ew = (hi - 1) >> 6;
    const eb = (hi - 1) & 63;
    const low_mask: u64 = ALL_ONES_U64 << (sb as u6);
    const high_mask: u64 = ALL_ONES_U64 >> ((63 - eb) as u6);
    if (sw == ew) {
        return popcount64(words[sw] & (low_mask & high_mask));
    }
    let total: usize = popcount64(words[sw] & low_mask);
    let wi: usize = sw + 1;
    while (wi < ew) {
        total += popcount64(words[wi]);
        wi += 1;
    }
    total += popcount64(words[ew] & high_mask);
    return total;
}

/// Returns `true` if every bit in `[start, hi)` is set (`1`).
pub fn containsAllRangeWords(words: []const u64, start: usize, hi: usize) -> bool {
    if (start >= hi) {
        return true;
    }
    const sw = start >> 6;
    const sb = start & 63;
    const ew = (hi - 1) >> 6;
    const eb = (hi - 1) & 63;
    const low_mask: u64 = ALL_ONES_U64 << (sb as u6);
    const high_mask: u64 = ALL_ONES_U64 >> ((63 - eb) as u6);
    if (sw == ew) {
        const m = low_mask & high_mask;
        return (words[sw] & m) == m;
    }
    if ((words[sw] & low_mask) != low_mask) {
        return false;
    }
    let wi: usize = sw + 1;
    while (wi < ew) {
        if (words[wi] != ALL_ONES_U64) {
            return false;
        }
        wi += 1;
    }
    return (words[ew] & high_mask) == high_mask;
}

/// Returns `true` if at least one bit in `[start, hi)` is set (`1`).
pub fn containsAnyRangeWords(words: []const u64, start: usize, hi: usize) -> bool {
    if (start >= hi) {
        return false;
    }
    const sw = start >> 6;
    const sb = start & 63;
    const ew = (hi - 1) >> 6;
    const eb = (hi - 1) & 63;
    const low_mask: u64 = ALL_ONES_U64 << (sb as u6);
    const high_mask: u64 = ALL_ONES_U64 >> ((63 - eb) as u6);
    if (sw == ew) {
        return (words[sw] & (low_mask & high_mask)) != (0 as u64);
    }
    if ((words[sw] & low_mask) != (0 as u64)) {
        return true;
    }
    let wi: usize = sw + 1;
    while (wi < ew) {
        if (words[wi] != (0 as u64)) {
            return true;
        }
        wi += 1;
    }
    return (words[ew] & high_mask) != (0 as u64);
}

/// Aligned 256-bit SIMD block (`4 x u64`), mirroring Rust `fixedbitset::block::Block`.
///
/// Uses `@Vector(4, u64)` so LLVM emits native AVX2 / SSE2 / NEON / WASM SIMD128 instructions
/// automatically across all target architectures.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SimdBlock {
    /// Four 64-bit lanes packed as a 256-bit aligned array.
    pub words: [4]u64,

    /// All-zero 256-bit SIMD block (`SimdBlock::NONE`).
    pub static fn none() -> SimdBlock {
        const z: BitVec4u64 = @splat(0 as u64);
        return SimdBlock { words: z };
    }

    /// All-ones 256-bit SIMD block (`SimdBlock::ALL`).
    pub static fn all() -> SimdBlock {
        const ones: BitVec4u64 = @splat(ALL_ONES_U64);
        return SimdBlock { words: ones };
    }

    /// Constructs a `SimdBlock` from a 4-element `u64` array (`from_usize_array`).
    pub static fn fromU64Array(arr: [4]u64) -> SimdBlock {
        return SimdBlock { words: arr };
    }

    /// Extracts the 4-element `u64` array (`into_usize_array`).
    pub fn intoU64Array() -> [4]u64 {
        return _.words;
    }

    /// Returns `true` if all 256 bits are zero.
    pub fn isEmpty() -> bool {
        const v: BitVec4u64 = _.words;
        return @reduce(.Or, v) == (0 as u64);
    }

    /// Returns `true` if all 256 bits are set (`1`).
    pub fn isFull() -> bool {
        const v: BitVec4u64 = _.words;
        return @reduce(.And, v) == ALL_ONES_U64;
    }

    /// Computes `self & !other` using SIMD vector operations (`Block::andnot`).
    pub fn andnot(other: SimdBlock) -> SimdBlock {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        return SimdBlock { words: va & (~vb) };
    }

    /// Bitwise AND (`self & other`).
    pub fn bitand(other: SimdBlock) -> SimdBlock {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        return SimdBlock { words: va & vb };
    }

    /// Bitwise OR (`self | other`).
    pub fn bitor(other: SimdBlock) -> SimdBlock {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        return SimdBlock { words: va | vb };
    }

    /// Bitwise XOR (`self ^ other`).
    pub fn bitxor(other: SimdBlock) -> SimdBlock {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        return SimdBlock { words: va ^ vb };
    }

    /// Bitwise NOT (`!self`).
    pub fn bitnot() -> SimdBlock {
        const va: BitVec4u64 = _.words;
        return SimdBlock { words: ~va };
    }

    /// In-place bitwise AND assignment (`*=`).
    pub fn bitandAssign(*_, other: SimdBlock) {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        _.words = va & vb;
    }

    /// In-place bitwise OR assignment (`|=`).
    pub fn bitorAssign(*_, other: SimdBlock) {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        _.words = va | vb;
    }

    /// In-place bitwise XOR assignment (`^=`).
    pub fn bitxorAssign(*_, other: SimdBlock) {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        _.words = va ^ vb;
    }

    /// In-place `self &= !other` assignment.
    pub fn andnotAssign(*_, other: SimdBlock) {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        _.words = va & (~vb);
    }

    /// Counts total set (`1`) bits across all 4 lanes.
    pub fn countOnes() -> usize {
        return popcount64(_.words[0])
            + popcount64(_.words[1])
            + popcount64(_.words[2])
            + popcount64(_.words[3]);
    }

    /// Counts total unset (`0`) bits across all 4 lanes.
    pub fn countZeroes() -> usize {
        return SIMD_BLOCK_BITS - _.countOnes();
    }

    /// Returns the index (`0..=255`) of the lowest set bit in this block, or `null` if empty.
    pub fn firstOne() -> usize? {
        let i: usize = 0;
        while (i < 4) {
            if (_.words[i] != (0 as u64)) {
                return (i * BITS) + ctz64(_.words[i]);
            }
            i += 1;
        }
        return null;
    }

    /// Returns the index (`0..=255`) of the highest set bit in this block, or `null` if empty.
    pub fn lastOne() -> usize? {
        let i: usize = 4;
        while (i > 0) {
            i -= 1;
            if (_.words[i] != (0 as u64)) {
                return (i * BITS) + (BITS - 1 - clz64(_.words[i]));
            }
        }
        return null;
    }

    /// Lexicographical comparison of the 4 lanes returning `-1`, `0`, or `1` (`Ord::cmp`).
    pub fn cmp(other: SimdBlock) -> i32 {
        let i: usize = 0;
        while (i < 4) {
            if (_.words[i] < other.words[i]) {
                return -1 as i32;
            }
            if (_.words[i] > other.words[i]) {
                return 1 as i32;
            }
            i += 1;
        }
        return 0 as i32;
    }

    /// Fast SIMD equality check (`PartialEq::eq`).
    pub fn equals(other: SimdBlock) -> bool {
        const va: BitVec4u64 = _.words;
        const vb: BitVec4u64 = other.words;
        return @reduce(.Or, va ^ vb) == (0 as u64);
    }

    /// Computes a 64-bit FNV-1a mix hash over the 4 lanes.
    pub fn hash64() -> u64 {
        let h: u64 = 0xcbf29ce484222325 as u64;
        let i: usize = 0;
        while (i < 4) {
            h = (h ^ _.words[i]) *% (0x100000001b3 as u64);
            i += 1;
        }
        return h;
    }
}

/// Target SIMD backend descriptor when AVX2 is enabled (`@cfg(feature = "avx2")`).
@cfg(feature = "avx2")
pub const SIMD_BACKEND_AVX2: string = "avx2";

/// Target SIMD backend descriptor when SSE2 is enabled (`@cfg(feature = "sse2")`).
@cfg(feature = "sse2")
pub const SIMD_BACKEND_SSE2: string = "sse2";

/// Target SIMD backend descriptor when WASM SIMD128 is enabled (`@cfg(feature = "simd128")`).
@cfg(feature = "simd128")
pub const SIMD_BACKEND_WASM: string = "wasm-simd128";

/// Default portable `@Vector(4, u64)` SIMD backend descriptor.
pub const SIMD_BACKEND_NAME: string = "vector256";

/// Width in bits of the active SIMD block backing store.
pub const SIMD_BACKEND_BITS: usize = SIMD_BLOCK_BITS;
