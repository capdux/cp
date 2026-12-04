// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// Architecture-independent SWAR `One`/`Two`/`Three` byte searchers, double-ended
// iterators, and generic slice/byte-by-byte helpers, mirrored from
// `src/arch/all/memchr.rs` and `src/arch/generic/memchr.rs`.

const FEATURE_SWAR_64: bool = true;

// ============================================================================
// SWAR Constants & Bit-Hacks (mirrored from `src/arch/all/memchr.rs`)
// ============================================================================

/// The number of bytes in a single `usize` value (8 on 64-bit targets).
pub const USIZE_BYTES: usize = @sizeOf(usize);

/// The bits that must be zero for a `*const usize` to be properly aligned.
pub const USIZE_ALIGN: usize = USIZE_BYTES - 1;

/// Constant with the lowest bit of every byte set (`0x0101_0101_0101_0101` on 64-bit).
pub const LO_USIZE: usize = repeat_byte(0x01);

/// Constant with the highest bit of every byte set (`0x8080_8080_8080_8080` on 64-bit).
pub const HI_USIZE: usize = repeat_byte(0x80);

/// Repeats a single byte `b` across all lanes of a `usize` word.
///
/// Mirrors Rust `memchr::arch::all::memchr::splat` / `repeat_byte`.
pub fn repeat_byte(b: u8): usize {
    const ones: usize = (~(0 as usize)) / 255;
    return (b as usize) * ones;
}

/// Alias for `repeat_byte`: creates a `usize` with `byte` replicated in every byte lane.
pub fn splat_usize(byte: u8): usize {
    return repeat_byte(byte);
}

/// Returns `true` if `x` contains any zero byte (Mycroft's SWAR zero-byte test).
///
/// Mirrors Rust `memchr::arch::all::memchr::has_zero_byte`.
pub fn has_zero_byte(x: usize): bool {
    return ((x -% LO_USIZE) & (~x) & HI_USIZE) != 0;
}

/// Reads an unaligned little-endian `usize` from `haystack[offset .. offset + USIZE_BYTES]`.
pub fn read_usize_unaligned(haystack: []const u8, offset: usize): usize {
    let val: usize = 0;
    let i: usize = 0;
    while (i < USIZE_BYTES) : (i += 1) {
        const shift: u6 = (i * 8) as u6;
        val |= (haystack[offset + i] as usize) << shift;
    }
    return val;
}

// ============================================================================
// Generic Byte-by-Byte Helpers & Slice Iterator State
// (mirrored from `src/arch/generic/memchr.rs`)
// ============================================================================

/// Scans `haystack[start..end]` forward byte-by-byte for `n1`.
pub fn fwd_byte_by_byte_one(haystack: []const u8, start: usize, end: usize, n1: u8): usize? {
    let cur = start;
    while (cur < end) : (cur += 1) {
        if (haystack[cur] == n1) {
            return cur;
        }
    }
    return null;
}

/// Scans `haystack[start..end]` backward byte-by-byte for `n1`.
pub fn rev_byte_by_byte_one(haystack: []const u8, start: usize, end: usize, n1: u8): usize? {
    let cur = end;
    while (cur > start) {
        cur -= 1;
        if (haystack[cur] == n1) {
            return cur;
        }
    }
    return null;
}

/// Scans `haystack[start..end]` forward byte-by-byte for `n1` or `n2`.
pub fn fwd_byte_by_byte_two(haystack: []const u8, start: usize, end: usize, n1: u8, n2: u8): usize? {
    let cur = start;
    while (cur < end) : (cur += 1) {
        const b = haystack[cur];
        if (b == n1 || b == n2) {
            return cur;
        }
    }
    return null;
}

/// Scans `haystack[start..end]` backward byte-by-byte for `n1` or `n2`.
pub fn rev_byte_by_byte_two(haystack: []const u8, start: usize, end: usize, n1: u8, n2: u8): usize? {
    let cur = end;
    while (cur > start) {
        cur -= 1;
        const b = haystack[cur];
        if (b == n1 || b == n2) {
            return cur;
        }
    }
    return null;
}

