// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// Top-level `memchr`/`memchr2`/`memchr3`/`memrchr`/`memrchr2`/`memrchr3` functions
// and `Memchr`/`Memchr2`/`Memchr3` double-ended iterators, mirrored from `src/memchr.rs`.

import { GenericIter } from "./arch_generic_memchr.cp";
import {
    ifunc_count_range,
    ifunc_memchr2_range,
    ifunc_memchr3_range,
    ifunc_memchr_range,
    ifunc_memrchr2_range,
    ifunc_memrchr3_range,
    ifunc_memrchr_range,
} from "./arch_simd_memchr.cp";

const FEATURE_STD: bool = true;

// ============================================================================
// Raw Range Dispatchers (mirrors `memchr_raw`, `memrchr_raw`, etc.)
// ============================================================================

/// Internal range-based forward search for 1 byte (`memchr_raw`).
pub fn memchr_raw(n1: u8, haystack: []const u8, start: usize, end: usize): usize? {
    return ifunc_memchr_range(n1, haystack, start, end);
}

/// Internal range-based reverse search for 1 byte (`memrchr_raw`).
pub fn memrchr_raw(n1: u8, haystack: []const u8, start: usize, end: usize): usize? {
    return ifunc_memrchr_range(n1, haystack, start, end);
}

/// Internal range-based forward search for 2 bytes (`memchr2_raw`).
pub fn memchr2_raw(n1: u8, n2: u8, haystack: []const u8, start: usize, end: usize): usize? {
    return ifunc_memchr2_range(n1, n2, haystack, start, end);
}

/// Internal range-based reverse search for 2 bytes (`memrchr2_raw`).
pub fn memrchr2_raw(n1: u8, n2: u8, haystack: []const u8, start: usize, end: usize): usize? {
    return ifunc_memrchr2_range(n1, n2, haystack, start, end);
}

/// Internal range-based forward search for 3 bytes (`memchr3_raw`).
pub fn memchr3_raw(
    n1: u8,
    n2: u8,
    n3: u8,
    haystack: []const u8,
    start: usize,
    end: usize,
): usize? {
    return ifunc_memchr3_range(n1, n2, n3, haystack, start, end);
}

/// Internal range-based reverse search for 3 bytes (`memrchr3_raw`).
pub fn memrchr3_raw(
    n1: u8,
    n2: u8,
    n3: u8,
    haystack: []const u8,
    start: usize,
    end: usize,
): usize? {
    return ifunc_memrchr3_range(n1, n2, n3, haystack, start, end);
}

/// Internal range-based count for 1 byte (`count_raw`).
pub fn count_raw(n1: u8, haystack: []const u8, start: usize, end: usize): usize {
    return ifunc_count_range(n1, haystack, start, end);
}

// ============================================================================
// Top-Level Official Rust `memchr` Free Functions
// ============================================================================

/// Search for the first occurrence of a byte in a slice.
///
/// Returns the index corresponding to the first occurrence of `needle` in
/// `haystack`, or `null` if one is not found. If an index is returned, it is
/// guaranteed to be strictly less than `haystack.len`.
///
/// Mirrors Rust `memchr::memchr`.
pub fn memchr(needle: u8, haystack: []const u8): usize? {
    return memchr_raw(needle, haystack, 0, haystack.len);
}

/// Search for the last occurrence of a byte in a slice.
///
/// Returns the index corresponding to the last occurrence of `needle` in
/// `haystack`, or `null` if one is not found. If an index is returned, it is
/// guaranteed to be strictly less than `haystack.len`.
///
/// Mirrors Rust `memchr::memrchr`.
pub fn memrchr(needle: u8, haystack: []const u8): usize? {
    return memrchr_raw(needle, haystack, 0, haystack.len);
}

/// Search for the first occurrence of two possible bytes in a haystack.
///
/// Returns the index corresponding to the first occurrence of either `needle1`
/// or `needle2` in `haystack`, or `null` if neither is found.
///
/// Mirrors Rust `memchr::memchr2`.
pub fn memchr2(needle1: u8, needle2: u8, haystack: []const u8): usize? {
    return memchr2_raw(needle1, needle2, haystack, 0, haystack.len);
}

