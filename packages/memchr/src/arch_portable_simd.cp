// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// AArch64 NEON and WASM32 SIMD128 `One`/`Two`/`Three` byte searchers + iterators,
// plus migrated `macro_rules! defraw!` compile-time dispatchers
// (from `src/arch/aarch64/neon/memchr.rs`, `src/arch/aarch64/memchr.rs`,
// `src/arch/wasm32/simd128/memchr.rs`, and `src/arch/wasm32/memchr.rs`).

import { memchr_debug } from "./ext.cp";
import {
    MoveMask,
    Neon128Vec,
    NeonMoveMask,
    SensibleMoveMask,
    Simd128Vec,
    Vector,
} from "./vector.cp";
import {
    GenericIter,
    One,
    Three,
    Two,
    count_byte_by_byte_one,
    fwd_byte_by_byte_one,
    fwd_byte_by_byte_three,
    fwd_byte_by_byte_two,
    rev_byte_by_byte_one,
    rev_byte_by_byte_three,
    rev_byte_by_byte_two,
} from "./arch_generic_memchr.cp";

const FEATURE_NEON: bool = true;
const FEATURE_WASM_SIMD128: bool = true;

// ============================================================================
// AArch64 NEON `NeonOne`, `NeonTwo`, `NeonThree` + Iterators
// (mirrored from `src/arch/aarch64/neon/memchr.rs`)
// ============================================================================

/// AArch64 NEON 128-bit single-byte searcher using `Neon128Vec` and `NeonMoveMask`.
///
/// Mirrors Rust `memchr::arch::aarch64::neon::memchr::One`.
@cfg(FEATURE_NEON)
@[Copy, Clone, Debug]
pub struct NeonOne {
    s1: u8,
    v1: Neon128Vec,

    /// Bytes processed per 4x-unrolled NEON loop iteration (`4 * 16 = 64`).
    pub const LOOP_SIZE: usize = 4 * Neon128Vec.BYTES;

    /// Returns `true` if NEON SIMD is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new NEON single-byte searcher if available.
    pub static fn new(needle: u8): NeonOne? {
        if (!NeonOne.is_available()) {
            return null;
        }
        return NeonOne.new_unchecked(needle);
    }

    /// Creates a new NEON single-byte searcher without checking availability.
    pub static fn new_unchecked(needle: u8): NeonOne {
        return NeonOne {
            s1: needle,
            v1: Neon128Vec.splat(needle),
        };
    }

    /// Returns the target byte.
    pub fn needle1(): u8 {
        return _.s1;
    }

    /// Searches a 16-byte chunk forward using `NeonMoveMask`.
    pub fn search_chunk_fwd(haystack: []const u8, offset: usize): usize? {
        const chunk = Neon128Vec.load_unaligned(haystack, offset);
        const mask = _.v1.cmpeq(chunk).movemask();
        if (mask.has_non_zero()) {
            return offset + mask.first_offset();
        }
        return null;
    }

    /// Searches a 16-byte chunk backward using `NeonMoveMask`.
    pub fn search_chunk_rev(haystack: []const u8, offset: usize): usize? {
        const chunk = Neon128Vec.load_unaligned(haystack, offset);
        const mask = _.v1.cmpeq(chunk).movemask();
        if (mask.has_non_zero()) {
            return offset + mask.last_offset();
        }
        return null;
    }

    /// Returns the first occurrence of `s1` in `haystack`.
    pub fn find(haystack: []const u8): usize? {
        return _.find_range(haystack, 0, haystack.len);
    }

    /// Returns the last occurrence of `s1` in `haystack`.
    pub fn rfind(haystack: []const u8): usize? {
        return _.rfind_range(haystack, 0, haystack.len);
    }

    /// Counts all occurrences of `s1` in `haystack`.
    pub fn count(haystack: []const u8): usize {
        return _.count_range(haystack, 0, haystack.len);
    }

