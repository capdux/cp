// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// Vectorized "packed pair" SIMD substring searchers & prefilters (SSE2, AVX2,
// AArch64 NEON, WASM32 SIMD128) plus `PrefilterConfig`, `PrefilterState`,
// `PrefilterStrategy`, and `Pre`, mirrored from `src/arch/generic/packedpair.rs`,
// `src/arch/*/packedpair.rs`, and `src/memmem/searcher.rs`.

import { memchr_trace } from "./ext.cp";
import {
    MoveMask,
    Neon128Vec,
    NeonMoveMask,
    SensibleMoveMask,
    Simd128Vec,
    Simd256Vec,
    Vector,
} from "./vector.cp";
import { One } from "./arch_generic_memchr.cp";
import {
    DEFAULT_FREQUENCY_RANK,
    PackedPairFallbackFinder,
    Pair,
} from "./memmem_rarebytes.cp";
import { is_equal_raw } from "./memmem_rabinkarp.cp";

const FEATURE_SSE2: bool = true;
const FEATURE_AVX2: bool = true;
const FEATURE_NEON: bool = true;
const FEATURE_WASM_SIMD128: bool = true;

// ============================================================================
// SSE2 128-bit Packed Pair Finder (`src/arch/x86_64/sse2/packedpair.rs`)
// ============================================================================

/// 128-bit SSE2 vectorized packed-pair substring searcher and prefilter.
///
/// Mirrors Rust `memchr::arch::x86_64::sse2::packedpair::Finder`.
@cfg(FEATURE_SSE2)
@[Copy, Clone, Debug]
pub struct Sse2PackedPairFinder {
    pair_val: Pair,
    v1: Simd128Vec,
    v2: Simd128Vec,
    min_hlen: usize,

    /// Returns `true` if SSE2 packed-pair search is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new SSE2 packed-pair finder for `needle` using default byte ranks.
    pub static fn new(needle: []const u8): Sse2PackedPairFinder? {
        if (!Sse2PackedPairFinder.is_available()) {
            return null;
        }
        if (p := Pair.new(needle)) {
            return Sse2PackedPairFinder.with_pair(needle, p);
        }
        return null;
    }

    /// Creates a new SSE2 packed-pair finder for `needle` using an explicit `Pair`.
    pub static fn with_pair(needle: []const u8, p: Pair): Sse2PackedPairFinder? {
        if (!Sse2PackedPairFinder.is_available() || needle.len < 2) {
            return null;
        }
        const max_idx = p.max_index() as usize;
        let min_h = max_idx + Simd128Vec.BYTES;
        if (needle.len > min_h) {
            min_h = needle.len;
        }
        return Sse2PackedPairFinder {
            pair_val: p,
            v1: Simd128Vec.splat(needle[p.index1() as usize]),
            v2: Simd128Vec.splat(needle[p.index2() as usize]),
            min_hlen: min_h,
        };
    }

    /// Returns the pair of rare byte offsets into the needle.
    pub fn pair(): Pair {
        return _.pair_val;
    }

    /// Returns the minimum haystack length required for vectorized search.
    pub fn min_haystack_len(): usize {
        return _.min_hlen;
    }

    /// Checks a 16-byte window at `cur` with overlap `mask` and verifies full matches.
    fn find_in_chunk(
        haystack: []const u8,
        needle: []const u8,
        cur: usize,
        end: usize,
        mask: SensibleMoveMask,
    ): usize? {
        const idx1 = _.pair_val.index1() as usize;
        const idx2 = _.pair_val.index2() as usize;
        const c1 = Simd128Vec.load_unaligned(haystack, cur + idx1);
        const c2 = Simd128Vec.load_unaligned(haystack, cur + idx2);
        let offsets = c1.cmpeq(_.v1).and(c2.cmpeq(_.v2)).movemask().and(mask);
        while (offsets.has_non_zero()) {
            const off = offsets.first_offset();
            const cand = cur + off;
            if (cand + needle.len > end) {
                return null;
            }
            if (is_equal_raw(haystack, cand, needle, 0, needle.len)) {
                return cand;
            }
            offsets = offsets.clear_least_significant_bit();
        }
        return null;
    }