/// Search for the last occurrence of two possible bytes in a haystack.
///
/// Returns the index corresponding to the last occurrence of either `needle1`
/// or `needle2` in `haystack`, or `null` if neither is found.
///
/// Mirrors Rust `memchr::memrchr2`.
pub fn memrchr2(needle1: u8, needle2: u8, haystack: []const u8): usize? {
    return memrchr2_raw(needle1, needle2, haystack, 0, haystack.len);
}

/// Search for the first occurrence of three possible bytes in a haystack.
///
/// Returns the index corresponding to the first occurrence of `needle1`,
/// `needle2`, or `needle3` in `haystack`, or `null` if none is found.
///
/// Mirrors Rust `memchr::memchr3`.
pub fn memchr3(needle1: u8, needle2: u8, needle3: u8, haystack: []const u8): usize? {
    return memchr3_raw(needle1, needle2, needle3, haystack, 0, haystack.len);
}

/// Search for the last occurrence of three possible bytes in a haystack.
///
/// Returns the index corresponding to the last occurrence of `needle1`,
/// `needle2`, or `needle3` in `haystack`, or `null` if none is found.
///
/// Mirrors Rust `memchr::memrchr3`.
pub fn memrchr3(needle1: u8, needle2: u8, needle3: u8, haystack: []const u8): usize? {
    return memrchr3_raw(needle1, needle2, needle3, haystack, 0, haystack.len);
}

// ============================================================================
// Iterator Constructors (`memchr_iter`, `memrchr_iter`, etc.)
// ============================================================================

/// Returns a double-ended iterator over all occurrences of `needle` in `haystack`.
///
/// Mirrors Rust `memchr::memchr_iter`.
pub fn memchr_iter(needle: u8, haystack: []const u8): Memchr {
    return Memchr.new(needle, haystack);
}

/// Returns a reverse iterator over all occurrences of `needle` in `haystack`.
///
/// Mirrors Rust `memchr::memrchr_iter`.
pub fn memrchr_iter(needle: u8, haystack: []const u8): MemchrRev {
    return Memchr.new(needle, haystack).rev();
}

/// Returns a double-ended iterator over all occurrences of `needle1` or `needle2`.
///
/// Mirrors Rust `memchr::memchr2_iter`.
pub fn memchr2_iter(needle1: u8, needle2: u8, haystack: []const u8): Memchr2 {
    return Memchr2.new(needle1, needle2, haystack);
}

/// Returns a reverse iterator over all occurrences of `needle1` or `needle2`.
///
/// Mirrors Rust `memchr::memrchr2_iter`.
pub fn memrchr2_iter(needle1: u8, needle2: u8, haystack: []const u8): Memchr2Rev {
    return Memchr2.new(needle1, needle2, haystack).rev();
}

/// Returns a double-ended iterator over all occurrences of `needle1`, `needle2`, or `needle3`.
///
/// Mirrors Rust `memchr::memchr3_iter`.
pub fn memchr3_iter(needle1: u8, needle2: u8, needle3: u8, haystack: []const u8): Memchr3 {
    return Memchr3.new(needle1, needle2, needle3, haystack);
}

/// Returns a reverse iterator over all occurrences of `needle1`, `needle2`, or `needle3`.
///
/// Mirrors Rust `memchr::memrchr3_iter`.
pub fn memrchr3_iter(needle1: u8, needle2: u8, needle3: u8, haystack: []const u8): Memchr3Rev {
    return Memchr3.new(needle1, needle2, needle3, haystack).rev();
}

// ============================================================================
// `Memchr` & `MemchrRev` (1-byte DoubleEndedIterator + FusedIterator)
// ============================================================================

/// An iterator over all occurrences of a single byte in a haystack.
///
/// Supports both forward (`next`) and reverse (`next_back`) iteration, fused
/// exhaustion semantics, and SIMD-accelerated `count()`.
///
/// Mirrors Rust `memchr::Memchr`.
@[Copy, Clone, Debug]
pub struct Memchr {
    /// Target byte.
    needle1: u8,
    /// Underlying double-ended slice cursor.
    it: GenericIter,

    /// Returns an iterator over all occurrences of `n1` in `haystack`.
    pub static fn new(n1: u8, haystack: []const u8): Memchr {
        return Memchr {
            needle1: n1,
            it: GenericIter.new(haystack),
        };
    }