/// Scans `haystack[start..end]` forward byte-by-byte for `n1`, `n2`, or `n3`.
pub fn fwd_byte_by_byte_three(
    haystack: []const u8,
    start: usize,
    end: usize,
    n1: u8,
    n2: u8,
    n3: u8,
): usize? {
    let cur = start;
    while (cur < end) : (cur += 1) {
        const b = haystack[cur];
        if (b == n1 || b == n2 || b == n3) {
            return cur;
        }
    }
    return null;
}

/// Scans `haystack[start..end]` backward byte-by-byte for `n1`, `n2`, or `n3`.
pub fn rev_byte_by_byte_three(
    haystack: []const u8,
    start: usize,
    end: usize,
    n1: u8,
    n2: u8,
    n3: u8,
): usize? {
    let cur = end;
    while (cur > start) {
        cur -= 1;
        const b = haystack[cur];
        if (b == n1 || b == n2 || b == n3) {
            return cur;
        }
    }
    return null;
}

/// Counts occurrences of `n1` in `haystack[start..end]` byte-by-byte.
pub fn count_byte_by_byte_one(haystack: []const u8, start: usize, end: usize, n1: u8): usize {
    let hits: usize = 0;
    let cur = start;
    while (cur < end) : (cur += 1) {
        if (haystack[cur] == n1) {
            hits += 1;
        }
    }
    return hits;
}

/// Generic double-ended cursor over a haystack slice.
///
/// Mirrors Rust `memchr::arch::generic::memchr::Iter`.
/// Tracks `[cur .. end]` inside `haystack` so both forward (`next`) and reverse
/// (`next_back`) iteration report offsets relative to the original haystack start.
@[Copy, Clone, Debug]
pub struct GenericIter {
    /// Original haystack slice.
    pub haystack: []const u8,
    /// Current inclusive start offset.
    pub cur: usize,
    /// Current exclusive end offset.
    pub end: usize,

    /// Creates a new `GenericIter` covering the entire `haystack`.
    pub static fn new(haystack: []const u8): GenericIter {
        return GenericIter {
            haystack: haystack,
            cur: 0,
            end: haystack.len,
        };
    }

    /// Returns `true` if the remaining search window is empty.
    pub fn is_empty(): bool {
        return _.cur >= _.end;
    }

    /// Returns the number of unexamined bytes remaining in the window.
    pub fn remaining_len(): usize {
        if (_.cur >= _.end) {
            return 0;
        }
        return _.end - _.cur;
    }

    /// Returns the currently unexamined sub-slice `haystack[cur..end]`.
    pub fn remaining_slice(): []const u8 {
        if (_.cur >= _.end) {
            return _.haystack[0..0];
        }
        return _.haystack[_.cur.._.end];
    }

    /// Returns the `(lower, upper)` `size_hint` for remaining matches.
    pub fn size_hint_upper(): usize {
        return _.remaining_len();
    }

    /// Advances the front cursor past a match found at absolute offset `pos`.
    pub fn advance_front_to(*_, pos: usize) {
        _.cur = pos + 1;
    }

    /// Marks the iterator as exhausted from the front.
    pub fn exhaust(*_) {
        _.cur = _.end;
    }

    /// Retreats the back cursor to a match found at absolute offset `pos`.
    pub fn advance_back_to(*_, pos: usize) {
        _.end = pos;
    }
}

// ============================================================================
// SWAR `One` Searcher & `OneIter` (mirrored from `src/arch/all/memchr.rs`)
// ============================================================================

