// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// Self-contained verification corpus & runners for `memchr`, `memmem`, `TwoWay`,
// `RabinKarp`, `ShiftOr`, and `PackedPair`, mirrored from
// `src/tests/memchr/mod.rs`, `src/tests/substring/mod.rs`, and `src/tests/packedpair.rs`.

import {
    opt_usize_eq,
    verify_memchr_one,
    verify_memchr_three,
    verify_memchr_two,
    verify_substring_forward,
    verify_substring_reverse,
} from "./ext.cp";
import { One, Three, Two } from "./arch_generic_memchr.cp";
import {
    Avx2One,
    Avx2Three,
    Avx2Two,
    Sse2One,
    Sse2Three,
    Sse2Two,
} from "./arch_simd_memchr.cp";
import {
    NeonOne,
    NeonThree,
    NeonTwo,
    WasmOne,
    WasmThree,
    WasmTwo,
} from "./arch_portable_simd.cp";
import {
    memchr,
    memchr2,
    memchr3,
    memrchr,
    memrchr2,
    memrchr3,
} from "./memchr_iter.cp";
import {
    PackedPairFallbackFinder,
    Pair,
} from "./memmem_rarebytes.cp";
import {
    RabinKarpFinder,
    RabinKarpFinderRev,
} from "./memmem_rabinkarp.cp";
import {
    Avx2PackedPairFinder,
    NeonPackedPairFinder,
    PrefilterConfig,
    Sse2PackedPairFinder,
    WasmPackedPairFinder,
} from "./memmem_packedpair.cp";
import {
    ShiftOrFinder,
    TwoWayFinder,
    TwoWayFinderRev,
    assert_suffix_max_forward,
    assert_suffix_max_reverse,
    assert_suffix_min_forward,
    assert_suffix_min_reverse,
} from "./memmem_twoway.cp";
import {
    Finder,
    FinderBuilder,
    FinderRev,
    find,
    rfind,
} from "./memmem.cp";

const FEATURE_TESTS_HARNESS: bool = true;

// ============================================================================
// Verification Summary Report
// ============================================================================

/// Result summary returned by `memchr` / `memmem` verification runners.
@[Copy, Clone, Debug, Default, PartialEq, Eq]
pub struct VerificationReport {
    /// Total number of test cases executed.
    pub total: usize = 0,
    /// Number of test cases that passed.
    pub passed: usize = 0,
    /// Number of test cases that failed.
    pub failed: usize = 0,

    /// Creates an empty `VerificationReport`.
    pub static fn new(): VerificationReport {
        return VerificationReport {
            total: 0,
            passed: 0,
            failed: 0,
        };
    }

    /// Records the outcome of a single check.
    pub fn record(*_, ok: bool) {
        _.total += 1;
        if (ok) {
            _.passed += 1;
        } else {
            _.failed += 1;
        }
    }

    /// Merges another `VerificationReport` into this one.
    pub fn merge(*_, other: VerificationReport) {
        _.total += other.total;
        _.passed += other.passed;
        _.failed += other.failed;
    }

    /// Returns `true` if every recorded check passed.
    pub fn all_passed(): bool {
        return _.failed == 0;
    }
}

// ============================================================================
// `memchr` Seed Corpus (`src/tests/memchr/mod.rs::SEEDS`)
// ============================================================================

/// A single byte-search seed case (1, 2, or 3 needles).
@[Copy, Clone, Debug]
pub struct MemchrSeed {
    /// Input haystack bytes.
    pub haystack: []const u8,
    /// Number of active needles (`1`, `2`, or `3`).
    pub needle_count: u8,
    /// First needle byte.
    pub n1: u8,
    /// Second needle byte (used when `needle_count >= 2`).
    pub n2: u8,
    /// Third needle byte (used when `needle_count == 3`).
    pub n3: u8,
    /// Expected first match offset (`null` if absent).
    pub expected_first: usize?,
    /// Expected last match offset (`null` if absent).
    pub expected_last: usize?,
    /// Expected total match count (for 1-needle seeds).
    pub expected_count: usize,