    /// Checks a 16-byte window at `cur` as a prefilter (without full `memcmp`).
    fn find_prefilter_in_chunk(haystack: []const u8, cur: usize): usize? {
        const idx1 = _.pair_val.index1() as usize;
        const idx2 = _.pair_val.index2() as usize;
        const c1 = Simd128Vec.load_unaligned(haystack, cur + idx1);
        const c2 = Simd128Vec.load_unaligned(haystack, cur + idx2);
        const offsets = c1.cmpeq(_.v1).and(c2.cmpeq(_.v2)).movemask();
        if (!offsets.has_non_zero()) {
            return null;
        }
        return cur + offsets.first_offset();
    }

    /// Searches `haystack` for an exact occurrence of `needle`.
    ///
    /// Requires `haystack.len >= _.min_haystack_len()`.
    pub fn find(haystack: []const u8, needle: []const u8): usize? {
        if (haystack.len < _.min_hlen) {
            return null;
        }
        const all = SensibleMoveMask.all_zeros_except_least_significant(0);
        const end = haystack.len;
        const max_cur = end - _.min_hlen;
        let cur: usize = 0;
        while (cur <= max_cur) {
            if (hit := _.find_in_chunk(haystack, needle, cur, end, all)) {
                return hit;
            }
            cur += Simd128Vec.BYTES;
        }
        if (cur < end) {
            const remaining = end - cur;
            if (remaining < needle.len) {
                return null;
            }
            const overlap = cur - max_cur;
            const mask = SensibleMoveMask.all_zeros_except_least_significant(overlap);
            return _.find_in_chunk(haystack, needle, max_cur, end, mask);
        }
        return null;
    }

    /// Searches `haystack` for the first candidate offset where `needle` could match.
    pub fn find_prefilter(haystack: []const u8): usize? {
        if (haystack.len < _.min_hlen) {
            return null;
        }
        const end = haystack.len;
        const max_cur = end - _.min_hlen;
        let cur: usize = 0;
        while (cur <= max_cur) {
            if (hit := _.find_prefilter_in_chunk(haystack, cur)) {
                return hit;
            }
            cur += Simd128Vec.BYTES;
        }
        if (cur < end) {
            return _.find_prefilter_in_chunk(haystack, max_cur);
        }
        return null;
    }
}

// ============================================================================
// AVX2 256-bit Packed Pair Finder (`src/arch/x86_64/avx2/packedpair.rs`)
// ============================================================================

/// 256-bit AVX2 vectorized packed-pair substring searcher and prefilter.
///
/// Mirrors Rust `memchr::arch::x86_64::avx2::packedpair::Finder`.
@cfg(FEATURE_AVX2)
@[Copy, Clone, Debug]
pub struct Avx2PackedPairFinder {
    pair_val: Pair,
    v1: Simd256Vec,
    v2: Simd256Vec,
    min_hlen: usize,

    /// Returns `true` if AVX2 packed-pair search is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new AVX2 packed-pair finder for `needle` using default byte ranks.
    pub static fn new(needle: []const u8): Avx2PackedPairFinder? {
        if (!Avx2PackedPairFinder.is_available()) {
            return null;
        }
        if (p := Pair.new(needle)) {
            return Avx2PackedPairFinder.with_pair(needle, p);
        }
        return null;
    }

    /// Creates a new AVX2 packed-pair finder for `needle` using an explicit `Pair`.
    pub static fn with_pair(needle: []const u8, p: Pair): Avx2PackedPairFinder? {
        if (!Avx2PackedPairFinder.is_available() || needle.len < 2) {
            return null;
        }
        const max_idx = p.max_index() as usize;
        let min_h = max_idx + Simd256Vec.BYTES;
        if (needle.len > min_h) {
            min_h = needle.len;
        }
        return Avx2PackedPairFinder {
            pair_val: p,
            v1: Simd256Vec.splat(needle[p.index1() as usize]),
            v2: Simd256Vec.splat(needle[p.index2() as usize]),
            min_hlen: min_h,
        };
    }

    /// Returns the pair of rare byte offsets into the needle.
    pub fn pair(): Pair {
        return _.pair_val;
    }

    /// Returns the minimum haystack length required for vectorized search.
    pub fn min_haystack_len(): usize {
        return _.min_hlen;
    }