/// Finds all occurrences of a single byte in a haystack using SWAR
/// (SIMD Within A Register) word-at-a-time scanning.
///
/// Mirrors Rust `memchr::arch::all::memchr::One`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct One {
    /// Target byte value.
    s1: u8,
    /// Word with `s1` replicated across every byte lane.
    v1: usize,

    /// Number of bytes examined per iteration of the unrolled SWAR loop.
    pub const LOOP_BYTES: usize = 2 * USIZE_BYTES;

    /// Creates a new SWAR searcher that finds occurrences of `needle`.
    pub static fn new(needle: u8): One {
        return One {
            s1: needle,
            v1: splat_usize(needle),
        };
    }

    /// Fallible constructor mirror (`try_new`) for uniform generic dispatch.
    pub static fn try_new(needle: u8): One? {
        return One.new(needle);
    }

    /// Returns the target byte `s1`.
    pub fn needle1(): u8 {
        return _.s1;
    }

    /// Returns `true` if the word `chunk` contains at least one lane equal to `s1`.
    pub fn has_needle(chunk: usize): bool {
        return has_zero_byte(_.v1 ^ chunk);
    }

    /// Confirms whether a single haystack byte matches `s1`.
    pub fn confirm(haystack_byte: u8): bool {
        return _.s1 == haystack_byte;
    }

    /// Returns the first occurrence of `s1` in `haystack`, or `null` if not found.
    pub fn find(haystack: []const u8): usize? {
        return _.find_range(haystack, 0, haystack.len);
    }

    /// Returns the last occurrence of `s1` in `haystack`, or `null` if not found.
    pub fn rfind(haystack: []const u8): usize? {
        return _.rfind_range(haystack, 0, haystack.len);
    }

    /// Counts all occurrences of `s1` in `haystack`.
    pub fn count(haystack: []const u8): usize {
        return _.count_range(haystack, 0, haystack.len);
    }

    /// Searches `haystack[start..end]` forward for `s1` using 2x-unrolled SWAR words.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < USIZE_BYTES) {
            return fwd_byte_by_byte_one(haystack, start, end, _.s1);
        }

        const first_chunk = read_usize_unaligned(haystack, start);
        if (_.has_needle(first_chunk)) {
            return fwd_byte_by_byte_one(haystack, start, end, _.s1);
        }

        let cur = start + USIZE_BYTES;
        if (len <= One.LOOP_BYTES) {
            return fwd_byte_by_byte_one(haystack, cur, end, _.s1);
        }

        const loop_end = end - One.LOOP_BYTES;
        while (cur <= loop_end) {
            const a = read_usize_unaligned(haystack, cur);
            const b = read_usize_unaligned(haystack, cur + USIZE_BYTES);
            if (_.has_needle(a) || _.has_needle(b)) {
                break;
            }
            cur += One.LOOP_BYTES;
        }
        return fwd_byte_by_byte_one(haystack, cur, end, _.s1);
    }

    /// Searches `haystack[start..end]` backward for `s1` using 2x-unrolled SWAR words.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < USIZE_BYTES) {
            return rev_byte_by_byte_one(haystack, start, end, _.s1);
        }

        const tail_chunk = read_usize_unaligned(haystack, end - USIZE_BYTES);
        if (_.has_needle(tail_chunk)) {
            return rev_byte_by_byte_one(haystack, start, end, _.s1);
        }

        let cur = end - USIZE_BYTES;
        if (len <= One.LOOP_BYTES) {
            return rev_byte_by_byte_one(haystack, start, cur, _.s1);
        }

        const loop_start = start + One.LOOP_BYTES;
        while (cur >= loop_start) {
            const a = read_usize_unaligned(haystack, cur - 2 * USIZE_BYTES);
            const b = read_usize_unaligned(haystack, cur - USIZE_BYTES);
            if (_.has_needle(a) || _.has_needle(b)) {
                break;
            }
            cur -= One.LOOP_BYTES;
        }
        return rev_byte_by_byte_one(haystack, start, cur, _.s1);
    }

    /// Counts all occurrences of `s1` in `haystack[start..end]`.
    pub fn count_range(haystack: []const u8, start: usize, end: usize): usize {
        if (start >= end) {
            return 0;
        }
        let cur = start;
        let hits: usize = 0;
        while (cur + USIZE_BYTES <= end) {
            const chunk = read_usize_unaligned(haystack, cur);
            if (_.has_needle(chunk)) {
                let k: usize = 0;
                while (k < USIZE_BYTES) : (k += 1) {
                    if (haystack[cur + k] == _.s1) {
                        hits += 1;
                    }
                }
            }
            cur += USIZE_BYTES;
        }
        while (cur < end) : (cur += 1) {
            if (haystack[cur] == _.s1) {
                hits += 1;
            }
        }
        return hits;
    }

    /// Returns a double-ended iterator over all occurrences of `s1` in `haystack`.
    pub fn iter(haystack: []const u8): OneIter {
        return OneIter {
            searcher: One { s1: _.s1, v1: _.v1 },
            it: GenericIter.new(haystack),
        };
    }
}