    /// Forward 4x-unrolled 16-byte NEON search over `haystack[start..end]`.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Neon128Vec.BYTES) {
            return fwd_byte_by_byte_one(haystack, start, end, _.s1);
        }
        if (hit := _.search_chunk_fwd(haystack, start)) {
            return hit;
        }
        let cur = start + Neon128Vec.BYTES;
        if (len >= NeonOne.LOOP_SIZE) {
            const loop_end = end - NeonOne.LOOP_SIZE;
            while (cur <= loop_end) {
                const a = Neon128Vec.load_aligned(haystack, cur);
                const b = Neon128Vec.load_aligned(haystack, cur + 16);
                const c = Neon128Vec.load_aligned(haystack, cur + 32);
                const d = Neon128Vec.load_aligned(haystack, cur + 48);
                const eqa = _.v1.cmpeq(a);
                const eqb = _.v1.cmpeq(b);
                const eqc = _.v1.cmpeq(c);
                const eqd = _.v1.cmpeq(d);
                if (eqa.or(eqb).or(eqc.or(eqd)).movemask_will_have_non_zero()) {
                    const ma = eqa.movemask();
                    if (ma.has_non_zero()) {
                        return cur + ma.first_offset();
                    }
                    const mb = eqb.movemask();
                    if (mb.has_non_zero()) {
                        return cur + 16 + mb.first_offset();
                    }
                    const mc = eqc.movemask();
                    if (mc.has_non_zero()) {
                        return cur + 32 + mc.first_offset();
                    }
                    const md = eqd.movemask();
                    return cur + 48 + md.first_offset();
                }
                cur += NeonOne.LOOP_SIZE;
            }
        }
        while (cur + Neon128Vec.BYTES <= end) {
            if (hit := _.search_chunk_fwd(haystack, cur)) {
                return hit;
            }
            cur += Neon128Vec.BYTES;
        }
        if (cur < end) {
            return _.search_chunk_fwd(haystack, end - Neon128Vec.BYTES);
        }
        return null;
    }

    /// Reverse 4x-unrolled 16-byte NEON search over `haystack[start..end]`.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Neon128Vec.BYTES) {
            return rev_byte_by_byte_one(haystack, start, end, _.s1);
        }
        if (hit := _.search_chunk_rev(haystack, end - Neon128Vec.BYTES)) {
            return hit;
        }
        let cur = end - Neon128Vec.BYTES;
        if (len >= NeonOne.LOOP_SIZE) {
            const loop_start = start + NeonOne.LOOP_SIZE;
            while (cur >= loop_start) {
                cur -= NeonOne.LOOP_SIZE;
                const a = Neon128Vec.load_aligned(haystack, cur);
                const b = Neon128Vec.load_aligned(haystack, cur + 16);
                const c = Neon128Vec.load_aligned(haystack, cur + 32);
                const d = Neon128Vec.load_aligned(haystack, cur + 48);
                const eqa = _.v1.cmpeq(a);
                const eqb = _.v1.cmpeq(b);
                const eqc = _.v1.cmpeq(c);
                const eqd = _.v1.cmpeq(d);
                if (eqa.or(eqb).or(eqc.or(eqd)).movemask_will_have_non_zero()) {
                    const md = eqd.movemask();
                    if (md.has_non_zero()) {
                        return cur + 48 + md.last_offset();
                    }
                    const mc = eqc.movemask();
                    if (mc.has_non_zero()) {
                        return cur + 32 + mc.last_offset();
                    }
                    const mb = eqb.movemask();
                    if (mb.has_non_zero()) {
                        return cur + 16 + mb.last_offset();
                    }
                    const ma = eqa.movemask();
                    return cur + ma.last_offset();
                }
            }
        }
        while (cur >= start + Neon128Vec.BYTES) {
            cur -= Neon128Vec.BYTES;
            if (hit := _.search_chunk_rev(haystack, cur)) {
                return hit;
            }
        }
        if (cur > start) {
            return _.search_chunk_rev(haystack, start);
        }
        return null;
    }

    /// Vectorized NEON count over `haystack[start..end]`.
    pub fn count_range(haystack: []const u8, start: usize, end: usize): usize {
        if (start >= end) {
            return 0;
        }
        let cur = start;
        let total: usize = 0;
        while (cur + NeonOne.LOOP_SIZE <= end) {
            const a = _.v1.cmpeq(Neon128Vec.load_aligned(haystack, cur)).movemask();
            const b = _.v1.cmpeq(Neon128Vec.load_aligned(haystack, cur + 16)).movemask();
            const c = _.v1.cmpeq(Neon128Vec.load_aligned(haystack, cur + 32)).movemask();
            const d = _.v1.cmpeq(Neon128Vec.load_aligned(haystack, cur + 48)).movemask();
            total += a.count_ones() + b.count_ones() + c.count_ones() + d.count_ones();
            cur += NeonOne.LOOP_SIZE;
        }
        while (cur + Neon128Vec.BYTES <= end) {
            const m = _.v1.cmpeq(Neon128Vec.load_unaligned(haystack, cur)).movemask();
            total += m.count_ones();
            cur += Neon128Vec.BYTES;
        }
        return total + count_byte_by_byte_one(haystack, cur, end, _.s1);
    }

    /// Returns a double-ended iterator over all occurrences of `s1`.
    pub fn iter(haystack: []const u8): NeonOneIter {
        return NeonOneIter {
            searcher: NeonOne { s1: _.s1, v1: _.v1 },
            it: GenericIter.new(haystack),
        };
    }
}

/// Double-ended iterator for `NeonOne`.
@cfg(FEATURE_NEON)
@[Copy, Clone, Debug]
pub struct NeonOneIter {
    searcher: NeonOne,
    it: GenericIter,