    /// Advances forward and returns the next byte offset of `needle1`, or `null`.
    pub fn next(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := memchr_raw(_.needle1, _.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_front_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }

    /// Advances from the back and returns the last remaining byte offset of `needle1`, or `null`.
    pub fn next_back(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := memrchr_raw(_.needle1, _.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_back_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }

    /// Consumes the iterator and returns the total number of remaining matches
    /// using SIMD-accelerated popcount counting.
    pub fn count(*_): usize {
        if (_.it.is_empty()) {
            return 0;
        }
        const total = count_raw(_.needle1, _.it.haystack, _.it.cur, _.it.end);
        _.it.exhaust();
        return total;
    }

    /// Consumes the iterator and returns the last matching byte offset, if any.
    pub fn last(*_): usize? {
        return _.next_back();
    }

    /// Returns the `n`-th remaining matching byte offset (0-indexed), advancing past it.
    pub fn nth(*_, n: usize): usize? {
        let skipped: usize = 0;
        while (skipped < n) : (skipped += 1) {
            if (_ := _.next()) {
            } else {
                return null;
            }
        }
        return _.next();
    }

    /// Returns the upper bound of remaining matches (`size_hint().1`).
    pub fn size_hint_upper(): usize {
        return _.it.size_hint_upper();
    }

    /// Returns the remaining unsearched slice.
    pub fn remaining_slice(): []const u8 {
        return _.it.remaining_slice();
    }

    /// Converts this iterator into a reversed iterator (`Rev<Memchr>`).
    pub fn rev(): MemchrRev {
        return MemchrRev {
            inner: Memchr {
                needle1: _.needle1,
                it: _.it,
            },
        };
    }

    /// Collects all remaining match offsets into `out`, returning the number written.
    pub fn collect_into(*_, out: []usize): usize {
        let written: usize = 0;
        while (written < out.len) {
            if (pos := _.next()) {
                out[written] = pos;
                written += 1;
            } else {
                break;
            }
        }
        return written;
    }
}

/// Reversed adapter around `Memchr` (mirrors `core::iter::Rev<Memchr<'h>>`).
@[Copy, Clone, Debug]
pub struct MemchrRev {
    /// Underlying double-ended `Memchr` iterator.
    inner: Memchr,

    /// Advances from the back of the haystack toward the front.
    pub fn next(*_): usize? {
        return _.inner.next_back();
    }

    /// Advances from the front of the haystack toward the back.
    pub fn next_back(*_): usize? {
        return _.inner.next();
    }

    /// Consumes the iterator and returns the total remaining match count.
    pub fn count(*_): usize {
        return _.inner.count();
    }

    /// Returns the upper bound of remaining matches.
    pub fn size_hint_upper(): usize {
        return _.inner.size_hint_upper();
    }

    /// Collects all remaining match offsets (in reverse order) into `out`.
    pub fn collect_into(*_, out: []usize): usize {
        let written: usize = 0;
        while (written < out.len) {
            if (pos := _.next()) {
                out[written] = pos;
                written += 1;
            } else {
                break;
            }
        }
        return written;
    }
}

// ============================================================================
// `Memchr2` & `Memchr2Rev` (2-byte DoubleEndedIterator + FusedIterator)
// ============================================================================

/// An iterator over all occurrences of two possible bytes in a haystack.
///
/// Mirrors Rust `memchr::Memchr2`.
@[Copy, Clone, Debug]
pub struct Memchr2 {
    needle1: u8,
    needle2: u8,
    it: GenericIter,

    /// Returns an iterator over all occurrences of `n1` or `n2` in `haystack`.
    pub static fn new(n1: u8, n2: u8, haystack: []const u8): Memchr2 {
        return Memchr2 {
            needle1: n1,
            needle2: n2,
            it: GenericIter.new(haystack),
        };
    }

    /// Advances forward and returns the next matching byte offset, or `null`.
    pub fn next(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := memchr2_raw(_.needle1, _.needle2, _.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_front_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }

    /// Advances backward and returns the last remaining matching byte offset, or `null`.
    pub fn next_back(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := memrchr2_raw(_.needle1, _.needle2, _.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_back_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }

    /// Consumes the iterator and counts all remaining matches.
    pub fn count(*_): usize {
        let hits: usize = 0;
        while (true) {
            if (_ := _.next()) {
                hits += 1;
            } else {
                break;
            }
        }
        return hits;
    }

    /// Returns the last remaining match offset, if any.
    pub fn last(*_): usize? {
        return _.next_back();
    }

    /// Returns the upper bound of remaining matches.
    pub fn size_hint_upper(): usize {
        return _.it.size_hint_upper();
    }

    /// Converts this iterator into a reversed iterator (`Rev<Memchr2>`).
    pub fn rev(): Memchr2Rev {
        return Memchr2Rev {
            inner: Memchr2 {
                needle1: _.needle1,
                needle2: _.needle2,
                it: _.it,
            },
        };
    }
}

/// Reversed adapter around `Memchr2` (mirrors `core::iter::Rev<Memchr2<'h>>`).
@[Copy, Clone, Debug]
pub struct Memchr2Rev {
    inner: Memchr2,

    /// Advances from the back of the haystack toward the front.
    pub fn next(*_): usize? {
        return _.inner.next_back();
    }

    /// Advances from the front of the haystack toward the back.
    pub fn next_back(*_): usize? {
        return _.inner.next();
    }

    /// Counts remaining matches.
    pub fn count(*_): usize {
        return _.inner.count();
    }
}

// ============================================================================
// `Memchr3` & `Memchr3Rev` (3-byte DoubleEndedIterator + FusedIterator)
// ============================================================================

/// An iterator over all occurrences of three possible bytes in a haystack.
///
/// Mirrors Rust `memchr::Memchr3`.
@[Copy, Clone, Debug]
pub struct Memchr3 {
    needle1: u8,
    needle2: u8,
    needle3: u8,
    it: GenericIter,

    /// Returns an iterator over all occurrences of `n1`, `n2`, or `n3` in `haystack`.
    pub static fn new(n1: u8, n2: u8, n3: u8, haystack: []const u8): Memchr3 {
        return Memchr3 {
            needle1: n1,
            needle2: n2,
            needle3: n3,
            it: GenericIter.new(haystack),
        };
    }

    /// Advances forward and returns the next matching byte offset, or `null`.
    pub fn next(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := memchr3_raw(_.needle1, _.needle2, _.needle3, _.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_front_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }

    /// Advances backward and returns the last remaining matching byte offset, or `null`.
    pub fn next_back(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := memrchr3_raw(_.needle1, _.needle2, _.needle3, _.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_back_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }

    /// Consumes the iterator and counts all remaining matches.
    pub fn count(*_): usize {
        let hits: usize = 0;
        while (true) {
            if (_ := _.next()) {
                hits += 1;
            } else {
                break;
            }
        }
        return hits;
    }

    /// Returns the last remaining match offset, if any.
    pub fn last(*_): usize? {
        return _.next_back();
    }

    /// Returns the upper bound of remaining matches.
    pub fn size_hint_upper(): usize {
        return _.it.size_hint_upper();
    }

    /// Converts this iterator into a reversed iterator (`Rev<Memchr3>`).
    pub fn rev(): Memchr3Rev {
        return Memchr3Rev {
            inner: Memchr3 {
                needle1: _.needle1,
                needle2: _.needle2,
                needle3: _.needle3,
                it: _.it,
            },
        };
    }
}

/// Reversed adapter around `Memchr3` (mirrors `core::iter::Rev<Memchr3<'h>>`).
@[Copy, Clone, Debug]
pub struct Memchr3Rev {
    inner: Memchr3,

    /// Advances from the back of the haystack toward the front.
    pub fn next(*_): usize? {
        return _.inner.next_back();
    }

    /// Advances from the front of the haystack toward the back.
    pub fn next_back(*_): usize? {
        return _.inner.next();
    }

    /// Counts remaining matches.
    pub fn count(*_): usize {
        return _.inner.count();
    }
}

/// Feature check helper confirming `std` runtime dispatch is active.
@cfg(FEATURE_STD)
pub fn memchr_uses_std_dispatch(): bool {
    return true;
}