/// Double-ended iterator over all occurrences of a single byte using SWAR `One`.
///
/// Mirrors Rust `memchr::arch::all::memchr::OneIter`.
@[Copy, Clone, Debug]
pub struct OneIter {
    /// Underlying SWAR `One` searcher.
    searcher: One,
    /// Generic slice cursor state.
    it: GenericIter,

    /// Advances the iterator forward and returns the next matching byte offset.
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

    /// Advances the iterator from the back and returns the previous matching byte offset.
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

    /// Consumes remaining elements and returns the total match count.
    pub fn count(*_): usize {
        const c = _.searcher.count_range(_.it.haystack, _.it.cur, _.it.end);
        _.it.exhaust();
        return c;
    }

    /// Returns the upper bound on remaining matches.
    pub fn size_hint_upper(): usize {
        return _.it.size_hint_upper();
    }
}

// ============================================================================
// SWAR `Two` Searcher & `TwoIter` (mirrored from `src/arch/all/memchr.rs`)
// ============================================================================

/// Finds all occurrences of either of two bytes in a haystack using SWAR scanning.
///
/// Mirrors Rust `memchr::arch::all::memchr::Two`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Two {
    /// First target byte.
    s1: u8,
    /// Second target byte.
    s2: u8,
    /// Word with `s1` replicated across every byte lane.
    v1: usize,
    /// Word with `s2` replicated across every byte lane.
    v2: usize,

    /// Number of bytes examined per iteration of the SWAR loop.
    pub const LOOP_BYTES: usize = 2 * USIZE_BYTES;

    /// Creates a new SWAR searcher that finds occurrences of `n1` or `n2`.
    pub static fn new(n1: u8, n2: u8): Two {
        return Two {
            s1: n1,
            s2: n2,
            v1: splat_usize(n1),
            v2: splat_usize(n2),
        };
    }

    /// Fallible constructor mirror (`try_new`) for uniform generic dispatch.
    pub static fn try_new(n1: u8, n2: u8): Two? {
        return Two.new(n1, n2);
    }

    /// Returns the first target byte.
    pub fn needle1(): u8 {
        return _.s1;
    }

    /// Returns the second target byte.
    pub fn needle2(): u8 {
        return _.s2;
    }

    /// Returns `true` if `chunk` contains `s1` or `s2` in any lane.
    pub fn has_needle(chunk: usize): bool {
        return has_zero_byte(_.v1 ^ chunk) || has_zero_byte(_.v2 ^ chunk);
    }

    /// Confirms whether `haystack_byte` equals `s1` or `s2`.
    pub fn confirm(haystack_byte: u8): bool {
        return _.s1 == haystack_byte || _.s2 == haystack_byte;
    }

    /// Returns the first occurrence of `s1` or `s2` in `haystack`, or `null`.
    pub fn find(haystack: []const u8): usize? {
        return _.find_range(haystack, 0, haystack.len);
    }

    /// Returns the last occurrence of `s1` or `s2` in `haystack`, or `null`.
    pub fn rfind(haystack: []const u8): usize? {
        return _.rfind_range(haystack, 0, haystack.len);
    }

    /// Searches `haystack[start..end]` forward for `s1` or `s2` using SWAR words.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < USIZE_BYTES) {
            return fwd_byte_by_byte_two(haystack, start, end, _.s1, _.s2);
        }

        const first_chunk = read_usize_unaligned(haystack, start);
        if (_.has_needle(first_chunk)) {
            return fwd_byte_by_byte_two(haystack, start, end, _.s1, _.s2);
        }

        let cur = start + USIZE_BYTES;
        if (len <= Two.LOOP_BYTES) {
            return fwd_byte_by_byte_two(haystack, cur, end, _.s1, _.s2);
        }

        const loop_end = end - Two.LOOP_BYTES;
        while (cur <= loop_end) {
            const a = read_usize_unaligned(haystack, cur);
            const b = read_usize_unaligned(haystack, cur + USIZE_BYTES);
            if (_.has_needle(a) || _.has_needle(b)) {
                break;
            }
            cur += Two.LOOP_BYTES;
        }
        return fwd_byte_by_byte_two(haystack, cur, end, _.s1, _.s2);
    }

    /// Searches `haystack[start..end]` backward for `s1` or `s2` using SWAR words.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < USIZE_BYTES) {
            return rev_byte_by_byte_two(haystack, start, end, _.s1, _.s2);
        }

        const tail_chunk = read_usize_unaligned(haystack, end - USIZE_BYTES);
        if (_.has_needle(tail_chunk)) {
            return rev_byte_by_byte_two(haystack, start, end, _.s1, _.s2);
        }

        let cur = end - USIZE_BYTES;
        if (len <= Two.LOOP_BYTES) {
            return rev_byte_by_byte_two(haystack, start, cur, _.s1, _.s2);
        }

        const loop_start = start + Two.LOOP_BYTES;
        while (cur >= loop_start) {
            const a = read_usize_unaligned(haystack, cur - 2 * USIZE_BYTES);
            const b = read_usize_unaligned(haystack, cur - USIZE_BYTES);
            if (_.has_needle(a) || _.has_needle(b)) {
                break;
            }
            cur -= Two.LOOP_BYTES;
        }
        return rev_byte_by_byte_two(haystack, start, cur, _.s1, _.s2);
    }

    /// Returns a double-ended iterator over all occurrences of `s1` or `s2` in `haystack`.
    pub fn iter(haystack: []const u8): TwoIter {
        return TwoIter {
            searcher: Two { s1: _.s1, s2: _.s2, v1: _.v1, v2: _.v2 },
            it: GenericIter.new(haystack),
        };
    }
}