    /// Checks a 32-byte window at `cur` with overlap `mask` and verifies full matches.
    fn find_in_chunk(
        haystack: []const u8,
        needle: []const u8,
        cur: usize,
        end: usize,
        mask: SensibleMoveMask,
    ): usize? {
        const idx1 = _.pair_val.index1() as usize;
        const idx2 = _.pair_val.index2() as usize;
        const c1 = Simd256Vec.load_unaligned(haystack, cur + idx1);
        const c2 = Simd256Vec.load_unaligned(haystack, cur + idx2);
        let offsets = c1.cmpeq(_.v1).and(c2.cmpeq(_.v2)).movemask().and(mask);
        while (offsets.has_non_zero()) {
            const off = offsets.first_offset();
            const cand = cur + off;
            if (cand + needle.len > end) {
                return null;
            }
            if (is_equal_raw(haystack, cand, needle, 0, needle.len)) {
                return cand;
            }
            offsets = offsets.clear_least_significant_bit();
        }
        return null;
    }

    /// Checks a 32-byte window at `cur` as a prefilter.
    fn find_prefilter_in_chunk(haystack: []const u8, cur: usize): usize? {
        const idx1 = _.pair_val.index1() as usize;
        const idx2 = _.pair_val.index2() as usize;
        const c1 = Simd256Vec.load_unaligned(haystack, cur + idx1);
        const c2 = Simd256Vec.load_unaligned(haystack, cur + idx2);
        const offsets = c1.cmpeq(_.v1).and(c2.cmpeq(_.v2)).movemask();
        if (!offsets.has_non_zero()) {
            return null;
        }
        return cur + offsets.first_offset();
    }

    /// Searches `haystack` for an exact occurrence of `needle`.
    pub fn find(haystack: []const u8, needle: []const u8): usize? {
        if (haystack.len < _.min_hlen) {
            return null;
        }
        const all = SensibleMoveMask.all_zeros_except_least_significant(0);
        const end = haystack.len;
        const max_cur = end - _.min_hlen;
        let cur: usize = 0;
        while (cur <= max_cur) {
            if (hit := _.find_in_chunk(haystack, needle, cur, end, all)) {
                return hit;
            }
            cur += Simd256Vec.BYTES;
        }
        if (cur < end) {
            const remaining = end - cur;
            if (remaining < needle.len) {
                return null;
            }
            const overlap = cur - max_cur;
            const mask = SensibleMoveMask.all_zeros_except_least_significant(overlap);
            return _.find_in_chunk(haystack, needle, max_cur, end, mask);
        }
        return null;
    }

    /// Searches `haystack` for the first candidate offset where `needle` could match.
    pub fn find_prefilter(haystack: []const u8): usize? {
        if (haystack.len < _.min_hlen) {
            return null;
        }
        const end = haystack.len;
        const max_cur = end - _.min_hlen;
        let cur: usize = 0;
        while (cur <= max_cur) {
            if (hit := _.find_prefilter_in_chunk(haystack, cur)) {
                return hit;
            }
            cur += Simd256Vec.BYTES;
        }
        if (cur < end) {
            return _.find_prefilter_in_chunk(haystack, max_cur);
        }
        return null;
    }
}

// ============================================================================
// AArch64 NEON Packed Pair Finder (`src/arch/aarch64/neon/packedpair.rs`)
// ============================================================================

/// AArch64 NEON 128-bit packed-pair substring searcher and prefilter.
///
/// Mirrors Rust `memchr::arch::aarch64::neon::packedpair::Finder`.
@cfg(FEATURE_NEON)
@[Copy, Clone, Debug]
pub struct NeonPackedPairFinder {
    pair_val: Pair,
    v1: Neon128Vec,
    v2: Neon128Vec,
    min_hlen: usize,

    /// Returns `true` if NEON packed-pair search is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new NEON packed-pair finder for `needle`.
    pub static fn new(needle: []const u8): NeonPackedPairFinder? {
        if (p := Pair.new(needle)) {
            return NeonPackedPairFinder.with_pair(needle, p);
        }
        return null;
    }