    /// Advances forward to the next match.
    pub fn next(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := _.searcher.find_range(_.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_front_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }

    /// Advances backward to the previous match.
    pub fn next_back(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := _.searcher.rfind_range(_.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_back_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }

    /// Counts remaining matches.
    pub fn count(*_): usize {
        const c = _.searcher.count_range(_.it.haystack, _.it.cur, _.it.end);
        _.it.exhaust();
        return c;
    }
}

/// AArch64 NEON 128-bit two-byte searcher.
///
/// Mirrors Rust `memchr::arch::aarch64::neon::memchr::Two`.
@cfg(FEATURE_NEON)
@[Copy, Clone, Debug]
pub struct NeonTwo {
    s1: u8,
    s2: u8,
    v1: Neon128Vec,
    v2: Neon128Vec,

    /// Bytes processed per main loop iteration (`2 * 16 = 32`).
    pub const LOOP_SIZE: usize = 2 * Neon128Vec.BYTES;

    /// Returns `true` if NEON SIMD is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new NEON two-byte searcher if available.
    pub static fn new(needle1: u8, needle2: u8): NeonTwo? {
        if (!NeonTwo.is_available()) {
            return null;
        }
        return NeonTwo.new_unchecked(needle1, needle2);
    }

    /// Creates a new NEON two-byte searcher without checking availability.
    pub static fn new_unchecked(needle1: u8, needle2: u8): NeonTwo {
        return NeonTwo {
            s1: needle1,
            s2: needle2,
            v1: Neon128Vec.splat(needle1),
            v2: Neon128Vec.splat(needle2),
        };
    }

    /// Searches a 16-byte chunk forward for `s1` or `s2`.
    pub fn search_chunk_fwd(haystack: []const u8, offset: usize): usize? {
        const chunk = Neon128Vec.load_unaligned(haystack, offset);
        const mask = _.v1.cmpeq(chunk).or(_.v2.cmpeq(chunk)).movemask();
        if (mask.has_non_zero()) {
            return offset + mask.first_offset();
        }
        return null;
    }

    /// Searches a 16-byte chunk backward for `s1` or `s2`.
    pub fn search_chunk_rev(haystack: []const u8, offset: usize): usize? {
        const chunk = Neon128Vec.load_unaligned(haystack, offset);
        const mask = _.v1.cmpeq(chunk).or(_.v2.cmpeq(chunk)).movemask();
        if (mask.has_non_zero()) {
            return offset + mask.last_offset();
        }
        return null;
    }

    /// Returns the first occurrence of `s1` or `s2` in `haystack`.
    pub fn find(haystack: []const u8): usize? {
        return _.find_range(haystack, 0, haystack.len);
    }

    /// Returns the last occurrence of `s1` or `s2` in `haystack`.
    pub fn rfind(haystack: []const u8): usize? {
        return _.rfind_range(haystack, 0, haystack.len);
    }

    /// Forward NEON search over `haystack[start..end]`.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Neon128Vec.BYTES) {
            return fwd_byte_by_byte_two(haystack, start, end, _.s1, _.s2);
        }
        if (hit := _.search_chunk_fwd(haystack, start)) {
            return hit;
        }
        let cur = start + Neon128Vec.BYTES;
        if (len >= NeonTwo.LOOP_SIZE) {
            const loop_end = end - NeonTwo.LOOP_SIZE;
            while (cur <= loop_end) {
                const a = Neon128Vec.load_aligned(haystack, cur);
                const b = Neon128Vec.load_aligned(haystack, cur + 16);
                const eqa = _.v1.cmpeq(a).or(_.v2.cmpeq(a));
                const eqb = _.v1.cmpeq(b).or(_.v2.cmpeq(b));
                if (eqa.or(eqb).movemask_will_have_non_zero()) {
                    const ma = eqa.movemask();
                    if (ma.has_non_zero()) {
                        return cur + ma.first_offset();
                    }
                    const mb = eqb.movemask();
                    return cur + 16 + mb.first_offset();
                }
                cur += NeonTwo.LOOP_SIZE;
            }
        }
        while (cur + Neon128Vec.BYTES <= end) {
            if (hit := _.search_chunk_fwd(haystack, cur)) {
                return hit;
            }
            cur += Neon128Vec.BYTES;
        }
        if (cur < end) {
            return _.search_chunk_fwd(haystack, end - Neon128Vec.BYTES);
        }
        return null;
    }

    /// Reverse NEON search over `haystack[start..end]`.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Neon128Vec.BYTES) {
            return rev_byte_by_byte_two(haystack, start, end, _.s1, _.s2);
        }
        if (hit := _.search_chunk_rev(haystack, end - Neon128Vec.BYTES)) {
            return hit;
        }
        let cur = end - Neon128Vec.BYTES;
        if (len >= NeonTwo.LOOP_SIZE) {
            const loop_start = start + NeonTwo.LOOP_SIZE;
            while (cur >= loop_start) {
                cur -= NeonTwo.LOOP_SIZE;
                const a = Neon128Vec.load_aligned(haystack, cur);
                const b = Neon128Vec.load_aligned(haystack, cur + 16);
                const eqa = _.v1.cmpeq(a).or(_.v2.cmpeq(a));
                const eqb = _.v1.cmpeq(b).or(_.v2.cmpeq(b));
                if (eqa.or(eqb).movemask_will_have_non_zero()) {
                    const mb = eqb.movemask();
                    if (mb.has_non_zero()) {
                        return cur + 16 + mb.last_offset();
                    }
                    const ma = eqa.movemask();
                    return cur + ma.last_offset();
                }
            }
        }
        while (cur >= start + Neon128Vec.BYTES) {
            cur -= Neon128Vec.BYTES;
            if (hit := _.search_chunk_rev(haystack, cur)) {
                return hit;
            }
        }
        if (cur > start) {
            return _.search_chunk_rev(haystack, start);
        }
        return null;
    }

    /// Returns a double-ended iterator over all occurrences of `s1` or `s2`.
    pub fn iter(haystack: []const u8): NeonTwoIter {
        return NeonTwoIter {
            searcher: NeonTwo { s1: _.s1, s2: _.s2, v1: _.v1, v2: _.v2 },
            it: GenericIter.new(haystack),
        };
    }
}

