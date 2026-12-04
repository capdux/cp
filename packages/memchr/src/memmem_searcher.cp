// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// Meta forward & reverse substring searchers (`Searcher`, `SearcherRev`,
// `SearcherKind`, `SearcherRevKind`, `TwoWayWithPrefilter`, `do_packed_search`),
// mirrored from `src/memmem/searcher.rs`.

import { memchr_trace } from "./ext.cp";
import { memchr, memrchr } from "./memchr_iter.cp";
import {
    DEFAULT_FREQUENCY_RANK,
    Pair,
} from "./memmem_rarebytes.cp";
import {
    RabinKarpFinder,
    RabinKarpFinderRev,
    rabinkarp_is_fast,
} from "./memmem_rabinkarp.cp";
import {
    Avx2PackedPairFinder,
    NeonPackedPairFinder,
    Pre,
    PrefilterConfig,
    PrefilterState,
    PrefilterStrategy,
    Sse2PackedPairFinder,
    WasmPackedPairFinder,
    prefilter_config_is_none,
} from "./memmem_packedpair.cp";
import {
    TwoWayFinder,
    TwoWayFinderRev,
} from "./memmem_twoway.cp";

const FEATURE_AVX2: bool = true;
const FEATURE_SSE2: bool = true;

// ============================================================================
// Packed-Search Heuristic (`do_packed_search`)
// ============================================================================

/// Returns `true` if `needle` has the right length (`2 <= len <= 32`) for a
/// vectorized packed-pair algorithm to handle the entirety of substring search.
///
/// Mirrors Rust `memchr::memmem::searcher::do_packed_search`.
pub fn do_packed_search(needle: []const u8): bool {
    const MIN_LEN: usize = 2;
    const MAX_LEN: usize = 32;
    return needle.len >= MIN_LEN && needle.len <= MAX_LEN;
}

// ============================================================================
// Forward Meta `Searcher` (`src/memmem/searcher.rs::Searcher`)
// ============================================================================

/// Active forward substring search strategy selected at `Searcher` construction time.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum SearcherKind {
    /// Empty needle: matches at offset 0 of any haystack.
    Empty,
    /// Single-byte needle: delegates directly to SIMD `memchr`.
    OneByte,
    /// Scalar Two-Way without prefilter.
    TwoWay,
    /// Scalar Two-Way accelerated by a dynamic `PrefilterStrategy`.
    TwoWayWithPrefilter,
    /// 128-bit SSE2 packed-pair full searcher.
    Sse2,
    /// 256-bit AVX2 packed-pair full searcher.
    Avx2,
    /// AArch64 NEON packed-pair full searcher.
    Neon,
    /// WASM32 SIMD128 packed-pair full searcher.
    Simd128,
}

/// Pairs a `TwoWayFinder` with a `PrefilterStrategy`.
///
/// Mirrors Rust `memchr::memmem::searcher::TwoWayWithPrefilter`.
@[Copy, Clone, Debug]
pub struct TwoWayWithPrefilter {
    /// Two-Way substring finder.
    pub finder: TwoWayFinder,
    /// Prefilter strategy for candidate skipping.
    pub prestrat: PrefilterStrategy,
}

/// A "meta" forward substring searcher that chooses the optimal algorithm based
/// on needle length, byte frequency heuristics, prefilter config, and SIMD support.
///
/// Mirrors Rust `memchr::memmem::searcher::Searcher`.
@[Copy, Clone, Debug]
pub struct Searcher {
    /// Active strategy tag.
    pub kind: SearcherKind,
    /// Rabin-Karp fallback used for very short haystacks (`len < 16` or `< min_haystack_len`).
    pub rabinkarp: RabinKarpFinder,
    /// Single byte (valid when `kind == SearcherKind.OneByte`).
    one_byte: u8,
    /// Scalar Two-Way finder (valid when `kind == TwoWay` or `TwoWayWithPrefilter`).
    two_way_finder: TwoWayFinder?,
    /// Prefilter strategy (valid when `kind == TwoWayWithPrefilter`).
    prestrat: PrefilterStrategy?,
    /// SSE2 packed-pair finder (valid when `kind == Sse2`).
    sse2_finder: Sse2PackedPairFinder?,
    /// AVX2 packed-pair finder (valid when `kind == Avx2`).
    avx2_finder: Avx2PackedPairFinder?,
    /// NEON packed-pair finder (valid when `kind == Neon`).
    neon_finder: NeonPackedPairFinder?,
    /// WASM SIMD128 packed-pair finder (valid when `kind == Simd128`).
    wasm_finder: WasmPackedPairFinder?,

    /// Creates a new forward meta `Searcher` using the default byte frequency rank table.
    pub static fn new(prefilter: PrefilterConfig, needle: []const u8): Searcher {
        return Searcher.with_rank_table(prefilter, DEFAULT_FREQUENCY_RANK, needle);
    }