    /// Creates a new NEON packed-pair finder using an explicit `Pair`.
    pub static fn with_pair(needle: []const u8, p: Pair): NeonPackedPairFinder? {
        if (!NeonPackedPairFinder.is_available() || needle.len < 2) {
            return null;
        }
        const max_idx = p.max_index() as usize;
        let min_h = max_idx + Neon128Vec.BYTES;
        if (needle.len > min_h) {
            min_h = needle.len;
        }
        return NeonPackedPairFinder {
            pair_val: p,
            v1: Neon128Vec.splat(needle[p.index1() as usize]),
            v2: Neon128Vec.splat(needle[p.index2() as usize]),
            min_hlen: min_h,
        };
    }

    /// Returns the pair of rare byte offsets.
    pub fn pair(): Pair {
        return _.pair_val;
    }

    /// Returns the minimum haystack length required.
    pub fn min_haystack_len(): usize {
        return _.min_hlen;
    }

    /// Checks a 16-byte NEON window with `NeonMoveMask` overlap filtering.
    fn find_in_chunk(
        haystack: []const u8,
        needle: []const u8,
        cur: usize,
        end: usize,
        mask: NeonMoveMask,
    ): usize? {
        const idx1 = _.pair_val.index1() as usize;
        const idx2 = _.pair_val.index2() as usize;
        const c1 = Neon128Vec.load_unaligned(haystack, cur + idx1);
        const c2 = Neon128Vec.load_unaligned(haystack, cur + idx2);
        let offsets = c1.cmpeq(_.v1).and(c2.cmpeq(_.v2)).movemask().and(mask);
        while (offsets.has_non_zero()) {
            const off = offsets.first_offset();
            const cand = cur + off;
            if (cand + needle.len > end) {
                return null;
            }
            if (is_equal_raw(haystack, cand, needle, 0, needle.len)) {
                return cand;
            }
            offsets = offsets.clear_least_significant_bit();
        }
        return null;
    }

    /// Searches `haystack` for an exact occurrence of `needle`.
    pub fn find(haystack: []const u8, needle: []const u8): usize? {
        if (haystack.len < _.min_hlen) {
            return null;
        }
        const all = NeonMoveMask.all_zeros_except_least_significant(0);
        const end = haystack.len;
        const max_cur = end - _.min_hlen;
        let cur: usize = 0;
        while (cur <= max_cur) {
            if (hit := _.find_in_chunk(haystack, needle, cur, end, all)) {
                return hit;
            }
            cur += Neon128Vec.BYTES;
        }
        if (cur < end) {
            if (end - cur < needle.len) {
                return null;
            }
            const overlap = cur - max_cur;
            const mask = NeonMoveMask.all_zeros_except_least_significant(overlap);
            return _.find_in_chunk(haystack, needle, max_cur, end, mask);
        }
        return null;
    }

    /// Searches `haystack` for the first candidate offset where `needle` could match.
    pub fn find_prefilter(haystack: []const u8): usize? {
        if (haystack.len < _.min_hlen) {
            return null;
        }
        const idx1 = _.pair_val.index1() as usize;
        const idx2 = _.pair_val.index2() as usize;
        const end = haystack.len;
        const max_cur = end - _.min_hlen;
        let cur: usize = 0;
        while (cur <= max_cur) {
            const c1 = Neon128Vec.load_unaligned(haystack, cur + idx1);
            const c2 = Neon128Vec.load_unaligned(haystack, cur + idx2);
            const m = c1.cmpeq(_.v1).and(c2.cmpeq(_.v2)).movemask();
            if (m.has_non_zero()) {
                return cur + m.first_offset();
            }
            cur += Neon128Vec.BYTES;
        }
        if (cur < end) {
            const c1 = Neon128Vec.load_unaligned(haystack, max_cur + idx1);
            const c2 = Neon128Vec.load_unaligned(haystack, max_cur + idx2);
            const m = c1.cmpeq(_.v1).and(c2.cmpeq(_.v2)).movemask();
            if (m.has_non_zero()) {
                return max_cur + m.first_offset();
            }
        }
        return null;
    }
}

// ============================================================================
// WASM32 SIMD128 Packed Pair Finder (`src/arch/wasm32/simd128/packedpair.rs`)
// ============================================================================

/// WASM32 SIMD128 packed-pair substring searcher and prefilter.
///
/// Mirrors Rust `memchr::arch::wasm32::simd128::packedpair::Finder`.
@cfg(FEATURE_WASM_SIMD128)
@[Copy, Clone, Debug]
pub struct WasmPackedPairFinder {
    inner: Sse2PackedPairFinder,