/// Double-ended iterator for `NeonTwo`.
@cfg(FEATURE_NEON)
@[Copy, Clone, Debug]
pub struct NeonTwoIter {
    searcher: NeonTwo,
    it: GenericIter,

    /// Advances forward to the next match.
    pub fn next(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := _.searcher.find_range(_.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_front_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }

    /// Advances backward to the previous match.
    pub fn next_back(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := _.searcher.rfind_range(_.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_back_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }
}

/// AArch64 NEON 128-bit three-byte searcher.
///
/// Mirrors Rust `memchr::arch::aarch64::neon::memchr::Three`.
@cfg(FEATURE_NEON)
@[Copy, Clone, Debug]
pub struct NeonThree {
    s1: u8,
    s2: u8,
    s3: u8,
    v1: Neon128Vec,
    v2: Neon128Vec,
    v3: Neon128Vec,

    /// Bytes processed per main loop iteration (`2 * 16 = 32`).
    pub const LOOP_SIZE: usize = 2 * Neon128Vec.BYTES;

    /// Returns `true` if NEON SIMD is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new NEON three-byte searcher if available.
    pub static fn new(needle1: u8, needle2: u8, needle3: u8): NeonThree? {
        if (!NeonThree.is_available()) {
            return null;
        }
        return NeonThree.new_unchecked(needle1, needle2, needle3);
    }

    /// Creates a new NEON three-byte searcher without checking availability.
    pub static fn new_unchecked(needle1: u8, needle2: u8, needle3: u8): NeonThree {
        return NeonThree {
            s1: needle1,
            s2: needle2,
            s3: needle3,
            v1: Neon128Vec.splat(needle1),
            v2: Neon128Vec.splat(needle2),
            v3: Neon128Vec.splat(needle3),
        };
    }

    /// Searches a 16-byte chunk forward for `s1`, `s2`, or `s3`.
    pub fn search_chunk_fwd(haystack: []const u8, offset: usize): usize? {
        const chunk = Neon128Vec.load_unaligned(haystack, offset);
        const mask = _.v1.cmpeq(chunk).or(_.v2.cmpeq(chunk)).or(_.v3.cmpeq(chunk)).movemask();
        if (mask.has_non_zero()) {
            return offset + mask.first_offset();
        }
        return null;
    }

    /// Searches a 16-byte chunk backward for `s1`, `s2`, or `s3`.
    pub fn search_chunk_rev(haystack: []const u8, offset: usize): usize? {
        const chunk = Neon128Vec.load_unaligned(haystack, offset);
        const mask = _.v1.cmpeq(chunk).or(_.v2.cmpeq(chunk)).or(_.v3.cmpeq(chunk)).movemask();
        if (mask.has_non_zero()) {
            return offset + mask.last_offset();
        }
        return null;
    }

    /// Returns the first occurrence of `s1`, `s2`, or `s3` in `haystack`.
    pub fn find(haystack: []const u8): usize? {
        return _.find_range(haystack, 0, haystack.len);
    }

    /// Returns the last occurrence of `s1`, `s2`, or `s3` in `haystack`.
    pub fn rfind(haystack: []const u8): usize? {
        return _.rfind_range(haystack, 0, haystack.len);
    }

    /// Forward NEON search over `haystack[start..end]`.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Neon128Vec.BYTES) {
            return fwd_byte_by_byte_three(haystack, start, end, _.s1, _.s2, _.s3);
        }
        if (hit := _.search_chunk_fwd(haystack, start)) {
            return hit;
        }
        let cur = start + Neon128Vec.BYTES;
        if (len >= NeonThree.LOOP_SIZE) {
            const loop_end = end - NeonThree.LOOP_SIZE;
            while (cur <= loop_end) {
                const a = Neon128Vec.load_aligned(haystack, cur);
                const b = Neon128Vec.load_aligned(haystack, cur + 16);
                const eqa = _.v1.cmpeq(a).or(_.v2.cmpeq(a)).or(_.v3.cmpeq(a));
                const eqb = _.v1.cmpeq(b).or(_.v2.cmpeq(b)).or(_.v3.cmpeq(b));
                if (eqa.or(eqb).movemask_will_have_non_zero()) {
                    const ma = eqa.movemask();
                    if (ma.has_non_zero()) {
                        return cur + ma.first_offset();
                    }
                    const mb = eqb.movemask();
                    return cur + 16 + mb.first_offset();
                }
                cur += NeonThree.LOOP_SIZE;
            }
        }
        while (cur + Neon128Vec.BYTES <= end) {
            if (hit := _.search_chunk_fwd(haystack, cur)) {
                return hit;
            }
            cur += Neon128Vec.BYTES;
        }
        if (cur < end) {
            return _.search_chunk_fwd(haystack, end - Neon128Vec.BYTES);
        }
        return null;
    }