/// Double-ended iterator over all occurrences of two bytes using SWAR `Two`.
///
/// Mirrors Rust `memchr::arch::all::memchr::TwoIter`.
@[Copy, Clone, Debug]
pub struct TwoIter {
    /// Underlying SWAR `Two` searcher.
    searcher: Two,
    /// Generic slice cursor state.
    it: GenericIter,

    /// Advances forward and returns the next matching byte offset.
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

    /// Advances backward and returns the previous matching byte offset.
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

    /// Returns the upper bound on remaining matches.
    pub fn size_hint_upper(): usize {
        return _.it.size_hint_upper();
    }
}

// ============================================================================
// SWAR `Three` Searcher & `ThreeIter` (mirrored from `src/arch/all/memchr.rs`)
// ============================================================================

/// Finds all occurrences of any of three bytes in a haystack using SWAR scanning.
///
/// Mirrors Rust `memchr::arch::all::memchr::Three`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Three {
    /// First target byte.
    s1: u8,
    /// Second target byte.
    s2: u8,
    /// Third target byte.
    s3: u8,
    /// Word with `s1` replicated across every byte lane.
    v1: usize,
    /// Word with `s2` replicated across every byte lane.
    v2: usize,
    /// Word with `s3` replicated across every byte lane.
    v3: usize,

    /// Number of bytes examined per iteration of the SWAR loop.
    pub const LOOP_BYTES: usize = 2 * USIZE_BYTES;

    /// Creates a new SWAR searcher that finds occurrences of `n1`, `n2`, or `n3`.
    pub static fn new(n1: u8, n2: u8, n3: u8): Three {
        return Three {
            s1: n1,
            s2: n2,
            s3: n3,
            v1: splat_usize(n1),
            v2: splat_usize(n2),
            v3: splat_usize(n3),
        };
    }

    /// Fallible constructor mirror (`try_new`) for uniform generic dispatch.
    pub static fn try_new(n1: u8, n2: u8, n3: u8): Three? {
        return Three.new(n1, n2, n3);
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

    /// Returns `true` if `chunk` contains `s1`, `s2`, or `s3` in any lane.
    pub fn has_needle(chunk: usize): bool {
        return has_zero_byte(_.v1 ^ chunk) || has_zero_byte(_.v2 ^ chunk) || has_zero_byte(_.v3 ^ chunk);
    }

    /// Confirms whether `haystack_byte` equals `s1`, `s2`, or `s3`.
    pub fn confirm(haystack_byte: u8): bool {
        return _.s1 == haystack_byte || _.s2 == haystack_byte || _.s3 == haystack_byte;
    }

    /// Returns the first occurrence of `s1`, `s2`, or `s3` in `haystack`, or `null`.
    pub fn find(haystack: []const u8): usize? {
        return _.find_range(haystack, 0, haystack.len);
    }

    /// Returns the last occurrence of `s1`, `s2`, or `s3` in `haystack`, or `null`.
    pub fn rfind(haystack: []const u8): usize? {
        return _.rfind_range(haystack, 0, haystack.len);
    }

    /// Searches `haystack[start..end]` forward for `s1`, `s2`, or `s3` using SWAR words.
    pub fn find_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < USIZE_BYTES) {
            return fwd_byte_by_byte_three(haystack, start, end, _.s1, _.s2, _.s3);
        }

        const first_chunk = read_usize_unaligned(haystack, start);
        if (_.has_needle(first_chunk)) {
            return fwd_byte_by_byte_three(haystack, start, end, _.s1, _.s2, _.s3);
        }

        let cur = start + USIZE_BYTES;
        if (len <= Three.LOOP_BYTES) {
            return fwd_byte_by_byte_three(haystack, cur, end, _.s1, _.s2, _.s3);
        }

        const loop_end = end - Three.LOOP_BYTES;
        while (cur <= loop_end) {
            const a = read_usize_unaligned(haystack, cur);
            const b = read_usize_unaligned(haystack, cur + USIZE_BYTES);
            if (_.has_needle(a) || _.has_needle(b)) {
                break;
            }
            cur += Three.LOOP_BYTES;
        }
        return fwd_byte_by_byte_three(haystack, cur, end, _.s1, _.s2, _.s3);
    }

    /// Searches `haystack[start..end]` backward for `s1`, `s2`, or `s3` using SWAR words.
    pub fn rfind_range(haystack: []const u8, start: usize, end: usize): usize? {
        if (start >= end) {
            return null;
        }
        const len = end - start;
        if (len < USIZE_BYTES) {
            return rev_byte_by_byte_three(haystack, start, end, _.s1, _.s2, _.s3);
        }

        const tail_chunk = read_usize_unaligned(haystack, end - USIZE_BYTES);
        if (_.has_needle(tail_chunk)) {
            return rev_byte_by_byte_three(haystack, start, end, _.s1, _.s2, _.s3);
        }

        let cur = end - USIZE_BYTES;
        if (len <= Three.LOOP_BYTES) {
            return rev_byte_by_byte_three(haystack, start, cur, _.s1, _.s2, _.s3);
        }

        const loop_start = start + Three.LOOP_BYTES;
        while (cur >= loop_start) {
            const a = read_usize_unaligned(haystack, cur - 2 * USIZE_BYTES);
            const b = read_usize_unaligned(haystack, cur - USIZE_BYTES);
            if (_.has_needle(a) || _.has_needle(b)) {
                break;
            }
            cur -= Three.LOOP_BYTES;
        }
        return rev_byte_by_byte_three(haystack, start, cur, _.s1, _.s2, _.s3);
    }

    /// Returns a double-ended iterator over all occurrences of `s1`, `s2`, or `s3` in `haystack`.
    pub fn iter(haystack: []const u8): ThreeIter {
        return ThreeIter {
            searcher: Three {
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

/// Double-ended iterator over all occurrences of three bytes using SWAR `Three`.
///
/// Mirrors Rust `memchr::arch::all::memchr::ThreeIter`.
@[Copy, Clone, Debug]
pub struct ThreeIter {
    /// Underlying SWAR `Three` searcher.
    searcher: Three,
    /// Generic slice cursor state.
    it: GenericIter,

    /// Advances forward and returns the next matching byte offset.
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

    /// Advances backward and returns the previous matching byte offset.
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

    /// Returns the upper bound on remaining matches.
    pub fn size_hint_upper(): usize {
        return _.it.size_hint_upper();
    }
}

/// Returns whether 64-bit SWAR word optimization is active.
@cfg(FEATURE_SWAR_64)
pub fn swar_word_bytes(): usize {
    return USIZE_BYTES;
}