    /// Returns `true` if WASM SIMD128 packed-pair search is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new WASM SIMD128 packed-pair finder for `needle`.
    pub static fn new(needle: []const u8): WasmPackedPairFinder? {
        if (f := Sse2PackedPairFinder.new(needle)) {
            return WasmPackedPairFinder { inner: f };
        }
        return null;
    }

    /// Creates a new WASM SIMD128 packed-pair finder using an explicit `Pair`.
    pub static fn with_pair(needle: []const u8, p: Pair): WasmPackedPairFinder? {
        if (f := Sse2PackedPairFinder.with_pair(needle, p)) {
            return WasmPackedPairFinder { inner: f };
        }
        return null;
    }

    /// Returns the pair of rare byte offsets.
    pub fn pair(): Pair {
        return _.inner.pair();
    }

    /// Returns the minimum haystack length required.
    pub fn min_haystack_len(): usize {
        return _.inner.min_haystack_len();
    }

    /// Searches `haystack` for an exact occurrence of `needle`.
    pub fn find(haystack: []const u8, needle: []const u8): usize? {
        return _.inner.find(haystack, needle);
    }

    /// Searches `haystack` for the first candidate offset where `needle` could match.
    pub fn find_prefilter(haystack: []const u8): usize? {
        return _.inner.find_prefilter(haystack);
    }
}

// ============================================================================
// Prefilter Configuration, Effectiveness State & Strategy Dispatch
// (mirrored from `src/memmem/searcher.rs::PrefilterConfig`, `PrefilterState`,
//  `Prefilter`, `Pre`)
// ============================================================================

/// Controls whether heuristic prefilters are used to accelerate substring search.
///
/// Mirrors Rust `memchr::memmem::Prefilter` (`PrefilterConfig`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum PrefilterConfig {
    /// Never use a prefilter in substring search.
    None,
    /// Automatically detect whether a heuristic prefilter should be used, and
    /// dynamically disable it if its average skip rate drops below threshold.
    Auto,
}

/// Returns the default `PrefilterConfig` (`PrefilterConfig.Auto`).
pub fn prefilter_config_default(): PrefilterConfig {
    return PrefilterConfig.Auto;
}

/// Returns `true` when `cfg` is `PrefilterConfig.None`.
pub fn prefilter_config_is_none(cfg: PrefilterConfig): bool {
    return cfg == PrefilterConfig.None;
}

/// Active prefilter backend variant.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum PrefilterKind {
    /// Architecture-independent `memchr` + second-byte fallback prefilter.
    Fallback,
    /// 128-bit SSE2 packed-pair prefilter.
    Sse2,
    /// 256-bit AVX2 packed-pair prefilter.
    Avx2,
    /// AArch64 NEON packed-pair prefilter.
    Neon,
    /// WASM32 SIMD128 packed-pair prefilter.
    Simd128,
}

/// Concrete prefilter strategy holding the chosen backend and rarest-byte fallback.
///
/// Mirrors Rust `memchr::memmem::searcher::Prefilter`.
@[Copy, Clone, Debug]
pub struct PrefilterStrategy {
    /// Active prefilter kind.
    pub kind: PrefilterKind,
    /// Rarest byte from the needle (used for short-haystack simple prefiltering).
    pub rarest_byte: u8,
    /// Offset of `rarest_byte` within the needle.
    pub rarest_offset: u8,
    /// Fallback packed-pair finder.
    fallback_finder: PackedPairFallbackFinder?,
    /// SSE2 packed-pair finder.
    sse2_finder: Sse2PackedPairFinder?,
    /// AVX2 packed-pair finder.
    avx2_finder: Avx2PackedPairFinder?,
    /// NEON packed-pair finder.
    neon_finder: NeonPackedPairFinder?,
    /// WASM SIMD128 packed-pair finder.
    wasm_finder: WasmPackedPairFinder?,

    /// Maximum frequency rank permitted for the fallback prefilter (`250`).
    pub const MAX_FALLBACK_RANK: u8 = 250;