    /// Reverse NEON search over `haystack[start..end]`.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Neon128Vec.BYTES) {
            return rev_byte_by_byte_three(haystack, start, end, _.s1, _.s2, _.s3);
        }
        if (hit := _.search_chunk_rev(haystack, end - Neon128Vec.BYTES)) {
            return hit;
        }
        let cur = end - Neon128Vec.BYTES;
        if (len >= NeonThree.LOOP_SIZE) {
            const loop_start = start + NeonThree.LOOP_SIZE;
            while (cur >= loop_start) {
                cur -= NeonThree.LOOP_SIZE;
                const a = Neon128Vec.load_aligned(haystack, cur);
                const b = Neon128Vec.load_aligned(haystack, cur + 16);
                const eqa = _.v1.cmpeq(a).or(_.v2.cmpeq(a)).or(_.v3.cmpeq(a));
                const eqb = _.v1.cmpeq(b).or(_.v2.cmpeq(b)).or(_.v3.cmpeq(b));
                if (eqa.or(eqb).movemask_will_have_non_zero()) {
                    const mb = eqb.movemask();
                    if (mb.has_non_zero()) {
                        return cur + 16 + mb.last_offset();
                    }
                    const ma = eqa.movemask();
                    return cur + ma.last_offset();
                }
            }
        }
        while (cur >= start + Neon128Vec.BYTES) {
            cur -= Neon128Vec.BYTES;
            if (hit := _.search_chunk_rev(haystack, cur)) {
                return hit;
            }
        }
        if (cur > start) {
            return _.search_chunk_rev(haystack, start);
        }
        return null;
    }

    /// Returns a double-ended iterator over all occurrences of `s1`, `s2`, or `s3`.
    pub fn iter(haystack: []const u8): NeonThreeIter {
        return NeonThreeIter {
            searcher: NeonThree {
                s1: _.s1,
                s2: _.s2,
                s3: _.s3,
                v1: _.v1,
                v2: _.v2,
                v3: _.v3,
            },
            it: GenericIter.new(haystack),
        };
    }
}

/// Double-ended iterator for `NeonThree`.
@cfg(FEATURE_NEON)
@[Copy, Clone, Debug]
pub struct NeonThreeIter {
    searcher: NeonThree,
    it: GenericIter,

    /// Advances forward to the next match.
    pub fn next(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := _.searcher.find_range(_.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_front_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }

    /// Advances backward to the previous match.
    pub fn next_back(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := _.searcher.rfind_range(_.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_back_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }
}

// ============================================================================
// WASM32 SIMD128 `WasmOne`, `WasmTwo`, `WasmThree` + Iterators
// (mirrored from `src/arch/wasm32/simd128/memchr.rs`)
// ============================================================================

/// WASM32 SIMD128 single-byte searcher using `Simd128Vec` and `SensibleMoveMask`.
///
/// Mirrors Rust `memchr::arch::wasm32::simd128::memchr::One`.
@cfg(FEATURE_WASM_SIMD128)
@[Copy, Clone, Debug]
pub struct WasmOne {
    s1: u8,
    v1: Simd128Vec,

    /// Bytes processed per 4x-unrolled loop iteration (`4 * 16 = 64`).
    pub const LOOP_SIZE: usize = 4 * Simd128Vec.BYTES;

    /// Returns `true` if WASM SIMD128 is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new WASM SIMD128 single-byte searcher if available.
    pub static fn new(needle: u8): WasmOne? {
        if (!WasmOne.is_available()) {
            return null;
        }
        return WasmOne.new_unchecked(needle);
    }

    /// Creates a new WASM SIMD128 single-byte searcher without checking availability.
    pub static fn new_unchecked(needle: u8): WasmOne {
        return WasmOne {
            s1: needle,
            v1: Simd128Vec.splat(needle),
        };
    }

    /// Returns the first occurrence of `s1` in `haystack`.
    pub fn find(haystack: []const u8): usize? {
        return _.find_range(haystack, 0, haystack.len);
    }

    /// Returns the last occurrence of `s1` in `haystack`.
    pub fn rfind(haystack: []const u8): usize? {
        return _.rfind_range(haystack, 0, haystack.len);
    }

    /// Counts all occurrences of `s1` in `haystack`.
    pub fn count(haystack: []const u8): usize {
        return _.count_range(haystack, 0, haystack.len);
    }

    /// Forward WASM SIMD128 search over `haystack[start..end]`.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd128Vec.BYTES) {
            return fwd_byte_by_byte_one(haystack, start, end, _.s1);
        }
        let cur = start;
        while (cur + Simd128Vec.BYTES <= end) {
            const m = _.v1.cmpeq(Simd128Vec.load_unaligned(haystack, cur)).movemask();
            if (m.has_non_zero()) {
                return cur + m.first_offset();
            }
            cur += Simd128Vec.BYTES;
        }
        if (cur < end) {
            const tail = end - Simd128Vec.BYTES;
            const m = _.v1.cmpeq(Simd128Vec.load_unaligned(haystack, tail)).movemask();
            if (m.has_non_zero()) {
                return tail + m.first_offset();
            }
        }
        return null;
    }

