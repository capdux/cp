// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// @cap/memchr — Pure CP 1:1 Rust `memchr` v2.8.0 parity crate root.
//
// Provides heavily optimized SIMD/SWAR routines for 1-, 2-, and 3-byte forward
// and reverse search (`memchr`, `memchr2`, `memchr3`, `memrchr`, `memrchr2`,
// `memrchr3`), double-ended iterators (`Memchr`, `Memchr2`, `Memchr3`), and
// substring search (`memmem`: `find`, `rfind`, `find_iter`, `rfind_iter`,
// `Finder`, `FinderRev`, `FinderBuilder`, `Prefilter`), plus architecture
// primitives (`One`, `Two`, `Three`, `TwoWay`, `RabinKarp`, `ShiftOr`,
// `PackedPair`, `HeuristicFrequencyRank`, `CowBytes`).

import {
    Memchr,
    memchr,
} from "./memchr_iter.cp";
import {
    find,
    rfind,
} from "./memmem.cp";

// ============================================================================
// Official Rust `memchr` Re-Exports (Single Source of Truth)
// ============================================================================

export * from "./ext.cp";
export * from "./cow.cp";
export * from "./vector.cp";
export * from "./arch_generic_memchr.cp";
export * from "./arch_simd_memchr.cp";
export * from "./arch_portable_simd.cp";
export * from "./memchr_iter.cp";
export * from "./memmem_rarebytes.cp";
export * from "./memmem_rabinkarp.cp";
export * from "./memmem_packedpair.cp";
export * from "./memmem_twoway.cp";
export * from "./memmem_searcher.cp";
export * from "./memmem.cp";
export * from "./tests_harness.cp";

// ============================================================================
// Legacy Thin Wrappers (backward compatibility for existing CP callers)
// ============================================================================

/// Counts all occurrences of `needle` in `haystack` (delegates to `Memchr.new().count()`).
pub fn memchrCount(needle: u8, haystack: []const u8): usize {
    let it = Memchr.new(needle, haystack);
    return it.count();
}

/// Alias for `memchrCount`, counting all occurrences of `needle` in `haystack`.
pub fn countByte(needle: u8, haystack: []const u8): usize {
    return memchrCount(needle, haystack);
}

/// Locates all occurrences of `needle` in `haystack`, writing offsets into `out_offsets`.
/// Returns the number of offsets written.
pub fn memchrFindAll(needle: u8, haystack: []const u8, out_offsets: []usize): usize {
    let it = Memchr.new(needle, haystack);
    return it.collect_into(out_offsets);
}

/// Legacy `i64` wrapper for `memmem::find` (`-1` when not found).
pub fn memmemFind(haystack: []const u8, needle: []const u8): i64 {
    if (pos := find(haystack, needle)) {
        return pos as i64;
    }
    return -1;
}

/// Legacy `i64` wrapper for `memmem::rfind` (`-1` when not found).
pub fn memmemRfind(haystack: []const u8, needle: []const u8): i64 {
    if (pos := rfind(haystack, needle)) {
        return pos as i64;
    }
    return -1;
}

/// Legacy `i64` wrapper for `memchr` (`-1` when not found).
pub fn memchrI64(needle: u8, haystack: []const u8): i64 {
    if (pos := memchr(needle, haystack)) {
        return pos as i64;
    }
    return -1;
}