    /// Constructs a fallback prefilter if the rarest byte rank is `<= MAX_FALLBACK_RANK`.
    pub static fn fallback(
        rank_table: [256]u8,
        p: Pair,
        needle: []const u8,
    ): PrefilterStrategy? {
        memchr_trace("Prefilter", "building fallback prefilter");
        const r_off = p.index1();
        const r_byte = needle[r_off as usize];
        if (rank_table[r_byte as usize] > PrefilterStrategy.MAX_FALLBACK_RANK) {
            return null;
        }
        if (f := PackedPairFallbackFinder.with_pair(needle, p)) {
            return PrefilterStrategy {
                kind: PrefilterKind.Fallback,
                rarest_byte: r_byte,
                rarest_offset: r_off,
                fallback_finder: f,
                sse2_finder: null,
                avx2_finder: null,
                neon_finder: null,
                wasm_finder: null,
            };
        }
        return null;
    }

    /// Constructs an SSE2 packed-pair prefilter.
    pub static fn sse2(f: Sse2PackedPairFinder, needle: []const u8): PrefilterStrategy {
        memchr_trace("Prefilter", "building x86_64 SSE2 prefilter");
        const r_off = f.pair().index1();
        return PrefilterStrategy {
            kind: PrefilterKind.Sse2,
            rarest_byte: needle[r_off as usize],
            rarest_offset: r_off,
            fallback_finder: null,
            sse2_finder: f,
            avx2_finder: null,
            neon_finder: null,
            wasm_finder: null,
        };
    }

    /// Constructs an AVX2 packed-pair prefilter.
    pub static fn avx2(f: Avx2PackedPairFinder, needle: []const u8): PrefilterStrategy {
        memchr_trace("Prefilter", "building x86_64 AVX2 prefilter");
        const r_off = f.pair().index1();
        return PrefilterStrategy {
            kind: PrefilterKind.Avx2,
            rarest_byte: needle[r_off as usize],
            rarest_offset: r_off,
            fallback_finder: null,
            sse2_finder: null,
            avx2_finder: f,
            neon_finder: null,
            wasm_finder: null,
        };
    }

    /// Constructs a NEON packed-pair prefilter.
    pub static fn neon(f: NeonPackedPairFinder, needle: []const u8): PrefilterStrategy {
        memchr_trace("Prefilter", "building aarch64 neon prefilter");
        const r_off = f.pair().index1();
        return PrefilterStrategy {
            kind: PrefilterKind.Neon,
            rarest_byte: needle[r_off as usize],
            rarest_offset: r_off,
            fallback_finder: null,
            sse2_finder: null,
            avx2_finder: null,
            neon_finder: f,
            wasm_finder: null,
        };
    }

    /// Constructs a WASM SIMD128 packed-pair prefilter.
    pub static fn simd128(f: WasmPackedPairFinder, needle: []const u8): PrefilterStrategy {
        memchr_trace("Prefilter", "building wasm32 simd128 prefilter");
        const r_off = f.pair().index1();
        return PrefilterStrategy {
            kind: PrefilterKind.Simd128,
            rarest_byte: needle[r_off as usize],
            rarest_offset: r_off,
            fallback_finder: null,
            sse2_finder: null,
            avx2_finder: null,
            neon_finder: null,
            wasm_finder: f,
        };
    }

    /// Simple short-haystack prefilter scanning for `rarest_byte` using SWAR `One`.
    pub fn find_simple(haystack: []const u8): usize? {
        if (pos := One.new(_.rarest_byte).find(haystack)) {
            const off = _.rarest_offset as usize;
            if (pos >= off) {
                return pos - off;
            }
            return 0;
        }
        return null;
    }

    /// Returns a candidate starting offset in `haystack` where the needle could match,
    /// or `null` if no match can exist.
    pub fn find(haystack: []const u8): usize? {
        switch (_.kind) {
            .Fallback => {
                if (f := _.fallback_finder) {
                    return f.find_prefilter(haystack);
                }
                return _.find_simple(haystack);
            },
            .Sse2 => {
                if (f := _.sse2_finder) {
                    if (haystack.len < f.min_haystack_len()) {
                        return _.find_simple(haystack);
                    }
                    return f.find_prefilter(haystack);
                }
                return _.find_simple(haystack);
            },
            .Avx2 => {
                if (f := _.avx2_finder) {
                    if (haystack.len < f.min_haystack_len()) {
                        return _.find_simple(haystack);
                    }
                    return f.find_prefilter(haystack);
                }
                return _.find_simple(haystack);
            },
            .Neon => {
                if (f := _.neon_finder) {
                    if (haystack.len < f.min_haystack_len()) {
                        return _.find_simple(haystack);
                    }
                    return f.find_prefilter(haystack);
                }
                return _.find_simple(haystack);
            },
            .Simd128 => {
                if (f := _.wasm_finder) {
                    if (haystack.len < f.min_haystack_len()) {
                        return _.find_simple(haystack);
                    }
                    return f.find_prefilter(haystack);
                }
                return _.find_simple(haystack);
            },
        }
    }
}