    /// Creates a new forward meta `Searcher` using a custom 256-byte frequency rank table.
    pub static fn with_rank_table(
        prefilter: PrefilterConfig,
        rank_table: [256]u8,
        needle: []const u8,
    ): Searcher {
        const rk = RabinKarpFinder.new(needle);
        if (needle.len == 0) {
            memchr_trace("Searcher", "building empty substring searcher");
            return Searcher {
                kind: SearcherKind.Empty,
                rabinkarp: rk,
                one_byte: 0,
                two_way_finder: null,
                prestrat: null,
                sse2_finder: null,
                avx2_finder: null,
                neon_finder: null,
                wasm_finder: null,
            };
        }
        if (needle.len == 1) {
            memchr_trace("Searcher", "building one-byte substring searcher");
            return Searcher {
                kind: SearcherKind.OneByte,
                rabinkarp: rk,
                one_byte: needle[0],
                two_way_finder: null,
                prestrat: null,
                sse2_finder: null,
                avx2_finder: null,
                neon_finder: null,
                wasm_finder: null,
            };
        }
        const pair_opt = Pair.with_rank_table(needle, rank_table);
        if (pair := pair_opt) {
            if (FEATURE_AVX2) {
                if (pp := Avx2PackedPairFinder.with_pair(needle, pair)) {
                    if (do_packed_search(needle)) {
                        memchr_trace("Searcher", "building x86_64 AVX2 substring searcher");
                        return Searcher {
                            kind: SearcherKind.Avx2,
                            rabinkarp: rk,
                            one_byte: 0,
                            two_way_finder: null,
                            prestrat: null,
                            sse2_finder: null,
                            avx2_finder: pp,
                            neon_finder: null,
                            wasm_finder: null,
                        };
                    }
                    if (prefilter_config_is_none(prefilter)) {
                        return Searcher.twoway(needle, rk, null);
                    }
                    const ps = PrefilterStrategy.avx2(pp, needle);
                    return Searcher.twoway(needle, rk, ps);
                }
            }
            if (FEATURE_SSE2) {
                if (pp := Sse2PackedPairFinder.with_pair(needle, pair)) {
                    if (do_packed_search(needle)) {
                        memchr_trace("Searcher", "building x86_64 SSE2 substring searcher");
                        return Searcher {
                            kind: SearcherKind.Sse2,
                            rabinkarp: rk,
                            one_byte: 0,
                            two_way_finder: null,
                            prestrat: null,
                            sse2_finder: pp,
                            avx2_finder: null,
                            neon_finder: null,
                            wasm_finder: null,
                        };
                    }
                    if (prefilter_config_is_none(prefilter)) {
                        return Searcher.twoway(needle, rk, null);
                    }
                    const ps = PrefilterStrategy.sse2(pp, needle);
                    return Searcher.twoway(needle, rk, ps);
                }
            }
            if (prefilter_config_is_none(prefilter)) {
                return Searcher.twoway(needle, rk, null);
            }
            const ps = PrefilterStrategy.fallback(rank_table, pair, needle);
            return Searcher.twoway(needle, rk, ps);
        }
        return Searcher.twoway(needle, rk, null);
    }

    /// Creates a scalar Two-Way searcher, optionally accelerated by `prestrat`.
    pub static fn twoway(
        needle: []const u8,
        rk: RabinKarpFinder,
        prestrat: PrefilterStrategy?,
    ): Searcher {
        const tw = TwoWayFinder.new(needle);
        if (ps := prestrat) {
            memchr_trace("Searcher", "building scalar two-way substring searcher with prefilter");
            return Searcher {
                kind: SearcherKind.TwoWayWithPrefilter,
                rabinkarp: rk,
                one_byte: 0,
                two_way_finder: tw,
                prestrat: ps,
                sse2_finder: null,
                avx2_finder: null,
                neon_finder: null,
                wasm_finder: null,
            };
        }
        memchr_trace("Searcher", "building scalar two-way substring searcher");
        return Searcher {
            kind: SearcherKind.TwoWay,
            rabinkarp: rk,
            one_byte: 0,
            two_way_finder: tw,
            prestrat: null,
            sse2_finder: null,
            avx2_finder: null,
            neon_finder: null,
            wasm_finder: null,
        };
    }