    /// Reverse WASM SIMD128 search over `haystack[start..end]`.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd128Vec.BYTES) {
            return rev_byte_by_byte_one(haystack, start, end, _.s1);
        }
        let cur = end;
        while (cur >= start + Simd128Vec.BYTES) {
            cur -= Simd128Vec.BYTES;
            const m = _.v1.cmpeq(Simd128Vec.load_unaligned(haystack, cur)).movemask();
            if (m.has_non_zero()) {
                return cur + m.last_offset();
            }
        }
        if (cur > start) {
            const m = _.v1.cmpeq(Simd128Vec.load_unaligned(haystack, start)).movemask();
            if (m.has_non_zero()) {
                return start + m.last_offset();
            }
        }
        return null;
    }

    /// Counts occurrences of `s1` in `haystack[start..end]`.
    pub fn count_range(haystack: []const u8, start: usize, end: usize): usize {
        if (start >= end) {
            return 0;
        }
        let cur = start;
        let total: usize = 0;
        while (cur + Simd128Vec.BYTES <= end) {
            const m = _.v1.cmpeq(Simd128Vec.load_unaligned(haystack, cur)).movemask();
            total += m.count_ones();
            cur += Simd128Vec.BYTES;
        }
        return total + count_byte_by_byte_one(haystack, cur, end, _.s1);
    }

    /// Returns a double-ended iterator over all occurrences of `s1`.
    pub fn iter(haystack: []const u8): WasmOneIter {
        return WasmOneIter {
            searcher: WasmOne { s1: _.s1, v1: _.v1 },
            it: GenericIter.new(haystack),
        };
    }
}

/// Double-ended iterator for `WasmOne`.
@cfg(FEATURE_WASM_SIMD128)
@[Copy, Clone, Debug]
pub struct WasmOneIter {
    searcher: WasmOne,
    it: GenericIter,

    /// Advances forward to the next match.
    pub fn next(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := _.searcher.find_range(_.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_front_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }

    /// Advances backward to the previous match.
    pub fn next_back(*_): usize? {
        if (_.it.is_empty()) {
            return null;
        }
        if (pos := _.searcher.rfind_range(_.it.haystack, _.it.cur, _.it.end)) {
            _.it.advance_back_to(pos);
            return pos;
        }
        _.it.exhaust();
        return null;
    }

    /// Counts remaining matches.
    pub fn count(*_): usize {
        const c = _.searcher.count_range(_.it.haystack, _.it.cur, _.it.end);
        _.it.exhaust();
        return c;
    }
}

/// WASM32 SIMD128 two-byte searcher.
///
/// Mirrors Rust `memchr::arch::wasm32::simd128::memchr::Two`.
@cfg(FEATURE_WASM_SIMD128)
@[Copy, Clone, Debug]
pub struct WasmTwo {
    s1: u8,
    s2: u8,
    v1: Simd128Vec,
    v2: Simd128Vec,

    /// Returns `true` if WASM SIMD128 is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new WASM SIMD128 two-byte searcher without checking availability.
    pub static fn new_unchecked(needle1: u8, needle2: u8): WasmTwo {
        return WasmTwo {
            s1: needle1,
            s2: needle2,
            v1: Simd128Vec.splat(needle1),
            v2: Simd128Vec.splat(needle2),
        };
    }

    /// Forward WASM SIMD128 two-byte search over `haystack[start..end]`.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        if (end - start < Simd128Vec.BYTES) {
            return fwd_byte_by_byte_two(haystack, start, end, _.s1, _.s2);
        }
        let cur = start;
        while (cur + Simd128Vec.BYTES <= end) {
            const c = Simd128Vec.load_unaligned(haystack, cur);
            const m = _.v1.cmpeq(c).or(_.v2.cmpeq(c)).movemask();
            if (m.has_non_zero()) {
                return cur + m.first_offset();
            }
            cur += Simd128Vec.BYTES;
        }
        if (cur < end) {
            const tail = end - Simd128Vec.BYTES;
            const c = Simd128Vec.load_unaligned(haystack, tail);
            const m = _.v1.cmpeq(c).or(_.v2.cmpeq(c)).movemask();
            if (m.has_non_zero()) {
                return tail + m.first_offset();
            }
        }
        return null;
    }

    /// Reverse WASM SIMD128 two-byte search over `haystack[start..end]`.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        if (end - start < Simd128Vec.BYTES) {
            return rev_byte_by_byte_two(haystack, start, end, _.s1, _.s2);
        }
        let cur = end;
        while (cur >= start + Simd128Vec.BYTES) {
            cur -= Simd128Vec.BYTES;
            const c = Simd128Vec.load_unaligned(haystack, cur);
            const m = _.v1.cmpeq(c).or(_.v2.cmpeq(c)).movemask();
            if (m.has_non_zero()) {
                return cur + m.last_offset();
            }
        }
        if (cur > start) {
            const c = Simd128Vec.load_unaligned(haystack, start);
            const m = _.v1.cmpeq(c).or(_.v2.cmpeq(c)).movemask();
            if (m.has_non_zero()) {
                return start + m.last_offset();
            }
        }
        return null;
    }

    /// Returns the first occurrence of `s1` or `s2` in `haystack`.
    pub fn find(haystack: []const u8): usize? {
        return _.find_range(haystack, 0, haystack.len);
    }

    /// Returns the last occurrence of `s1` or `s2` in `haystack`.
    pub fn rfind(haystack: []const u8): usize? {
        return _.rfind_range(haystack, 0, haystack.len);
    }
}