/// Tracks dynamic effectiveness of a prefilter across a search or iterator.
///
/// After `MIN_SKIPS` attempts, if the average bytes skipped per invocation falls
/// below `MIN_SKIP_BYTES`, the prefilter becomes inert (`skips == 0`) to preserve
/// guaranteed linear `O(n + m)` worst-case time complexity.
///
/// Mirrors Rust `memchr::memmem::searcher::PrefilterState`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct PrefilterState {
    /// Number of skip attempts + 1 (`0` is the sentinel meaning inert).
    skips_val: u32,
    /// Cumulative number of bytes skipped.
    skipped: u32,

    /// Minimum skip attempts before evaluating effectiveness (`50`).
    pub const MIN_SKIPS: u32 = 50;
    /// Minimum average bytes skipped per attempt (`8`).
    pub const MIN_SKIP_BYTES: u32 = 8;

    /// Creates a fresh active `PrefilterState`.
    pub static fn new(): PrefilterState {
        return PrefilterState {
            skips_val: 1,
            skipped: 0,
        };
    }

    /// Creates an already-inert `PrefilterState` (prefilter disabled).
    pub static fn inert(): PrefilterState {
        return PrefilterState {
            skips_val: 0,
            skipped: 0,
        };
    }

    /// Returns `true` if the prefilter has been rendered inert.
    pub fn is_inert(): bool {
        return _.skips_val == 0;
    }

    /// Returns the actual number of skip attempts recorded.
    pub fn skips(): u32 {
        if (_.skips_val == 0) {
            return 0;
        }
        return _.skips_val - 1;
    }

    /// Updates skip statistics after a prefilter invocation.
    pub fn update(*_, skipped_bytes: usize) {
        if (_.skips_val < ~(0 as u32)) {
            _.skips_val += 1;
        }
        const max_u32: usize = (~(0 as u32)) as usize;
        if (skipped_bytes >= max_u32) {
            _.skipped = ~(0 as u32);
        } else {
            const add_val: u32 = skipped_bytes as u32;
            const rem: u32 = (~(0 as u32)) - _.skipped;
            if (add_val >= rem) {
                _.skipped = ~(0 as u32);
            } else {
                _.skipped += add_val;
            }
        }
    }

    /// Returns `true` if the prefilter is still effective; marks it inert otherwise.
    pub fn is_effective(*_): bool {
        if (_.is_inert()) {
            return false;
        }
        const count = _.skips();
        if (count < PrefilterState.MIN_SKIPS) {
            return true;
        }
        if (_.skipped >= PrefilterState.MIN_SKIP_BYTES * count) {
            return true;
        }
        _.skips_val = 0;
        return false;
    }
}

/// Active prefilter handle pairing mutable `PrefilterState` with a `PrefilterStrategy`.
///
/// Mirrors Rust `memchr::memmem::searcher::Pre`.
@[Copy, Clone, Debug]
pub struct Pre {
    /// Mutable effectiveness state.
    pub prestate: PrefilterState,
    /// Underlying prefilter strategy.
    pub prestrat: PrefilterStrategy,

    /// Creates a new `Pre` handle from state and strategy.
    pub static fn new(prestate: PrefilterState, prestrat: PrefilterStrategy): Pre {
        return Pre {
            prestate: prestate,
            prestrat: prestrat,
        };
    }

    /// Runs the prefilter on `haystack` and records how many bytes were skipped.
    pub fn find(*_, haystack: []const u8): usize? {
        const result = _.prestrat.find(haystack);
        if (pos := result) {
            _.prestate.update(pos);
            return pos;
        }
        _.prestate.update(haystack.len);
        return null;
    }

    /// Returns `true` if the prefilter should still be used.
    pub fn is_effective(*_): bool {
        return _.prestate.is_effective();
    }
}