    /// Constructs a 1-byte seed.
    pub static fn one(
        haystack: []const u8,
        n1: u8,
        first: usize?,
        last: usize?,
        count: usize,
    ): MemchrSeed {
        return MemchrSeed {
            haystack: haystack,
            needle_count: 1,
            n1: n1,
            n2: n1,
            n3: n1,
            expected_first: first,
            expected_last: last,
            expected_count: count,
        };
    }

    /// Constructs a 2-byte seed.
    pub static fn two(
        haystack: []const u8,
        n1: u8,
        n2: u8,
        first: usize?,
        last: usize?,
    ): MemchrSeed {
        return MemchrSeed {
            haystack: haystack,
            needle_count: 2,
            n1: n1,
            n2: n2,
            n3: n2,
            expected_first: first,
            expected_last: last,
            expected_count: 0,
        };
    }

    /// Constructs a 3-byte seed.
    pub static fn three(
        haystack: []const u8,
        n1: u8,
        n2: u8,
        n3: u8,
        first: usize?,
        last: usize?,
    ): MemchrSeed {
        return MemchrSeed {
            haystack: haystack,
            needle_count: 3,
            n1: n1,
            n2: n2,
            n3: n3,
            expected_first: first,
            expected_last: last,
            expected_count: 0,
        };
    }
}

/// Official Rust `memchr` seed corpus (`src/tests/memchr/mod.rs::SEEDS`).
@cfg(FEATURE_TESTS_HARNESS)
pub const MEMCHR_SEEDS: [25]MemchrSeed = [
    MemchrSeed.one("a", 'a', 0, 0, 1),
    MemchrSeed.one("aa", 'a', 0, 1, 2),
    MemchrSeed.one("aaa", 'a', 0, 2, 3),
    MemchrSeed.one("", 'a', null, null, 0),
    MemchrSeed.one("z", 'a', null, null, 0),
    MemchrSeed.one("zz", 'a', null, null, 0),
    MemchrSeed.one("zza", 'a', 2, 2, 1),
    MemchrSeed.one("zaza", 'a', 1, 3, 2),
    MemchrSeed.one("zzza", 'a', 3, 3, 1),
    MemchrSeed.one("\x00a", 'a', 1, 1, 1),
    MemchrSeed.one("\x00", 0, 0, 0, 1),
    MemchrSeed.one("\x00\x00", 0, 0, 1, 2),
    MemchrSeed.one("\x00a\x00", 0, 0, 2, 2),
    MemchrSeed.one("zzzzzzzzzzzzzzzza", 'a', 16, 16, 1),
    MemchrSeed.one("zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzza", 'a', 32, 32, 1),
    MemchrSeed.two("az", 'a', 'z', 0, 1),
    MemchrSeed.two("az", 'x', 'y', null, null),
    MemchrSeed.two("az", 'a', 'y', 0, 0),
    MemchrSeed.two("az", 'x', 'z', 1, 1),
    MemchrSeed.two("yyyyaz", 'a', 'z', 4, 5),
    MemchrSeed.two("yyyyaz", 'z', 'a', 4, 5),
    MemchrSeed.three("xyz", 'x', 'y', 'z', 0, 2),
    MemchrSeed.three("zxy", 'x', 'y', 'z', 0, 2),
    MemchrSeed.three("zxy", 'x', 'a', 'z', 0, 1),
    MemchrSeed.three("yxz", 't', 'a', 'z', 2, 2),
];

