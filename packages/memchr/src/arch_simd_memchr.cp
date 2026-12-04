// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// Vectorized SSE2 (128-bit, 4x-unrolled 64-byte loop) and AVX2 (256-bit, 4x-unrolled
// 128-byte loop) `One`/`Two`/`Three` byte searchers + iterators, and migrated
// `macro_rules! unsafe_ifunc!` runtime dispatch (from `src/arch/x86_64/sse2/memchr.rs`,
// `src/arch/x86_64/avx2/memchr.rs`, `src/arch/x86_64/memchr.rs`, `src/arch/generic/memchr.rs`).

import { memchr_debug } from "./ext.cp";
import {
    MoveMask,
    SensibleMoveMask,
    Simd128Vec,
    Simd256Vec,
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

const FEATURE_SSE2: bool = true;
const FEATURE_AVX2: bool = true;
const FEATURE_STD: bool = true;

// ============================================================================
// SSE2 128-bit `Sse2One`, `Sse2Two`, `Sse2Three` + Iterators
// (mirrored from `src/arch/x86_64/sse2/memchr.rs` & `src/arch/generic/memchr.rs`)
// ============================================================================

/// 128-bit SSE2 single-byte searcher with 4x-unrolled 64-byte main loop.
///
/// Mirrors Rust `memchr::arch::x86_64::sse2::memchr::One`.
@cfg(FEATURE_SSE2)
@[Copy, Clone, Debug]
pub struct Sse2One {
    /// Target byte.
    s1: u8,
    /// 16-lane splatted vector of `s1`.
    v1: Simd128Vec,

    /// Bytes processed per main loop iteration (`4 * 16 = 64`).
    pub const LOOP_SIZE: usize = 4 * Simd128Vec.BYTES;

    /// Returns `true` if 128-bit SSE2 SIMD is available on the current target.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new SSE2 single-byte searcher if available.
    pub static fn new(needle: u8): Sse2One? {
        if (!Sse2One.is_available()) {
            return null;
        }
        return Sse2One.new_unchecked(needle);
    }

    /// Creates a new SSE2 single-byte searcher without availability checking.
    pub static fn new_unchecked(needle: u8): Sse2One {
        return Sse2One {
            s1: needle,
            v1: Simd128Vec.splat(needle),
        };
    }

    /// Returns the target byte.
    pub fn needle1(): u8 {
        return _.s1;
    }

    /// Searches a 16-byte chunk at `offset` and returns the first matching absolute offset.
    pub fn search_chunk_fwd(haystack: []const u8, offset: usize): usize? {
        const chunk = Simd128Vec.load_unaligned(haystack, offset);
        const mask = _.v1.cmpeq(chunk).movemask();
        if (mask.has_non_zero()) {
            return offset + mask.first_offset();
        }
        return null;
    }

    /// Searches a 16-byte chunk at `offset` and returns the last matching absolute offset.
    pub fn search_chunk_rev(haystack: []const u8, offset: usize): usize? {
        const chunk = Simd128Vec.load_unaligned(haystack, offset);
        const mask = _.v1.cmpeq(chunk).movemask();
        if (mask.has_non_zero()) {
            return offset + mask.last_offset();
        }
        return null;
    }

    /// Returns the first occurrence of `s1` in `haystack`, or `null`.
    pub fn find(haystack: []const u8): usize? {
        return _.find_range(haystack, 0, haystack.len);
    }

    /// Returns the last occurrence of `s1` in `haystack`, or `null`.
    pub fn rfind(haystack: []const u8): usize? {
        return _.rfind_range(haystack, 0, haystack.len);
    }

    /// Counts all occurrences of `s1` in `haystack`.
    pub fn count(haystack: []const u8): usize {
        return _.count_range(haystack, 0, haystack.len);
    }

    /// Forward 4x-unrolled 16-byte SIMD search over `haystack[start..end]`.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd128Vec.BYTES) {
            return fwd_byte_by_byte_one(haystack, start, end, _.s1);
        }
        if (hit := _.search_chunk_fwd(haystack, start)) {
            return hit;
        }
        let cur = start + Simd128Vec.BYTES;
        if (len >= Sse2One.LOOP_SIZE) {
            const loop_end = end - Sse2One.LOOP_SIZE;
            while (cur <= loop_end) {
                const a = Simd128Vec.load_aligned(haystack, cur);
                const b = Simd128Vec.load_aligned(haystack, cur + 16);
                const c = Simd128Vec.load_aligned(haystack, cur + 32);
                const d = Simd128Vec.load_aligned(haystack, cur + 48);
                const eqa = _.v1.cmpeq(a);
                const eqb = _.v1.cmpeq(b);
                const eqc = _.v1.cmpeq(c);
                const eqd = _.v1.cmpeq(d);
                const or3 = eqa.or(eqb).or(eqc.or(eqd));
                if (or3.movemask_will_have_non_zero()) {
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
                cur += Sse2One.LOOP_SIZE;
            }
        }
        while (cur + Simd128Vec.BYTES <= end) {
            if (hit := _.search_chunk_fwd(haystack, cur)) {
                return hit;
            }
            cur += Simd128Vec.BYTES;
        }
        if (cur < end) {
            return _.search_chunk_fwd(haystack, end - Simd128Vec.BYTES);
        }
        return null;
    }

    /// Reverse 4x-unrolled 16-byte SIMD search over `haystack[start..end]`.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd128Vec.BYTES) {
            return rev_byte_by_byte_one(haystack, start, end, _.s1);
        }
        if (hit := _.search_chunk_rev(haystack, end - Simd128Vec.BYTES)) {
            return hit;
        }
        let cur = end - Simd128Vec.BYTES;
        if (len >= Sse2One.LOOP_SIZE) {
            const loop_start = start + Sse2One.LOOP_SIZE;
            while (cur >= loop_start) {
                cur -= Sse2One.LOOP_SIZE;
                const a = Simd128Vec.load_aligned(haystack, cur);
                const b = Simd128Vec.load_aligned(haystack, cur + 16);
                const c = Simd128Vec.load_aligned(haystack, cur + 32);
                const d = Simd128Vec.load_aligned(haystack, cur + 48);
                const eqa = _.v1.cmpeq(a);
                const eqb = _.v1.cmpeq(b);
                const eqc = _.v1.cmpeq(c);
                const eqd = _.v1.cmpeq(d);
                const or3 = eqa.or(eqb).or(eqc.or(eqd));
                if (or3.movemask_will_have_non_zero()) {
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
        while (cur >= start + Simd128Vec.BYTES) {
            cur -= Simd128Vec.BYTES;
            if (hit := _.search_chunk_rev(haystack, cur)) {
                return hit;
            }
        }
        if (cur > start) {
            return _.search_chunk_rev(haystack, start);
        }
        return null;
    }

    /// Vectorized popcount-based count of `s1` in `haystack[start..end]`.
    pub fn count_range(haystack: []const u8, start: usize, end: usize): usize {
        if (start >= end) {
            return 0;
        }
        let cur = start;
        let total: usize = 0;
        while (cur + Sse2One.LOOP_SIZE <= end) {
            const a = _.v1.cmpeq(Simd128Vec.load_aligned(haystack, cur)).movemask();
            const b = _.v1.cmpeq(Simd128Vec.load_aligned(haystack, cur + 16)).movemask();
            const c = _.v1.cmpeq(Simd128Vec.load_aligned(haystack, cur + 32)).movemask();
            const d = _.v1.cmpeq(Simd128Vec.load_aligned(haystack, cur + 48)).movemask();
            total += a.count_ones() + b.count_ones() + c.count_ones() + d.count_ones();
            cur += Sse2One.LOOP_SIZE;
        }
        while (cur + Simd128Vec.BYTES <= end) {
            const m = _.v1.cmpeq(Simd128Vec.load_unaligned(haystack, cur)).movemask();
            total += m.count_ones();
            cur += Simd128Vec.BYTES;
        }
        return total + count_byte_by_byte_one(haystack, cur, end, _.s1);
    }

    /// Returns a double-ended iterator over all occurrences of `s1` in `haystack`.
    pub fn iter(haystack: []const u8): Sse2OneIter {
        return Sse2OneIter {
            searcher: Sse2One { s1: _.s1, v1: _.v1 },
            it: GenericIter.new(haystack),
        };
    }
}

/// Double-ended iterator for `Sse2One`.
@cfg(FEATURE_SSE2)
@[Copy, Clone, Debug]
pub struct Sse2OneIter {
    searcher: Sse2One,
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

    /// Counts remaining matches using SIMD popcount.
    pub fn count(*_): usize {
        const c = _.searcher.count_range(_.it.haystack, _.it.cur, _.it.end);
        _.it.exhaust();
        return c;
    }
}

/// 128-bit SSE2 two-byte searcher with 2x-unrolled 32-byte main loop.
///
/// Mirrors Rust `memchr::arch::x86_64::sse2::memchr::Two`.
@cfg(FEATURE_SSE2)
@[Copy, Clone, Debug]
pub struct Sse2Two {
    s1: u8,
    s2: u8,
    v1: Simd128Vec,
    v2: Simd128Vec,

    /// Bytes processed per main loop iteration (`2 * 16 = 32`).
    pub const LOOP_SIZE: usize = 2 * Simd128Vec.BYTES;

    /// Returns `true` if 128-bit SSE2 SIMD is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new SSE2 two-byte searcher if available.
    pub static fn new(n1: u8, n2: u8): Sse2Two? {
        if (!Sse2Two.is_available()) {
            return null;
        }
        return Sse2Two.new_unchecked(n1, n2);
    }

    /// Creates a new SSE2 two-byte searcher without checking availability.
    pub static fn new_unchecked(n1: u8, n2: u8): Sse2Two {
        return Sse2Two {
            s1: n1,
            s2: n2,
            v1: Simd128Vec.splat(n1),
            v2: Simd128Vec.splat(n2),
        };
    }

    /// Returns the first target byte.
    pub fn needle1(): u8 {
        return _.s1;
    }

    /// Returns the second target byte.
    pub fn needle2(): u8 {
        return _.s2;
    }

    /// Searches a 16-byte chunk forward for `s1` or `s2`.
    pub fn search_chunk_fwd(haystack: []const u8, offset: usize): usize? {
        const chunk = Simd128Vec.load_unaligned(haystack, offset);
        const eq = _.v1.cmpeq(chunk).or(_.v2.cmpeq(chunk));
        const mask = eq.movemask();
        if (mask.has_non_zero()) {
            return offset + mask.first_offset();
        }
        return null;
    }

    /// Searches a 16-byte chunk backward for `s1` or `s2`.
    pub fn search_chunk_rev(haystack: []const u8, offset: usize): usize? {
        const chunk = Simd128Vec.load_unaligned(haystack, offset);
        const eq = _.v1.cmpeq(chunk).or(_.v2.cmpeq(chunk));
        const mask = eq.movemask();
        if (mask.has_non_zero()) {
            return offset + mask.last_offset();
        }
        return null;
    }

    /// Returns the first occurrence of `s1` or `s2` in `haystack`, or `null`.
    pub fn find(haystack: []const u8): usize? {
        return _.find_range(haystack, 0, haystack.len);
    }

    /// Returns the last occurrence of `s1` or `s2` in `haystack`, or `null`.
    pub fn rfind(haystack: []const u8): usize? {
        return _.rfind_range(haystack, 0, haystack.len);
    }

    /// Forward 2x-unrolled 16-byte SIMD search over `haystack[start..end]`.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd128Vec.BYTES) {
            return fwd_byte_by_byte_two(haystack, start, end, _.s1, _.s2);
        }
        if (hit := _.search_chunk_fwd(haystack, start)) {
            return hit;
        }
        let cur = start + Simd128Vec.BYTES;
        if (len >= Sse2Two.LOOP_SIZE) {
            const loop_end = end - Sse2Two.LOOP_SIZE;
            while (cur <= loop_end) {
                const a = Simd128Vec.load_aligned(haystack, cur);
                const b = Simd128Vec.load_aligned(haystack, cur + 16);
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
                cur += Sse2Two.LOOP_SIZE;
            }
        }
        while (cur + Simd128Vec.BYTES <= end) {
            if (hit := _.search_chunk_fwd(haystack, cur)) {
                return hit;
            }
            cur += Simd128Vec.BYTES;
        }
        if (cur < end) {
            return _.search_chunk_fwd(haystack, end - Simd128Vec.BYTES);
        }
        return null;
    }

    /// Reverse 2x-unrolled 16-byte SIMD search over `haystack[start..end]`.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd128Vec.BYTES) {
            return rev_byte_by_byte_two(haystack, start, end, _.s1, _.s2);
        }
        if (hit := _.search_chunk_rev(haystack, end - Simd128Vec.BYTES)) {
            return hit;
        }
        let cur = end - Simd128Vec.BYTES;
        if (len >= Sse2Two.LOOP_SIZE) {
            const loop_start = start + Sse2Two.LOOP_SIZE;
            while (cur >= loop_start) {
                cur -= Sse2Two.LOOP_SIZE;
                const a = Simd128Vec.load_aligned(haystack, cur);
                const b = Simd128Vec.load_aligned(haystack, cur + 16);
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
        while (cur >= start + Simd128Vec.BYTES) {
            cur -= Simd128Vec.BYTES;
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
    pub fn iter(haystack: []const u8): Sse2TwoIter {
        return Sse2TwoIter {
            searcher: Sse2Two { s1: _.s1, s2: _.s2, v1: _.v1, v2: _.v2 },
            it: GenericIter.new(haystack),
        };
    }
}

/// Double-ended iterator for `Sse2Two`.
@cfg(FEATURE_SSE2)
@[Copy, Clone, Debug]
pub struct Sse2TwoIter {
    searcher: Sse2Two,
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

/// 128-bit SSE2 three-byte searcher with 2x-unrolled 32-byte main loop.
///
/// Mirrors Rust `memchr::arch::x86_64::sse2::memchr::Three`.
@cfg(FEATURE_SSE2)
@[Copy, Clone, Debug]
pub struct Sse2Three {
    s1: u8,
    s2: u8,
    s3: u8,
    v1: Simd128Vec,
    v2: Simd128Vec,
    v3: Simd128Vec,

    /// Bytes processed per main loop iteration (`2 * 16 = 32`).
    pub const LOOP_SIZE: usize = 2 * Simd128Vec.BYTES;

    /// Returns `true` if 128-bit SSE2 SIMD is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new SSE2 three-byte searcher if available.
    pub static fn new(n1: u8, n2: u8, n3: u8): Sse2Three? {
        if (!Sse2Three.is_available()) {
            return null;
        }
        return Sse2Three.new_unchecked(n1, n2, n3);
    }

    /// Creates a new SSE2 three-byte searcher without checking availability.
    pub static fn new_unchecked(n1: u8, n2: u8, n3: u8): Sse2Three {
        return Sse2Three {
            s1: n1,
            s2: n2,
            s3: n3,
            v1: Simd128Vec.splat(n1),
            v2: Simd128Vec.splat(n2),
            v3: Simd128Vec.splat(n3),
        };
    }

    /// Returns the first target byte.
    pub fn needle1(): u8 {
        return _.s1;
    }

    /// Returns the second target byte.
    pub fn needle2(): u8 {
        return _.s2;
    }

    /// Returns the third target byte.
    pub fn needle3(): u8 {
        return _.s3;
    }

    /// Searches a 16-byte chunk forward for `s1`, `s2`, or `s3`.
    pub fn search_chunk_fwd(haystack: []const u8, offset: usize): usize? {
        const chunk = Simd128Vec.load_unaligned(haystack, offset);
        const eq = _.v1.cmpeq(chunk).or(_.v2.cmpeq(chunk)).or(_.v3.cmpeq(chunk));
        const mask = eq.movemask();
        if (mask.has_non_zero()) {
            return offset + mask.first_offset();
        }
        return null;
    }

    /// Searches a 16-byte chunk backward for `s1`, `s2`, or `s3`.
    pub fn search_chunk_rev(haystack: []const u8, offset: usize): usize? {
        const chunk = Simd128Vec.load_unaligned(haystack, offset);
        const eq = _.v1.cmpeq(chunk).or(_.v2.cmpeq(chunk)).or(_.v3.cmpeq(chunk));
        const mask = eq.movemask();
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

    /// Forward 2x-unrolled 16-byte SIMD search over `haystack[start..end]`.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd128Vec.BYTES) {
            return fwd_byte_by_byte_three(haystack, start, end, _.s1, _.s2, _.s3);
        }
        if (hit := _.search_chunk_fwd(haystack, start)) {
            return hit;
        }
        let cur = start + Simd128Vec.BYTES;
        if (len >= Sse2Three.LOOP_SIZE) {
            const loop_end = end - Sse2Three.LOOP_SIZE;
            while (cur <= loop_end) {
                const a = Simd128Vec.load_aligned(haystack, cur);
                const b = Simd128Vec.load_aligned(haystack, cur + 16);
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
                cur += Sse2Three.LOOP_SIZE;
            }
        }
        while (cur + Simd128Vec.BYTES <= end) {
            if (hit := _.search_chunk_fwd(haystack, cur)) {
                return hit;
            }
            cur += Simd128Vec.BYTES;
        }
        if (cur < end) {
            return _.search_chunk_fwd(haystack, end - Simd128Vec.BYTES);
        }
        return null;
    }

    /// Reverse 2x-unrolled 16-byte SIMD search over `haystack[start..end]`.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd128Vec.BYTES) {
            return rev_byte_by_byte_three(haystack, start, end, _.s1, _.s2, _.s3);
        }
        if (hit := _.search_chunk_rev(haystack, end - Simd128Vec.BYTES)) {
            return hit;
        }
        let cur = end - Simd128Vec.BYTES;
        if (len >= Sse2Three.LOOP_SIZE) {
            const loop_start = start + Sse2Three.LOOP_SIZE;
            while (cur >= loop_start) {
                cur -= Sse2Three.LOOP_SIZE;
                const a = Simd128Vec.load_aligned(haystack, cur);
                const b = Simd128Vec.load_aligned(haystack, cur + 16);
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
        while (cur >= start + Simd128Vec.BYTES) {
            cur -= Simd128Vec.BYTES;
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
    pub fn iter(haystack: []const u8): Sse2ThreeIter {
        return Sse2ThreeIter {
            searcher: Sse2Three {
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

/// Double-ended iterator for `Sse2Three`.
@cfg(FEATURE_SSE2)
@[Copy, Clone, Debug]
pub struct Sse2ThreeIter {
    searcher: Sse2Three,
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
// AVX2 256-bit `Avx2One`, `Avx2Two`, `Avx2Three` + Iterators
// (mirrored from `src/arch/x86_64/avx2/memchr.rs`)
// ============================================================================

/// 256-bit AVX2 single-byte searcher with 4x-unrolled 128-byte main loop.
///
/// Mirrors Rust `memchr::arch::x86_64::avx2::memchr::One`.
@cfg(FEATURE_AVX2)
@[Copy, Clone, Debug]
pub struct Avx2One {
    s1: u8,
    v1: Simd256Vec,

    /// Bytes processed per main loop iteration (`4 * 32 = 128`).
    pub const LOOP_SIZE: usize = 4 * Simd256Vec.BYTES;

    /// Returns `true` if 256-bit AVX2 SIMD is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new AVX2 single-byte searcher if available.
    pub static fn new(needle: u8): Avx2One? {
        if (!Avx2One.is_available()) {
            return null;
        }
        return Avx2One.new_unchecked(needle);
    }

    /// Creates a new AVX2 single-byte searcher without checking availability.
    pub static fn new_unchecked(needle: u8): Avx2One {
        return Avx2One {
            s1: needle,
            v1: Simd256Vec.splat(needle),
        };
    }

    /// Returns the target byte.
    pub fn needle1(): u8 {
        return _.s1;
    }

    /// Searches a 32-byte chunk forward for `s1`.
    pub fn search_chunk_fwd(haystack: []const u8, offset: usize): usize? {
        const chunk = Simd256Vec.load_unaligned(haystack, offset);
        const mask = _.v1.cmpeq(chunk).movemask();
        if (mask.has_non_zero()) {
            return offset + mask.first_offset();
        }
        return null;
    }

    /// Searches a 32-byte chunk backward for `s1`.
    pub fn search_chunk_rev(haystack: []const u8, offset: usize): usize? {
        const chunk = Simd256Vec.load_unaligned(haystack, offset);
        const mask = _.v1.cmpeq(chunk).movemask();
        if (mask.has_non_zero()) {
            return offset + mask.last_offset();
        }
        return null;
    }

    /// Returns the first occurrence of `s1` in `haystack`, or `null`.
    pub fn find(haystack: []const u8): usize? {
        return _.find_range(haystack, 0, haystack.len);
    }

    /// Returns the last occurrence of `s1` in `haystack`, or `null`.
    pub fn rfind(haystack: []const u8): usize? {
        return _.rfind_range(haystack, 0, haystack.len);
    }

    /// Counts all occurrences of `s1` in `haystack`.
    pub fn count(haystack: []const u8): usize {
        return _.count_range(haystack, 0, haystack.len);
    }

    /// Forward 4x-unrolled 32-byte AVX2 search over `haystack[start..end]`.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd256Vec.BYTES) {
            if (len >= Simd128Vec.BYTES) {
                return Sse2One.new_unchecked(_.s1).find_range(haystack, start, end);
            }
            return fwd_byte_by_byte_one(haystack, start, end, _.s1);
        }
        if (hit := _.search_chunk_fwd(haystack, start)) {
            return hit;
        }
        let cur = start + Simd256Vec.BYTES;
        if (len >= Avx2One.LOOP_SIZE) {
            const loop_end = end - Avx2One.LOOP_SIZE;
            while (cur <= loop_end) {
                const a = Simd256Vec.load_aligned(haystack, cur);
                const b = Simd256Vec.load_aligned(haystack, cur + 32);
                const c = Simd256Vec.load_aligned(haystack, cur + 64);
                const d = Simd256Vec.load_aligned(haystack, cur + 96);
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
                        return cur + 32 + mb.first_offset();
                    }
                    const mc = eqc.movemask();
                    if (mc.has_non_zero()) {
                        return cur + 64 + mc.first_offset();
                    }
                    const md = eqd.movemask();
                    return cur + 96 + md.first_offset();
                }
                cur += Avx2One.LOOP_SIZE;
            }
        }
        while (cur + Simd256Vec.BYTES <= end) {
            if (hit := _.search_chunk_fwd(haystack, cur)) {
                return hit;
            }
            cur += Simd256Vec.BYTES;
        }
        if (cur < end) {
            return _.search_chunk_fwd(haystack, end - Simd256Vec.BYTES);
        }
        return null;
    }

    /// Reverse 4x-unrolled 32-byte AVX2 search over `haystack[start..end]`.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd256Vec.BYTES) {
            if (len >= Simd128Vec.BYTES) {
                return Sse2One.new_unchecked(_.s1).rfind_range(haystack, start, end);
            }
            return rev_byte_by_byte_one(haystack, start, end, _.s1);
        }
        if (hit := _.search_chunk_rev(haystack, end - Simd256Vec.BYTES)) {
            return hit;
        }
        let cur = end - Simd256Vec.BYTES;
        if (len >= Avx2One.LOOP_SIZE) {
            const loop_start = start + Avx2One.LOOP_SIZE;
            while (cur >= loop_start) {
                cur -= Avx2One.LOOP_SIZE;
                const a = Simd256Vec.load_aligned(haystack, cur);
                const b = Simd256Vec.load_aligned(haystack, cur + 32);
                const c = Simd256Vec.load_aligned(haystack, cur + 64);
                const d = Simd256Vec.load_aligned(haystack, cur + 96);
                const eqa = _.v1.cmpeq(a);
                const eqb = _.v1.cmpeq(b);
                const eqc = _.v1.cmpeq(c);
                const eqd = _.v1.cmpeq(d);
                if (eqa.or(eqb).or(eqc.or(eqd)).movemask_will_have_non_zero()) {
                    const md = eqd.movemask();
                    if (md.has_non_zero()) {
                        return cur + 96 + md.last_offset();
                    }
                    const mc = eqc.movemask();
                    if (mc.has_non_zero()) {
                        return cur + 64 + mc.last_offset();
                    }
                    const mb = eqb.movemask();
                    if (mb.has_non_zero()) {
                        return cur + 32 + mb.last_offset();
                    }
                    const ma = eqa.movemask();
                    return cur + ma.last_offset();
                }
            }
        }
        while (cur >= start + Simd256Vec.BYTES) {
            cur -= Simd256Vec.BYTES;
            if (hit := _.search_chunk_rev(haystack, cur)) {
                return hit;
            }
        }
        if (cur > start) {
            return _.search_chunk_rev(haystack, start);
        }
        return null;
    }

    /// Vectorized 32-byte AVX2 popcount count over `haystack[start..end]`.
    pub fn count_range(haystack: []const u8, start: usize, end: usize): usize {
        if (start >= end) {
            return 0;
        }
        let cur = start;
        let total: usize = 0;
        while (cur + Avx2One.LOOP_SIZE <= end) {
            const a = _.v1.cmpeq(Simd256Vec.load_aligned(haystack, cur)).movemask();
            const b = _.v1.cmpeq(Simd256Vec.load_aligned(haystack, cur + 32)).movemask();
            const c = _.v1.cmpeq(Simd256Vec.load_aligned(haystack, cur + 64)).movemask();
            const d = _.v1.cmpeq(Simd256Vec.load_aligned(haystack, cur + 96)).movemask();
            total += a.count_ones() + b.count_ones() + c.count_ones() + d.count_ones();
            cur += Avx2One.LOOP_SIZE;
        }
        while (cur + Simd256Vec.BYTES <= end) {
            const m = _.v1.cmpeq(Simd256Vec.load_unaligned(haystack, cur)).movemask();
            total += m.count_ones();
            cur += Simd256Vec.BYTES;
        }
        return total + count_byte_by_byte_one(haystack, cur, end, _.s1);
    }

    /// Returns a double-ended iterator over all occurrences of `s1`.
    pub fn iter(haystack: []const u8): Avx2OneIter {
        return Avx2OneIter {
            searcher: Avx2One { s1: _.s1, v1: _.v1 },
            it: GenericIter.new(haystack),
        };
    }
}

/// Double-ended iterator for `Avx2One`.
@cfg(FEATURE_AVX2)
@[Copy, Clone, Debug]
pub struct Avx2OneIter {
    searcher: Avx2One,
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

/// 256-bit AVX2 two-byte searcher with 2x-unrolled 64-byte main loop.
///
/// Mirrors Rust `memchr::arch::x86_64::avx2::memchr::Two`.
@cfg(FEATURE_AVX2)
@[Copy, Clone, Debug]
pub struct Avx2Two {
    s1: u8,
    s2: u8,
    v1: Simd256Vec,
    v2: Simd256Vec,

    /// Bytes processed per main loop iteration (`2 * 32 = 64`).
    pub const LOOP_SIZE: usize = 2 * Simd256Vec.BYTES;

    /// Returns `true` if 256-bit AVX2 SIMD is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new AVX2 two-byte searcher if available.
    pub static fn new(needle1: u8, needle2: u8): Avx2Two? {
        if (!Avx2Two.is_available()) {
            return null;
        }
        return Avx2Two.new_unchecked(needle1, needle2);
    }

    /// Creates a new AVX2 two-byte searcher without checking availability.
    pub static fn new_unchecked(needle1: u8, needle2: u8): Avx2Two {
        return Avx2Two {
            s1: needle1,
            s2: needle2,
            v1: Simd256Vec.splat(needle1),
            v2: Simd256Vec.splat(needle2),
        };
    }

    /// Searches a 32-byte chunk forward for `s1` or `s2`.
    pub fn search_chunk_fwd(haystack: []const u8, offset: usize): usize? {
        const chunk = Simd256Vec.load_unaligned(haystack, offset);
        const mask = _.v1.cmpeq(chunk).or(_.v2.cmpeq(chunk)).movemask();
        if (mask.has_non_zero()) {
            return offset + mask.first_offset();
        }
        return null;
    }

    /// Searches a 32-byte chunk backward for `s1` or `s2`.
    pub fn search_chunk_rev(haystack: []const u8, offset: usize): usize? {
        const chunk = Simd256Vec.load_unaligned(haystack, offset);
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

    /// Forward 2x-unrolled 32-byte AVX2 search over `haystack[start..end]`.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd256Vec.BYTES) {
            if (len >= Simd128Vec.BYTES) {
                return Sse2Two.new_unchecked(_.s1, _.s2).find_range(haystack, start, end);
            }
            return fwd_byte_by_byte_two(haystack, start, end, _.s1, _.s2);
        }
        if (hit := _.search_chunk_fwd(haystack, start)) {
            return hit;
        }
        let cur = start + Simd256Vec.BYTES;
        if (len >= Avx2Two.LOOP_SIZE) {
            const loop_end = end - Avx2Two.LOOP_SIZE;
            while (cur <= loop_end) {
                const a = Simd256Vec.load_aligned(haystack, cur);
                const b = Simd256Vec.load_aligned(haystack, cur + 32);
                const eqa = _.v1.cmpeq(a).or(_.v2.cmpeq(a));
                const eqb = _.v1.cmpeq(b).or(_.v2.cmpeq(b));
                if (eqa.or(eqb).movemask_will_have_non_zero()) {
                    const ma = eqa.movemask();
                    if (ma.has_non_zero()) {
                        return cur + ma.first_offset();
                    }
                    const mb = eqb.movemask();
                    return cur + 32 + mb.first_offset();
                }
                cur += Avx2Two.LOOP_SIZE;
            }
        }
        while (cur + Simd256Vec.BYTES <= end) {
            if (hit := _.search_chunk_fwd(haystack, cur)) {
                return hit;
            }
            cur += Simd256Vec.BYTES;
        }
        if (cur < end) {
            return _.search_chunk_fwd(haystack, end - Simd256Vec.BYTES);
        }
        return null;
    }

    /// Reverse 2x-unrolled 32-byte AVX2 search over `haystack[start..end]`.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd256Vec.BYTES) {
            if (len >= Simd128Vec.BYTES) {
                return Sse2Two.new_unchecked(_.s1, _.s2).rfind_range(haystack, start, end);
            }
            return rev_byte_by_byte_two(haystack, start, end, _.s1, _.s2);
        }
        if (hit := _.search_chunk_rev(haystack, end - Simd256Vec.BYTES)) {
            return hit;
        }
        let cur = end - Simd256Vec.BYTES;
        if (len >= Avx2Two.LOOP_SIZE) {
            const loop_start = start + Avx2Two.LOOP_SIZE;
            while (cur >= loop_start) {
                cur -= Avx2Two.LOOP_SIZE;
                const a = Simd256Vec.load_aligned(haystack, cur);
                const b = Simd256Vec.load_aligned(haystack, cur + 32);
                const eqa = _.v1.cmpeq(a).or(_.v2.cmpeq(a));
                const eqb = _.v1.cmpeq(b).or(_.v2.cmpeq(b));
                if (eqa.or(eqb).movemask_will_have_non_zero()) {
                    const mb = eqb.movemask();
                    if (mb.has_non_zero()) {
                        return cur + 32 + mb.last_offset();
                    }
                    const ma = eqa.movemask();
                    return cur + ma.last_offset();
                }
            }
        }
        while (cur >= start + Simd256Vec.BYTES) {
            cur -= Simd256Vec.BYTES;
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
    pub fn iter(haystack: []const u8): Avx2TwoIter {
        return Avx2TwoIter {
            searcher: Avx2Two { s1: _.s1, s2: _.s2, v1: _.v1, v2: _.v2 },
            it: GenericIter.new(haystack),
        };
    }
}

/// Double-ended iterator for `Avx2Two`.
@cfg(FEATURE_AVX2)
@[Copy, Clone, Debug]
pub struct Avx2TwoIter {
    searcher: Avx2Two,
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

/// 256-bit AVX2 three-byte searcher with 2x-unrolled 64-byte main loop.
///
/// Mirrors Rust `memchr::arch::x86_64::avx2::memchr::Three`.
@cfg(FEATURE_AVX2)
@[Copy, Clone, Debug]
pub struct Avx2Three {
    s1: u8,
    s2: u8,
    s3: u8,
    v1: Simd256Vec,
    v2: Simd256Vec,
    v3: Simd256Vec,

    /// Bytes processed per main loop iteration (`2 * 32 = 64`).
    pub const LOOP_SIZE: usize = 2 * Simd256Vec.BYTES;

    /// Returns `true` if 256-bit AVX2 SIMD is available.
    pub static fn is_available(): bool {
        return true;
    }

    /// Creates a new AVX2 three-byte searcher if available.
    pub static fn new(needle1: u8, needle2: u8, needle3: u8): Avx2Three? {
        if (!Avx2Three.is_available()) {
            return null;
        }
        return Avx2Three.new_unchecked(needle1, needle2, needle3);
    }

    /// Creates a new AVX2 three-byte searcher without checking availability.
    pub static fn new_unchecked(needle1: u8, needle2: u8, needle3: u8): Avx2Three {
        return Avx2Three {
            s1: needle1,
            s2: needle2,
            s3: needle3,
            v1: Simd256Vec.splat(needle1),
            v2: Simd256Vec.splat(needle2),
            v3: Simd256Vec.splat(needle3),
        };
    }

    /// Searches a 32-byte chunk forward for `s1`, `s2`, or `s3`.
    pub fn search_chunk_fwd(haystack: []const u8, offset: usize): usize? {
        const chunk = Simd256Vec.load_unaligned(haystack, offset);
        const mask = _.v1.cmpeq(chunk).or(_.v2.cmpeq(chunk)).or(_.v3.cmpeq(chunk)).movemask();
        if (mask.has_non_zero()) {
            return offset + mask.first_offset();
        }
        return null;
    }

    /// Searches a 32-byte chunk backward for `s1`, `s2`, or `s3`.
    pub fn search_chunk_rev(haystack: []const u8, offset: usize): usize? {
        const chunk = Simd256Vec.load_unaligned(haystack, offset);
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

    /// Forward 2x-unrolled 32-byte AVX2 search over `haystack[start..end]`.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd256Vec.BYTES) {
            if (len >= Simd128Vec.BYTES) {
                return Sse2Three.new_unchecked(_.s1, _.s2, _.s3).find_range(haystack, start, end);
            }
            return fwd_byte_by_byte_three(haystack, start, end, _.s1, _.s2, _.s3);
        }
        if (hit := _.search_chunk_fwd(haystack, start)) {
            return hit;
        }
        let cur = start + Simd256Vec.BYTES;
        if (len >= Avx2Three.LOOP_SIZE) {
            const loop_end = end - Avx2Three.LOOP_SIZE;
            while (cur <= loop_end) {
                const a = Simd256Vec.load_aligned(haystack, cur);
                const b = Simd256Vec.load_aligned(haystack, cur + 32);
                const eqa = _.v1.cmpeq(a).or(_.v2.cmpeq(a)).or(_.v3.cmpeq(a));
                const eqb = _.v1.cmpeq(b).or(_.v2.cmpeq(b)).or(_.v3.cmpeq(b));
                if (eqa.or(eqb).movemask_will_have_non_zero()) {
                    const ma = eqa.movemask();
                    if (ma.has_non_zero()) {
                        return cur + ma.first_offset();
                    }
                    const mb = eqb.movemask();
                    return cur + 32 + mb.first_offset();
                }
                cur += Avx2Three.LOOP_SIZE;
            }
        }
        while (cur + Simd256Vec.BYTES <= end) {
            if (hit := _.search_chunk_fwd(haystack, cur)) {
                return hit;
            }
            cur += Simd256Vec.BYTES;
        }
        if (cur < end) {
            return _.search_chunk_fwd(haystack, end - Simd256Vec.BYTES);
        }
        return null;
    }

    /// Reverse 2x-unrolled 32-byte AVX2 search over `haystack[start..end]`.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < Simd256Vec.BYTES) {
            if (len >= Simd128Vec.BYTES) {
                return Sse2Three.new_unchecked(_.s1, _.s2, _.s3).rfind_range(haystack, start, end);
            }
            return rev_byte_by_byte_three(haystack, start, end, _.s1, _.s2, _.s3);
        }
        if (hit := _.search_chunk_rev(haystack, end - Simd256Vec.BYTES)) {
            return hit;
        }
        let cur = end - Simd256Vec.BYTES;
        if (len >= Avx2Three.LOOP_SIZE) {
            const loop_start = start + Avx2Three.LOOP_SIZE;
            while (cur >= loop_start) {
                cur -= Avx2Three.LOOP_SIZE;
                const a = Simd256Vec.load_aligned(haystack, cur);
                const b = Simd256Vec.load_aligned(haystack, cur + 32);
                const eqa = _.v1.cmpeq(a).or(_.v2.cmpeq(a)).or(_.v3.cmpeq(a));
                const eqb = _.v1.cmpeq(b).or(_.v2.cmpeq(b)).or(_.v3.cmpeq(b));
                if (eqa.or(eqb).movemask_will_have_non_zero()) {
                    const mb = eqb.movemask();
                    if (mb.has_non_zero()) {
                        return cur + 32 + mb.last_offset();
                    }
                    const ma = eqa.movemask();
                    return cur + ma.last_offset();
                }
            }
        }
        while (cur >= start + Simd256Vec.BYTES) {
            cur -= Simd256Vec.BYTES;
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
    pub fn iter(haystack: []const u8): Avx2ThreeIter {
        return Avx2ThreeIter {
            searcher: Avx2Three {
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

/// Double-ended iterator for `Avx2Three`.
@cfg(FEATURE_AVX2)
@[Copy, Clone, Debug]
pub struct Avx2ThreeIter {
    searcher: Avx2Three,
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
// Migrated Rust `macro_rules!` #4: `unsafe_ifunc!`
// (from `src/arch/x86_64/memchr.rs:58-335`)
// ============================================================================

/// Selected SIMD dispatch backend cached by `unsafe_ifunc!`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum SimdBackend {
    /// 256-bit AVX2 vector path.
    Avx2,
    /// 128-bit SSE2 vector path.
    Sse2,
    /// Portable SWAR fallback path.
    Fallback,
}

/// Detects the optimal SIMD backend for the current target.
///
/// Mirrors the runtime CPU feature detection inside Rust `macro_rules! unsafe_ifunc!`.
@cfg(FEATURE_STD)
pub fn detect_simd_backend(): SimdBackend {
    if (Avx2One.is_available()) {
        memchr_debug("unsafe_ifunc", "chose AVX2");
        return SimdBackend.Avx2;
    }
    if (Sse2One.is_available()) {
        memchr_debug("unsafe_ifunc", "chose SSE2");
        return SimdBackend.Sse2;
    }
    memchr_debug("unsafe_ifunc", "chose fallback");
    return SimdBackend.Fallback;
}

/// Fallback backend selection when `FEATURE_STD` is disabled.
@cfg(not(FEATURE_STD))
pub fn detect_simd_backend(): SimdBackend {
    if (Sse2One.is_available()) {
        return SimdBackend.Sse2;
    }
    return SimdBackend.Fallback;
}

/// Cached x86_64 ifunc dispatcher (ported from `macro_rules! unsafe_ifunc!`).
pub fn ifunc_memchr_range(n1: u8, haystack: []const u8, start: usize, end: usize): usize? {
    const backend = detect_simd_backend();
    switch (backend) {
        .Avx2 => return Avx2One.new_unchecked(n1).find_range(haystack, start, end),
        .Sse2 => return Sse2One.new_unchecked(n1).find_range(haystack, start, end),
        .Fallback => return One.new(n1).find_range(haystack, start, end),
    }
}

/// Cached x86_64 ifunc reverse dispatcher for 1 byte (ported from `unsafe_ifunc!`).
pub fn ifunc_memrchr_range(n1: u8, haystack: []const u8, start: usize, end: usize): usize? {
    const backend = detect_simd_backend();
    switch (backend) {
        .Avx2 => return Avx2One.new_unchecked(n1).rfind_range(haystack, start, end),
        .Sse2 => return Sse2One.new_unchecked(n1).rfind_range(haystack, start, end),
        .Fallback => return One.new(n1).rfind_range(haystack, start, end),
    }
}

/// Cached x86_64 ifunc forward dispatcher for 2 bytes (ported from `unsafe_ifunc!`).
pub fn ifunc_memchr2_range(n1: u8, n2: u8, haystack: []const u8, start: usize, end: usize): usize? {
    const backend = detect_simd_backend();
    switch (backend) {
        .Avx2 => return Avx2Two.new_unchecked(n1, n2).find_range(haystack, start, end),
        .Sse2 => return Sse2Two.new_unchecked(n1, n2).find_range(haystack, start, end),
        .Fallback => return Two.new(n1, n2).find_range(haystack, start, end),
    }
}

/// Cached x86_64 ifunc reverse dispatcher for 2 bytes (ported from `unsafe_ifunc!`).
pub fn ifunc_memrchr2_range(n1: u8, n2: u8, haystack: []const u8, start: usize, end: usize): usize? {
    const backend = detect_simd_backend();
    switch (backend) {
        .Avx2 => return Avx2Two.new_unchecked(n1, n2).rfind_range(haystack, start, end),
        .Sse2 => return Sse2Two.new_unchecked(n1, n2).rfind_range(haystack, start, end),
        .Fallback => return Two.new(n1, n2).rfind_range(haystack, start, end),
    }
}

/// Cached x86_64 ifunc forward dispatcher for 3 bytes (ported from `unsafe_ifunc!`).
pub fn ifunc_memchr3_range(
    n1: u8,
    n2: u8,
    n3: u8,
    haystack: []const u8,
    start: usize,
    end: usize,
): usize? {
    const backend = detect_simd_backend();
    switch (backend) {
        .Avx2 => return Avx2Three.new_unchecked(n1, n2, n3).find_range(haystack, start, end),
        .Sse2 => return Sse2Three.new_unchecked(n1, n2, n3).find_range(haystack, start, end),
        .Fallback => return Three.new(n1, n2, n3).find_range(haystack, start, end),
    }
}

/// Cached x86_64 ifunc reverse dispatcher for 3 bytes (ported from `unsafe_ifunc!`).
pub fn ifunc_memrchr3_range(
    n1: u8,
    n2: u8,
    n3: u8,
    haystack: []const u8,
    start: usize,
    end: usize,
): usize? {
    const backend = detect_simd_backend();
    switch (backend) {
        .Avx2 => return Avx2Three.new_unchecked(n1, n2, n3).rfind_range(haystack, start, end),
        .Sse2 => return Sse2Three.new_unchecked(n1, n2, n3).rfind_range(haystack, start, end),
        .Fallback => return Three.new(n1, n2, n3).rfind_range(haystack, start, end),
    }
}

/// Cached x86_64 ifunc count dispatcher for 1 byte (ported from `unsafe_ifunc!`).
pub fn ifunc_count_range(n1: u8, haystack: []const u8, start: usize, end: usize): usize {
    const backend = detect_simd_backend();
    switch (backend) {
        .Avx2 => return Avx2One.new_unchecked(n1).count_range(haystack, start, end),
        .Sse2 => return Sse2One.new_unchecked(n1).count_range(haystack, start, end),
        .Fallback => return One.new(n1).count_range(haystack, start, end),
    }
}