    /// Searches `haystack` for the first occurrence of `needle`, updating `prestate`.
    pub fn find(prestate: *PrefilterState, haystack: []const u8, needle: []const u8): usize? {
        if (haystack.len < needle.len) {
            return null;
        }
        switch (_.kind) {
            .Empty => return 0,
            .OneByte => return memchr(_.one_byte, haystack),
            .TwoWay => {
                if (rabinkarp_is_fast(haystack, needle)) {
                    return _.rabinkarp.find(haystack, needle);
                }
                if (tw := _.two_way_finder) {
                    return tw.find(haystack, needle);
                }
                return _.rabinkarp.find(haystack, needle);
            },
            .TwoWayWithPrefilter => {
                if (rabinkarp_is_fast(haystack, needle)) {
                    return _.rabinkarp.find(haystack, needle);
                }
                if (tw := _.two_way_finder) {
                    if (ps := _.prestrat) {
                        let pre = Pre.new(prestate.*, ps);
                        const hit = tw.find_with_prefilter(*pre, haystack, needle);
                        prestate.* = pre.prestate;
                        return hit;
                    }
                    return tw.find(haystack, needle);
                }
                return _.rabinkarp.find(haystack, needle);
            },
            .Sse2 => {
                if (f := _.sse2_finder) {
                    if (haystack.len < f.min_haystack_len()) {
                        return _.rabinkarp.find(haystack, needle);
                    }
                    return f.find(haystack, needle);
                }
                return _.rabinkarp.find(haystack, needle);
            },
            .Avx2 => {
                if (f := _.avx2_finder) {
                    if (haystack.len < f.min_haystack_len()) {
                        return _.rabinkarp.find(haystack, needle);
                    }
                    return f.find(haystack, needle);
                }
                return _.rabinkarp.find(haystack, needle);
            },
            .Neon => {
                if (f := _.neon_finder) {
                    if (haystack.len < f.min_haystack_len()) {
                        return _.rabinkarp.find(haystack, needle);
                    }
                    return f.find(haystack, needle);
                }
                return _.rabinkarp.find(haystack, needle);
            },
            .Simd128 => {
                if (f := _.wasm_finder) {
                    if (haystack.len < f.min_haystack_len()) {
                        return _.rabinkarp.find(haystack, needle);
                    }
                    return f.find(haystack, needle);
                }
                return _.rabinkarp.find(haystack, needle);
            },
        }
    }
}

// ============================================================================
// Reverse Meta `SearcherRev` (`src/memmem/searcher.rs::SearcherRev`)
// ============================================================================

/// Active reverse substring search strategy.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum SearcherRevKind {
    /// Empty needle: matches at `haystack.len`.
    Empty,
    /// Single-byte needle: delegates directly to SIMD `memrchr`.
    OneByte,
    /// Reverse Two-Way (with Rabin-Karp fast path for short haystacks).
    TwoWay,
}

/// A "meta" reverse substring searcher.
///
/// Mirrors Rust `memchr::memmem::searcher::SearcherRev`.
@[Copy, Clone, Debug]
pub struct SearcherRev {
    /// Active reverse strategy tag.
    pub kind: SearcherRevKind,
    /// Reverse Rabin-Karp fallback for short haystacks.
    pub rabinkarp: RabinKarpFinderRev,
    /// Single byte (valid when `kind == OneByte`).
    one_byte: u8,
    /// Reverse Two-Way finder (valid when `kind == TwoWay`).
    two_way_rev: TwoWayFinderRev?,

    /// Creates a new reverse meta `SearcherRev` for `needle`.
    pub static fn new(needle: []const u8): SearcherRev {
        const rk = RabinKarpFinderRev.new(needle);
        if (needle.len == 0) {
            memchr_trace("SearcherRev", "building empty reverse substring searcher");
            return SearcherRev {
                kind: SearcherRevKind.Empty,
                rabinkarp: rk,
                one_byte: 0,
                two_way_rev: null,
            };
        }
        if (needle.len == 1) {
            memchr_trace("SearcherRev", "building one-byte reverse substring searcher");
            return SearcherRev {
                kind: SearcherRevKind.OneByte,
                rabinkarp: rk,
                one_byte: needle[0],
                two_way_rev: null,
            };
        }
        memchr_trace("SearcherRev", "building scalar two-way reverse substring searcher");
        return SearcherRev {
            kind: SearcherRevKind.TwoWay,
            rabinkarp: rk,
            one_byte: 0,
            two_way_rev: TwoWayFinderRev.new(needle),
        };
    }

    /// Searches `haystack` for the last occurrence of `needle`, or `null`.
    pub fn rfind(haystack: []const u8, needle: []const u8): usize? {
        if (haystack.len < needle.len) {
            return null;
        }
        switch (_.kind) {
            .Empty => return haystack.len,
            .OneByte => return memrchr(_.one_byte, haystack),
            .TwoWay => {
                if (rabinkarp_is_fast(haystack, needle)) {
                    return _.rabinkarp.rfind(haystack, needle);
                }
                if (tw := _.two_way_rev) {
                    return tw.rfind(haystack, needle);
                }
                return _.rabinkarp.rfind(haystack, needle);
            },
        }
    }
}