/// WASM32 SIMD128 three-byte searcher.
///
/// Mirrors Rust `memchr::arch::wasm32::simd128::memchr::Three`.
@cfg(FEATURE_WASM_SIMD128)
@[Copy, Clone, Debug]
pub struct WasmThree {
    s1: u8,
    s2: u8,
    s3: u8,
    v1: Simd128Vec,
    v2: Simd128Vec,
    v3: Simd128Vec,

    /// Returns `true` if WASM SIMD128 is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new WASM SIMD128 three-byte searcher without checking availability.
    pub static fn new_unchecked(needle1: u8, needle2: u8, needle3: u8): WasmThree {
        return WasmThree {
            s1: needle1,
            s2: needle2,
            s3: needle3,
            v1: Simd128Vec.splat(needle1),
            v2: Simd128Vec.splat(needle2),
            v3: Simd128Vec.splat(needle3),
        };
    }

    /// Forward WASM SIMD128 three-byte search over `haystack[start..end]`.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        if (end - start < Simd128Vec.BYTES) {
            return fwd_byte_by_byte_three(haystack, start, end, _.s1, _.s2, _.s3);
        }
        let cur = start;
        while (cur + Simd128Vec.BYTES <= end) {
            const c = Simd128Vec.load_unaligned(haystack, cur);
            const m = _.v1.cmpeq(c).or(_.v2.cmpeq(c)).or(_.v3.cmpeq(c)).movemask();
            if (m.has_non_zero()) {
                return cur + m.first_offset();
            }
            cur += Simd128Vec.BYTES;
        }
        if (cur < end) {
            const tail = end - Simd128Vec.BYTES;
            const c = Simd128Vec.load_unaligned(haystack, tail);
            const m = _.v1.cmpeq(c).or(_.v2.cmpeq(c)).or(_.v3.cmpeq(c)).movemask();
            if (m.has_non_zero()) {
                return tail + m.first_offset();
            }
        }
        return null;
    }

    /// Reverse WASM SIMD128 three-byte search over `haystack[start..end]`.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        if (end - start < Simd128Vec.BYTES) {
            return rev_byte_by_byte_three(haystack, start, end, _.s1, _.s2, _.s3);
        }
        let cur = end;
        while (cur >= start + Simd128Vec.BYTES) {
            cur -= Simd128Vec.BYTES;
            const c = Simd128Vec.load_unaligned(haystack, cur);
            const m = _.v1.cmpeq(c).or(_.v2.cmpeq(c)).or(_.v3.cmpeq(c)).movemask();
            if (m.has_non_zero()) {
                return cur + m.last_offset();
            }
        }
        if (cur > start) {
            const c = Simd128Vec.load_unaligned(haystack, start);
            const m = _.v1.cmpeq(c).or(_.v2.cmpeq(c)).or(_.v3.cmpeq(c)).movemask();
            if (m.has_non_zero()) {
                return start + m.last_offset();
            }
        }
        return null;
    }

    /// Returns the first occurrence of `s1`, `s2`, or `s3` in `haystack`.
    pub fn find(haystack: []const u8): usize? {
        return _.find_range(haystack, 0, haystack.len);
    }

    /// Returns the last occurrence of `s1`, `s2`, or `s3` in `haystack`.
    pub fn rfind(haystack: []const u8): usize? {
        return _.rfind_range(haystack, 0, haystack.len);
    }
}

// ============================================================================
// Migrated Rust `macro_rules!` #5: `defraw!`
// (from `src/arch/aarch64/memchr.rs:9-137` & `src/arch/wasm32/memchr.rs:9-124`)
// ============================================================================

/// Ported from AArch64 `macro_rules! defraw!(One, find_raw, ...)`.
pub fn defraw_aarch64_memchr(n1: u8, haystack: []const u8, start: usize, end: usize): usize? {
    if (FEATURE_NEON) {
        memchr_debug("defraw_aarch64", "chose neon for One");
        return NeonOne.new_unchecked(n1).find_range(haystack, start, end);
    }
    return One.new(n1).find_range(haystack, start, end);
}

/// Ported from AArch64 `macro_rules! defraw!(One, rfind_raw, ...)`.
pub fn defraw_aarch64_memrchr(n1: u8, haystack: []const u8, start: usize, end: usize): usize? {
    if (FEATURE_NEON) {
        memchr_debug("defraw_aarch64", "chose neon for One");
        return NeonOne.new_unchecked(n1).rfind_range(haystack, start, end);
    }
    return One.new(n1).rfind_range(haystack, start, end);
}

/// Ported from AArch64 `macro_rules! defraw!(Two, find_raw, ...)`.
pub fn defraw_aarch64_memchr2(n1: u8, n2: u8, haystack: []const u8, start: usize, end: usize): usize? {
    if (FEATURE_NEON) {
        return NeonTwo.new_unchecked(n1, n2).find_range(haystack, start, end);
    }
    return Two.new(n1, n2).find_range(haystack, start, end);
}