/// Runs all 1-, 2-, and 3-byte `MEMCHR_SEEDS` across SWAR, SSE2, AVX2, NEON, WASM,
/// and top-level `memchr*` APIs, verifying against both expected offsets and naive oracles.
@cfg(FEATURE_TESTS_HARNESS)
pub fn run_memchr_corpus(): VerificationReport {
    let report = VerificationReport.new();
    let idx: usize = 0;
    while (idx < MEMCHR_SEEDS.len) : (idx += 1) {
        const seed = MEMCHR_SEEDS[idx];
        if (seed.needle_count == 1) {
            const top_f = memchr(seed.n1, seed.haystack);
            const top_r = memrchr(seed.n1, seed.haystack);
            const swar = One.new(seed.n1);
            const sse2 = Sse2One.new_unchecked(seed.n1);
            const avx2 = Avx2One.new_unchecked(seed.n1);
            const neon = NeonOne.new_unchecked(seed.n1);
            const wasm = WasmOne.new_unchecked(seed.n1);

            report.record(opt_usize_eq(top_f, seed.expected_first));
            report.record(opt_usize_eq(top_r, seed.expected_last));
            report.record(verify_memchr_one(
                seed.n1,
                seed.haystack,
                swar.find(seed.haystack),
                swar.rfind(seed.haystack),
                swar.count(seed.haystack),
            ));
            report.record(verify_memchr_one(
                seed.n1,
                seed.haystack,
                sse2.find(seed.haystack),
                sse2.rfind(seed.haystack),
                sse2.count(seed.haystack),
            ));
            report.record(verify_memchr_one(
                seed.n1,
                seed.haystack,
                avx2.find(seed.haystack),
                avx2.rfind(seed.haystack),
                avx2.count(seed.haystack),
            ));
            report.record(verify_memchr_one(
                seed.n1,
                seed.haystack,
                neon.find(seed.haystack),
                neon.rfind(seed.haystack),
                neon.count(seed.haystack),
            ));
            report.record(verify_memchr_one(
                seed.n1,
                seed.haystack,
                wasm.find(seed.haystack),
                wasm.rfind(seed.haystack),
                wasm.count(seed.haystack),
            ));
        } else if (seed.needle_count == 2) {
            const top_f = memchr2(seed.n1, seed.n2, seed.haystack);
            const top_r = memrchr2(seed.n1, seed.n2, seed.haystack);
            const swar = Two.new(seed.n1, seed.n2);
            const sse2 = Sse2Two.new_unchecked(seed.n1, seed.n2);
            const avx2 = Avx2Two.new_unchecked(seed.n1, seed.n2);
            const neon = NeonTwo.new_unchecked(seed.n1, seed.n2);
            const wasm = WasmTwo.new_unchecked(seed.n1, seed.n2);

            report.record(opt_usize_eq(top_f, seed.expected_first));
            report.record(opt_usize_eq(top_r, seed.expected_last));
            report.record(verify_memchr_two(seed.n1, seed.n2, seed.haystack, swar.find(seed.haystack), swar.rfind(seed.haystack)));
            report.record(verify_memchr_two(seed.n1, seed.n2, seed.haystack, sse2.find(seed.haystack), sse2.rfind(seed.haystack)));
            report.record(verify_memchr_two(seed.n1, seed.n2, seed.haystack, avx2.find(seed.haystack), avx2.rfind(seed.haystack)));
            report.record(verify_memchr_two(seed.n1, seed.n2, seed.haystack, neon.find(seed.haystack), neon.rfind(seed.haystack)));
            report.record(verify_memchr_two(seed.n1, seed.n2, seed.haystack, wasm.find(seed.haystack), wasm.rfind(seed.haystack)));
        } else {
            const top_f = memchr3(seed.n1, seed.n2, seed.n3, seed.haystack);
            const top_r = memrchr3(seed.n1, seed.n2, seed.n3, seed.haystack);
            const swar = Three.new(seed.n1, seed.n2, seed.n3);
            const sse2 = Sse2Three.new_unchecked(seed.n1, seed.n2, seed.n3);
            const avx2 = Avx2Three.new_unchecked(seed.n1, seed.n2, seed.n3);
            const neon = NeonThree.new_unchecked(seed.n1, seed.n2, seed.n3);
            const wasm = WasmThree.new_unchecked(seed.n1, seed.n2, seed.n3);

            report.record(opt_usize_eq(top_f, seed.expected_first));
            report.record(opt_usize_eq(top_r, seed.expected_last));
            report.record(verify_memchr_three(seed.n1, seed.n2, seed.n3, seed.haystack, swar.find(seed.haystack), swar.rfind(seed.haystack)));
            report.record(verify_memchr_three(seed.n1, seed.n2, seed.n3, seed.haystack, sse2.find(seed.haystack), sse2.rfind(seed.haystack)));
            report.record(verify_memchr_three(seed.n1, seed.n2, seed.n3, seed.haystack, avx2.find(seed.haystack), avx2.rfind(seed.haystack)));
            report.record(verify_memchr_three(seed.n1, seed.n2, seed.n3, seed.haystack, neon.find(seed.haystack), neon.rfind(seed.haystack)));
            report.record(verify_memchr_three(seed.n1, seed.n2, seed.n3, seed.haystack, wasm.find(seed.haystack), wasm.rfind(seed.haystack)));
        }
    }
    return report;
}

// ============================================================================
// Substring Seed Corpus (`src/tests/substring/mod.rs::SEEDS`)
// ============================================================================

/// A single substring search seed case (forward and reverse expected offsets).
@[Copy, Clone, Debug]
pub struct SubstringSeed {
    /// Needle bytes.
    pub needle: []const u8,
    /// Haystack bytes.
    pub haystack: []const u8,
    /// Expected forward match offset.
    pub fwd: usize?,
    /// Expected reverse match offset.
    pub rev: usize?,

    /// Constructs a new `SubstringSeed`.
    pub static fn new(needle: []const u8, haystack: []const u8, fwd: usize?, rev: usize?): SubstringSeed {
        return SubstringSeed {
            needle: needle,
            haystack: haystack,
            fwd: fwd,
            rev: rev,
        };
    }
}

/// Official Rust `memmem` substring seed corpus (`src/tests/substring/mod.rs::SEEDS`).
@cfg(FEATURE_TESTS_HARNESS)
pub const SUBSTRING_SEEDS: [38]SubstringSeed = [
    SubstringSeed.new("", "", 0, 0),
    SubstringSeed.new("", "a", 0, 1),
    SubstringSeed.new("", "ab", 0, 2),
    SubstringSeed.new("", "abc", 0, 3),
    SubstringSeed.new("a", "", null, null),
    SubstringSeed.new("a", "a", 0, 0),
    SubstringSeed.new("a", "aa", 0, 1),
    SubstringSeed.new("a", "ba", 1, 1),
    SubstringSeed.new("a", "bba", 2, 2),
    SubstringSeed.new("a", "bbba", 3, 3),
    SubstringSeed.new("a", "bbbab", 3, 3),
    SubstringSeed.new("a", "bbbabb", 3, 3),
    SubstringSeed.new("a", "bbbabbb", 3, 3),
    SubstringSeed.new("a", "bbbbbb", null, null),
    SubstringSeed.new("ab", "", null, null),
    SubstringSeed.new("ab", "a", null, null),
    SubstringSeed.new("ab", "b", null, null),
    SubstringSeed.new("ab", "ab", 0, 0),
    SubstringSeed.new("ab", "aab", 1, 1),
    SubstringSeed.new("ab", "aaab", 2, 2),
    SubstringSeed.new("ab", "abaab", 0, 3),
    SubstringSeed.new("ab", "baaab", 3, 3),
    SubstringSeed.new("ab", "acb", null, null),
    SubstringSeed.new("ab", "abba", 0, 0),
    SubstringSeed.new("abc", "ab", null, null),
    SubstringSeed.new("abc", "abc", 0, 0),
    SubstringSeed.new("abc", "abcz", 0, 0),
    SubstringSeed.new("abc", "abczz", 0, 0),
    SubstringSeed.new("abc", "zabc", 1, 1),
    SubstringSeed.new("abc", "zzabc", 2, 2),
    SubstringSeed.new("abc", "azbc", null, null),
    SubstringSeed.new("abc", "abzc", null, null),
    SubstringSeed.new("abczdef", "abczdefzzzzzzzzzzzzzzzzzzzz", 0, 0),
    SubstringSeed.new("abczdef", "zzzzzzzzzzzzzzzzzzzzabczdef", 20, 20),
    SubstringSeed.new("xyz", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaxyz", 32, 32),
    SubstringSeed.new("\x00\x15", "\x00\x15\x15\x00", 0, 0),
    SubstringSeed.new("\x00\x1e", "\x1e\x00", null, null),
    SubstringSeed.new("abab", "ababaz", 0, 0),
];

/// Runs all `SUBSTRING_SEEDS` across `memmem::find`, `memmem::rfind`, `Finder`,
/// `FinderRev`, `FinderBuilder` (with `Prefilter.None`), `TwoWayFinder`,
/// `TwoWayFinderRev`, `RabinKarpFinder`, `RabinKarpFinderRev`, and `ShiftOrFinder`.
@cfg(FEATURE_TESTS_HARNESS)
pub fn run_substring_corpus(): VerificationReport {
    let report = VerificationReport.new();
    let idx: usize = 0;
    while (idx < SUBSTRING_SEEDS.len) : (idx += 1) {
        const s = SUBSTRING_SEEDS[idx];
        const f_res = find(s.haystack, s.needle);
        const r_res = rfind(s.haystack, s.needle);
        report.record(opt_usize_eq(f_res, s.fwd));
        report.record(opt_usize_eq(r_res, s.rev));
        report.record(verify_substring_forward(s.haystack, s.needle, Finder.new(s.needle).find(s.haystack)));
        report.record(verify_substring_reverse(s.haystack, s.needle, FinderRev.new(s.needle).rfind(s.haystack)));

        let builder = FinderBuilder.new();
        const no_pre = builder.prefilter(PrefilterConfig.None).build_forward(s.needle);
        report.record(verify_substring_forward(s.haystack, s.needle, no_pre.find(s.haystack)));

        const tw_f = TwoWayFinder.new(s.needle);
        const tw_r = TwoWayFinderRev.new(s.needle);
        report.record(verify_substring_forward(s.haystack, s.needle, tw_f.find(s.haystack, s.needle)));
        report.record(verify_substring_reverse(s.haystack, s.needle, tw_r.rfind(s.haystack, s.needle)));

        const rk_f = RabinKarpFinder.new(s.needle);
        const rk_r = RabinKarpFinderRev.new(s.needle);
        report.record(verify_substring_forward(s.haystack, s.needle, rk_f.find(s.haystack, s.needle)));
        report.record(verify_substring_reverse(s.haystack, s.needle, rk_r.rfind(s.haystack, s.needle)));

        if (so := ShiftOrFinder.new(s.needle)) {
            report.record(verify_substring_forward(s.haystack, s.needle, so.find(s.haystack)));
        }
    }
    return report;
}

/// Runs Two-Way critical factorization suffix tests (ported from `twoway.rs::suffix_forward`
/// and `twoway.rs::suffix_reverse`).
@cfg(FEATURE_TESTS_HARNESS)
pub fn run_twoway_suffix_checks(): VerificationReport {
    let report = VerificationReport.new();
    report.record(assert_suffix_min_forward("a", "a", 1));
    report.record(assert_suffix_max_forward("a", "a", 1));
    report.record(assert_suffix_min_forward("ab", "ab", 2));
    report.record(assert_suffix_max_forward("ab", "b", 1));
    report.record(assert_suffix_min_forward("ba", "a", 1));
    report.record(assert_suffix_max_forward("ba", "ba", 2));
    report.record(assert_suffix_min_forward("abc", "abc", 3));
    report.record(assert_suffix_max_forward("abc", "c", 1));
    report.record(assert_suffix_min_forward("acb", "acb", 3));
    report.record(assert_suffix_max_forward("acb", "cb", 2));
    report.record(assert_suffix_min_forward("cba", "a", 1));
    report.record(assert_suffix_max_forward("cba", "cba", 3));
    report.record(assert_suffix_min_forward("abcabc", "abcabc", 3));
    report.record(assert_suffix_max_forward("abcabc", "cabc", 3));
    report.record(assert_suffix_min_forward("abczz", "abczz", 5));
    report.record(assert_suffix_max_forward("abczz", "zz", 1));
    report.record(assert_suffix_min_forward("zzabc", "abc", 3));
    report.record(assert_suffix_max_forward("zzabc", "zzabc", 5));
    report.record(assert_suffix_min_forward("aaa", "aaa", 1));
    report.record(assert_suffix_max_forward("aaa", "aaa", 1));
    report.record(assert_suffix_min_forward("foobar", "ar", 2));
    report.record(assert_suffix_max_forward("foobar", "r", 1));

    report.record(assert_suffix_min_reverse("a", "a", 1));
    report.record(assert_suffix_max_reverse("a", "a", 1));
    report.record(assert_suffix_min_reverse("ab", "a", 1));
    report.record(assert_suffix_max_reverse("ab", "ab", 2));
    report.record(assert_suffix_min_reverse("ba", "ba", 2));
    report.record(assert_suffix_max_reverse("ba", "b", 1));
    report.record(assert_suffix_min_reverse("abc", "a", 1));
    report.record(assert_suffix_max_reverse("abc", "abc", 3));
    report.record(assert_suffix_min_reverse("acb", "a", 1));
    report.record(assert_suffix_max_reverse("acb", "ac", 2));
    report.record(assert_suffix_min_reverse("cba", "cba", 3));
    report.record(assert_suffix_max_reverse("cba", "c", 1));
    report.record(assert_suffix_min_reverse("abcabc", "abca", 3));
    report.record(assert_suffix_max_reverse("abcabc", "abcabc", 3));
    report.record(assert_suffix_min_reverse("abczz", "a", 1));
    report.record(assert_suffix_max_reverse("abczz", "abczz", 5));
    report.record(assert_suffix_min_reverse("zzabc", "zza", 3));
    report.record(assert_suffix_max_reverse("zzabc", "zz", 1));
    report.record(assert_suffix_min_reverse("aaa", "aaa", 1));
    report.record(assert_suffix_max_reverse("aaa", "aaa", 1));
    return report;
}

/// Runs packed-pair verification across fallback, SSE2, AVX2, NEON, and WASM128
/// backends (mirrored from `src/tests/packedpair.rs`).
@cfg(FEATURE_TESTS_HARNESS)
pub fn run_packedpair_corpus(): VerificationReport {
    let report = VerificationReport.new();
    const long_hay = "0123456789abcdef0123456789abcdef____needle_here____0123456789abcdef";
    const pat = "needle_here";

    if (pair := Pair.new(pat)) {
        if (fb := PackedPairFallbackFinder.with_pair(pat, pair)) {
            if (cand := fb.find_prefilter(long_hay)) {
                report.record(cand <= 36);
            } else {
                report.record(false);
            }
        }
        if (sse := Sse2PackedPairFinder.with_pair(pat, pair)) {
            report.record(opt_usize_eq(sse.find(long_hay, pat), 36));
        }
        if (avx := Avx2PackedPairFinder.with_pair(pat, pair)) {
            report.record(opt_usize_eq(avx.find(long_hay, pat), 36));
        }
        if (neon := NeonPackedPairFinder.with_pair(pat, pair)) {
            report.record(opt_usize_eq(neon.find(long_hay, pat), 36));
        }
        if (wasm := WasmPackedPairFinder.with_pair(pat, pair)) {
            report.record(opt_usize_eq(wasm.find(long_hay, pat), 36));
        }
    }
    return report;
}

/// Runs all verification suites (`memchr`, `memmem`, Two-Way suffixes, and `packedpair`).
@cfg(FEATURE_TESTS_HARNESS)
pub fn run_all_verification_suites(): VerificationReport {
    let report = VerificationReport.new();
    report.merge(run_memchr_corpus());
    report.merge(run_substring_corpus());
    report.merge(run_twoway_suffix_checks());
    report.merge(run_packedpair_corpus());
    return report;
}