/// Ported from AArch64 `macro_rules! defraw!(Two, rfind_raw, ...)`.
pub fn defraw_aarch64_memrchr2(n1: u8, n2: u8, haystack: []const u8, start: usize, end: usize): usize? {
    if (FEATURE_NEON) {
        return NeonTwo.new_unchecked(n1, n2).rfind_range(haystack, start, end);
    }
    return Two.new(n1, n2).rfind_range(haystack, start, end);
}

/// Ported from AArch64 `macro_rules! defraw!(Three, find_raw, ...)`.
pub fn defraw_aarch64_memchr3(
    n1: u8,
    n2: u8,
    n3: u8,
    haystack: []const u8,
    start: usize,
    end: usize,
): usize? {
    if (FEATURE_NEON) {
        return NeonThree.new_unchecked(n1, n2, n3).find_range(haystack, start, end);
    }
    return Three.new(n1, n2, n3).find_range(haystack, start, end);
}

/// Ported from AArch64 `macro_rules! defraw!(Three, rfind_raw, ...)`.
pub fn defraw_aarch64_memrchr3(
    n1: u8,
    n2: u8,
    n3: u8,
    haystack: []const u8,
    start: usize,
    end: usize,
): usize? {
    if (FEATURE_NEON) {
        return NeonThree.new_unchecked(n1, n2, n3).rfind_range(haystack, start, end);
    }
    return Three.new(n1, n2, n3).rfind_range(haystack, start, end);
}

/// Ported from AArch64 `macro_rules! defraw!(One, count_raw, ...)`.
pub fn defraw_aarch64_count(n1: u8, haystack: []const u8, start: usize, end: usize): usize {
    if (FEATURE_NEON) {
        return NeonOne.new_unchecked(n1).count_range(haystack, start, end);
    }
    return One.new(n1).count_range(haystack, start, end);
}

/// Ported from WASM32 `macro_rules! defraw!(One, find_raw, ...)`.
pub fn defraw_wasm32_memchr(n1: u8, haystack: []const u8, start: usize, end: usize): usize? {
    if (FEATURE_WASM_SIMD128) {
        memchr_debug("defraw_wasm32", "chose simd128 for One");
        return WasmOne.new_unchecked(n1).find_range(haystack, start, end);
    }
    return One.new(n1).find_range(haystack, start, end);
}

/// Ported from WASM32 `macro_rules! defraw!(One, rfind_raw, ...)`.
pub fn defraw_wasm32_memrchr(n1: u8, haystack: []const u8, start: usize, end: usize): usize? {
    if (FEATURE_WASM_SIMD128) {
        return WasmOne.new_unchecked(n1).rfind_range(haystack, start, end);
    }
    return One.new(n1).rfind_range(haystack, start, end);
}

/// Ported from WASM32 `macro_rules! defraw!(Two, find_raw, ...)`.
pub fn defraw_wasm32_memchr2(n1: u8, n2: u8, haystack: []const u8, start: usize, end: usize): usize? {
    if (FEATURE_WASM_SIMD128) {
        return WasmTwo.new_unchecked(n1, n2).find_range(haystack, start, end);
    }
    return Two.new(n1, n2).find_range(haystack, start, end);
}

/// Ported from WASM32 `macro_rules! defraw!(Two, rfind_raw, ...)`.
pub fn defraw_wasm32_memrchr2(n1: u8, n2: u8, haystack: []const u8, start: usize, end: usize): usize? {
    if (FEATURE_WASM_SIMD128) {
        return WasmTwo.new_unchecked(n1, n2).rfind_range(haystack, start, end);
    }
    return Two.new(n1, n2).rfind_range(haystack, start, end);
}

/// Ported from WASM32 `macro_rules! defraw!(Three, find_raw, ...)`.
pub fn defraw_wasm32_memchr3(
    n1: u8,
    n2: u8,
    n3: u8,
    haystack: []const u8,
    start: usize,
    end: usize,
): usize? {
    if (FEATURE_WASM_SIMD128) {
        return WasmThree.new_unchecked(n1, n2, n3).find_range(haystack, start, end);
    }
    return Three.new(n1, n2, n3).find_range(haystack, start, end);
}

/// Ported from WASM32 `macro_rules! defraw!(Three, rfind_raw, ...)`.
pub fn defraw_wasm32_memrchr3(
    n1: u8,
    n2: u8,
    n3: u8,
    haystack: []const u8,
    start: usize,
    end: usize,
): usize? {
    if (FEATURE_WASM_SIMD128) {
        return WasmThree.new_unchecked(n1, n2, n3).rfind_range(haystack, start, end);
    }
    return Three.new(n1, n2, n3).rfind_range(haystack, start, end);
}

/// Ported from WASM32 `macro_rules! defraw!(One, count_raw, ...)`.
pub fn defraw_wasm32_count(n1: u8, haystack: []const u8, start: usize, end: usize): usize {
    if (FEATURE_WASM_SIMD128) {
        return WasmOne.new_unchecked(n1).count_range(haystack, start, end);
    }
    return One.new(n1).count_range(haystack, start, end);
}
