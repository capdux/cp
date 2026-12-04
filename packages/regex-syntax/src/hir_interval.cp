// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Generic interval set algebra (`Interval`, `Bound`, `IntervalSet`).
///
/// Provides canonical sorted, non-overlapping, non-adjacent interval sets for
/// both `u8` byte ranges (`ClassBytes`) and `u32` Unicode scalar ranges (`ClassUnicode`),
/// supporting `union`, `intersect`, `difference`, `symmetricDifference`, and `negate`.
/// 1:1 port of upstream `regex_syntax::hir::interval`.

/// A trait representing a discrete, bounded, totally ordered interval endpoint.
///
/// Implemented for `u8` (byte bounds) and `u32` (Unicode scalar value bounds,
/// skipping surrogate codepoints `0xD800..=0xDFFF`).
pub trait Bound {
    /// Returns the minimum valid value of this bound domain.
    fn minValue(): u32;
    /// Returns the maximum valid value of this bound domain.
    fn maxValue(): u32;
    /// Converts this bound to a `u32` scalar for generic comparisons.
    fn asU32(): u32;
    /// Returns the next valid bound strictly greater than `self`, or `null` at `maxValue()`.
    fn increment(): u32?;
    /// Returns the previous valid bound strictly less than `self`, or `null` at `minValue()`.
    fn decrement(): u32?;
}

/// A trait representing a closed, inclusive interval `[lower, upper]` over a `Bound` domain.
pub trait Interval {
    /// Returns the inclusive lower bound as `u32`.
    fn lower(): u32;
    /// Returns the inclusive upper bound as `u32`.
    fn upper(): u32;
    /// Sets the inclusive lower bound.
    fn setLower(*_, bound: u32);
    /// Sets the inclusive upper bound.
    fn setUpper(*_, bound: u32);
    /// Returns `true` if this interval overlaps or is adjacent to `other`.
    fn isContiguous(other_lo: u32, other_hi: u32): bool;
    /// Returns `true` if `self` and `other` intersect (share at least one element).
    fn isIntersectionEmpty(other_lo: u32, other_hi: u32): bool;
    /// Returns `true` if `self` is a subset of `[other_lo, other_hi]`.
    fn isSubset(other_lo: u32, other_hi: u32): bool;
}

/// Byte bound wrapper implementing `Bound` for `0x00..=0xFF`.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct ByteBound {
    /// Raw byte value.
    pub value: u8,
}

impl Bound for ByteBound {
    fn minValue(): u32 { return 0; }
    fn maxValue(): u32 { return 0xFF; }
    fn asU32(): u32 { return _.value as u32; }
    fn increment(): u32? {
        if (_.value == 0xFF) { return null; }
        return (_.value as u32) + 1;
    }
    fn decrement(): u32? {
        if (_.value == 0) { return null; }
        return (_.value as u32) - 1;
    }
}

/// Unicode scalar value bound wrapper implementing `Bound` for `0x0000..=0x10FFFF` (excluding surrogates).
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct UnicodeBound {
    /// Unicode scalar value.
    pub value: u32,
}

impl Bound for UnicodeBound {
    fn minValue(): u32 { return 0; }
    fn maxValue(): u32 { return 0x10FFFF; }
    fn asU32(): u32 { return _.value; }
    fn increment(): u32? {
        if (_.value == 0x10FFFF) { return null; }
        if (_.value == 0xD7FF) { return 0xE000; }
        return _.value + 1;
    }
    fn decrement(): u32? {
        if (_.value == 0) { return null; }
        if (_.value == 0xE000) { return 0xD7FF; }
        return _.value - 1;
    }
}

/// A generic closed interval `[start, end]` over `u32` (used for both byte and Unicode interval sets).
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct GenericInterval {
    /// Inclusive lower bound.
    pub start: u32,
    /// Inclusive upper bound.
    pub end: u32,

    /// Creates a new `GenericInterval`, normalizing `start <= end`.
    pub static fn new(a: u32, b: u32): GenericInterval {
        if (a <= b) {
            return GenericInterval { start: a, end: b };
        }
        return GenericInterval { start: b, end: a };
    }

    /// Returns the number of elements in `[start, end]`.
    pub fn len(): u32 {
        return (_.end - _.start) + 1;
    }
}

impl Interval for GenericInterval {
    fn lower(): u32 { return _.start; }
    fn upper(): u32 { return _.end; }
    fn setLower(*_, bound: u32) { _.start = bound; }
    fn setUpper(*_, bound: u32) { _.end = bound; }
    fn isContiguous(other_lo: u32, other_hi: u32): bool {
        let lo1 = _.start;
        let hi1 = _.end;
        let lo2 = other_lo;
        let hi2 = other_hi;
        // Overlaps or adjacent (including surrogate gap 0xD7FF..0xE000)
        if (hi1 + 1 >= lo2 && hi2 + 1 >= lo1) {
            return true;
        }
        return false;
    }
    fn isIntersectionEmpty(other_lo: u32, other_hi: u32): bool {
        return _.end < other_lo || other_hi < _.start;
    }
    fn isSubset(other_lo: u32, other_hi: u32): bool {
        return _.start >= other_lo && _.end <= other_hi;
    }
}

/// Increments a bound within `[0, max_val]`, skipping Unicode surrogates when `skip_surrogates` is `true`.
pub fn boundInc(v: u32, max_val: u32, skip_surrogates: bool): u32? {
    if (v >= max_val) { return null; }
    if (skip_surrogates && v == 0xD7FF) { return 0xE000; }
    return v + 1;
}

/// Decrements a bound within `[0, max_val]`, skipping Unicode surrogates when `skip_surrogates` is `true`.
pub fn boundDec(v: u32, skip_surrogates: bool): u32? {
    if (v == 0) { return null; }
    if (skip_surrogates && v == 0xE000) { return 0xD7FF; }
    return v - 1;
}

/// Fixed-capacity canonical interval set supporting full Boolean set algebra.
///
/// Maintains sorted, non-overlapping, non-adjacent intervals in `ranges[0..len]`.
pub struct IntervalSet {
    /// Sorted canonical intervals.
    pub ranges: [256]GenericInterval,
    /// Number of active intervals.
    pub len: usize,
    /// Domain maximum (`0xFF` for bytes, `0x10FFFF` for Unicode scalars).
    pub max_val: u32,
    /// Whether to skip surrogate codepoints `0xD800..=0xDFFF`.
    pub skip_surrogates: bool,

    /// Creates an empty `IntervalSet` for the given domain.
    pub static fn new(max_val: u32, skip_surrogates: bool): IntervalSet {
        let z = GenericInterval { start: 0, end: 0 };
        return IntervalSet {
            ranges: [z; 256],
            len: 0,
            max_val: max_val,
            skip_surrogates: skip_surrogates,
        };
    }

    /// Returns a slice of all canonical intervals in this set.
    pub fn intervals(): []const GenericInterval {
        return _.ranges[0.._.len];
    }

    /// Returns `true` if this set contains no intervals.
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Returns the minimum element in this set, or `null` if empty.
    pub fn minimum(): u32? {
        if (_.len == 0) { return null; }
        return _.ranges[0].start;
    }

    /// Returns the maximum element in this set, or `null` if empty.
    pub fn maximum(): u32? {
        if (_.len == 0) { return null; }
        return _.ranges[_.len - 1].end;
    }

    /// Clears all intervals from this set.
    pub fn clear(*_) {
        _.len = 0;
    }

    /// Pushes a single interval into this set and re-canonicalizes.
    pub fn push(*_, interval: GenericInterval) {
        if (_.len < 256) {
            _.ranges[_.len] = interval;
            _.len = _.len + 1;
            _.canonicalize();
        }
    }

    /// Returns `true` if `ranges[0..len]` is already sorted, disjoint, and non-adjacent.
    pub fn isCanonical(): bool {
        if (_.len <= 1) { return true; }
        let i: usize = 1;
        while (i < _.len) {
            let prev = _.ranges[i - 1];
            let cur = _.ranges[i];
            if (prev.end >= cur.start) { return false; }
            let next_after = boundInc(prev.end, _.max_val, _.skip_surrogates);
            if (next_after != null && next_after.? == cur.start) { return false; }
            i = i + 1;
        }
        return true;
    }

    /// Sorts and merges overlapping or adjacent intervals in place.
    pub fn canonicalize(*_) {
        if (_.len <= 1 || _.isCanonical()) {
            return;
        }
        // Insertion sort (small N, fast on nearly-sorted inputs)
        let i: usize = 1;
        while (i < _.len) {
            let key = _.ranges[i];
            let j = i;
            while (j > 0 && (_.ranges[j - 1].start > key.start || (_.ranges[j - 1].start == key.start && _.ranges[j - 1].end > key.end))) {
                _.ranges[j] = _.ranges[j - 1];
                j = j - 1;
            }
            _.ranges[j] = key;
            i = i + 1;
        }
        // Merge contiguous/overlapping intervals
        let write_idx: usize = 0;
        let k: usize = 1;
        while (k < _.len) {
            let prev = _.ranges[write_idx];
            let cur = _.ranges[k];
            let next_after = boundInc(prev.end, _.max_val, _.skip_surrogates);
            let contiguous = cur.start <= prev.end || (next_after != null && next_after.? >= cur.start);
            if (contiguous) {
                if (cur.end > prev.end) {
                    _.ranges[write_idx].end = cur.end;
                }
            } else {
                write_idx = write_idx + 1;
                _.ranges[write_idx] = cur;
            }
            k = k + 1;
        }
        _.len = write_idx + 1;
    }

    /// Unions `other` into `self` in place.
    pub fn unionWith(*_, other: IntervalSet) {
        let i: usize = 0;
        while (i < other.len && _.len < 256) {
            _.ranges[_.len] = other.ranges[i];
            _.len = _.len + 1;
            i = i + 1;
        }
        _.canonicalize();
    }

    /// Negates (complements) this interval set within `[0, max_val]` in place.
    pub fn negate(*_) {
        if (_.len == 0) {
            if (_.skip_surrogates && _.max_val > 0xDFFF) {
                _.ranges[0] = GenericInterval { start: 0, end: 0xD7FF };
                _.ranges[1] = GenericInterval { start: 0xE000, end: _.max_val };
                _.len = 2;
            } else {
                _.ranges[0] = GenericInterval { start: 0, end: _.max_val };
                _.len = 1;
            }
            return;
        }
        let z = GenericInterval { start: 0, end: 0 };
        let out: [256]GenericInterval = [z; 256];
        let out_len: usize = 0;
        let cur_lo: u32 = 0;
        let done = false;

        let i: usize = 0;
        while (i < _.len) {
            let r = _.ranges[i];
            if (r.start > cur_lo) {
                let hi = boundDec(r.start, _.skip_surrogates);
                if (hi != null && hi.? >= cur_lo && out_len < 256) {
                    out[out_len] = GenericInterval { start: cur_lo, end: hi.? };
                    out_len = out_len + 1;
                }
            }
            let next_lo = boundInc(r.end, _.max_val, _.skip_surrogates);
            if (next_lo == null) {
                done = true;
                break;
            }
            cur_lo = next_lo.?;
            i = i + 1;
        }
        if (!done && cur_lo <= _.max_val && out_len < 256) {
            out[out_len] = GenericInterval { start: cur_lo, end: _.max_val };
            out_len = out_len + 1;
        }
        let k: usize = 0;
        while (k < out_len) {
            _.ranges[k] = out[k];
            k = k + 1;
        }
        _.len = out_len;
        _.canonicalize();
    }

    /// Intersects `self` with `other` in place.
    pub fn intersect(*_, other: IntervalSet) {
        let z = GenericInterval { start: 0, end: 0 };
        let out: [256]GenericInterval = [z; 256];
        let out_len: usize = 0;
        let i: usize = 0;
        let j: usize = 0;
        while (i < _.len && j < other.len) {
            let a = _.ranges[i];
            let b = other.ranges[j];
            let lo = if (a.start > b.start) a.start else b.start;
            let hi = if (a.end < b.end) a.end else b.end;
            if (lo <= hi && out_len < 256) {
                out[out_len] = GenericInterval { start: lo, end: hi };
                out_len = out_len + 1;
            }
            if (a.end < b.end) {
                i = i + 1;
            } else {
                j = j + 1;
            }
        }
        let k: usize = 0;
        while (k < out_len) {
            _.ranges[k] = out[k];
            k = k + 1;
        }
        _.len = out_len;
    }

    /// Clones another `IntervalSet` into a fresh mutable value.
    pub static fn cloneFrom(src: IntervalSet): IntervalSet {
        let out = IntervalSet.new(src.max_val, src.skip_surrogates);
        let i: usize = 0;
        while (i < src.len) {
            out.ranges[i] = src.ranges[i];
            i = i + 1;
        }
        out.len = src.len;
        return out;
    }

    /// Subtracts `other` from `self` (`self \ other`) in place.
    pub fn difference(*_, other: IntervalSet) {
        let inv = IntervalSet.cloneFrom(other);
        inv.negate();
        _.intersect(inv);
    }

    /// Computes symmetric difference (`(self \ other) U (other \ self)`) in place.
    pub fn symmetricDifference(*_, other: IntervalSet) {
        let a_minus_b = IntervalSet.cloneFrom(*_);
        a_minus_b.difference(other);
        let b_minus_a = IntervalSet.cloneFrom(other);
        b_minus_a.difference(*_);
        a_minus_b.unionWith(b_minus_a);
        *_ = a_minus_b;
    }

    /// Returns `true` if `cp` is contained in any interval of this set.
    pub fn contains(cp: u32): bool {
        let lo: usize = 0;
        let hi: usize = _.len;
        while (lo < hi) {
            let mid = lo + (hi - lo) / 2;
            let r = _.ranges[mid];
            if (cp < r.start) {
                hi = mid;
            } else if (cp > r.end) {
                lo = mid + 1;
            } else {
                return true;
            }
        }
        return false;
    }

    /// Returns `true` if every element of `self` is also contained in `other`.
    pub fn isSubsetOf(other: IntervalSet): bool {
        if (_.len == 0) { return true; }
        if (other.len == 0) { return false; }
        let i: usize = 0;
        let j: usize = 0;
        while (i < _.len) {
            let a = _.ranges[i];
            while (j < other.len && other.ranges[j].end < a.start) {
                j = j + 1;
            }
            if (j >= other.len) { return false; }
            let b = other.ranges[j];
            if (a.start < b.start || a.end > b.end) {
                return false;
            }
            i = i + 1;
        }
        return true;
    }

    /// Returns `true` if `self` and `other` share no elements.
    pub fn isDisjointFrom(other: IntervalSet): bool {
        let i: usize = 0;
        let j: usize = 0;
        while (i < _.len && j < other.len) {
            let a = _.ranges[i];
            let b = other.ranges[j];
            if (a.end < b.start) {
                i = i + 1;
            } else if (b.end < a.start) {
                j = j + 1;
            } else {
                return false;
            }
        }
        return true;
    }

    /// Returns the total number of distinct elements covered by all intervals in this set.
    pub fn elementCount(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.len) {
            let r = _.ranges[i];
            let span_len = ((r.end - r.start) as u64) + 1;
            if (_.skip_surrogates && r.start <= 0xD7FF && r.end >= 0xE000) {
                total = total + (span_len - 0x800);
            } else {
                total = total + span_len;
            }
            i = i + 1;
        }
        return total;
    }

    /// Returns an iterator over all canonical `GenericInterval` ranges in this set.
    pub fn iter(*_): IntervalSetIter {
        return IntervalSetIter { set: IntervalSet.cloneFrom(*_), idx: 0 };
    }

    /// Returns an iterator over every individual scalar value in this set.
    pub fn iterElements(*_): IntervalSetElementIter {
        return IntervalSetElementIter {
            set: IntervalSet.cloneFrom(*_),
            range_idx: 0,
            cur_val: 0,
            started: false,
        };
    }
}

/// An iterator over canonical `GenericInterval` ranges of an `IntervalSet`.
pub struct IntervalSetIter {
    /// Snapshot of the interval set.
    pub set: IntervalSet,
    /// Current interval index.
    pub idx: usize,

    /// Advances the iterator and returns the next `GenericInterval`, or `null`.
    pub fn next(*_): GenericInterval? {
        if (_.idx >= _.set.len) {
            return null;
        }
        let r = _.set.ranges[_.idx];
        _.idx = _.idx + 1;
        return r;
    }
}

/// An iterator over every individual element in an `IntervalSet`.
pub struct IntervalSetElementIter {
    /// Snapshot of the interval set.
    pub set: IntervalSet,
    /// Current range index.
    pub range_idx: usize,
    /// Current element within the active range.
    pub cur_val: u32,
    /// Whether iteration has begun on `range_idx`.
    pub started: bool,

    /// Advances the iterator and returns the next element, or `null` when exhausted.
    pub fn next(*_): u32? {
        while (_.range_idx < _.set.len) {
            let r = _.set.ranges[_.range_idx];
            if (!_.started) {
                _.cur_val = r.start;
                _.started = true;
            }
            if (_.cur_val <= r.end) {
                let out = _.cur_val;
                let nxt = boundInc(_.cur_val, _.set.max_val, _.set.skip_surrogates);
                if (nxt == null || nxt.? > r.end) {
                    _.range_idx = _.range_idx + 1;
                    _.started = false;
                } else {
                    _.cur_val = nxt.?;
                }
                return out;
            }
            _.range_idx = _.range_idx + 1;
            _.started = false;
        }
        return null;
    }
}

/// Computes the union of two `IntervalSet`s without mutating either input.
pub fn intervalSetUnion(a: IntervalSet, b: IntervalSet): IntervalSet {
    let out = IntervalSet.cloneFrom(a);
    out.unionWith(b);
    return out;
}

/// Computes the intersection of two `IntervalSet`s without mutating either input.
pub fn intervalSetIntersect(a: IntervalSet, b: IntervalSet): IntervalSet {
    let out = IntervalSet.cloneFrom(a);
    out.intersect(b);
    return out;
}

/// Computes the difference `a \ b` without mutating either input.
pub fn intervalSetDifference(a: IntervalSet, b: IntervalSet): IntervalSet {
    let out = IntervalSet.cloneFrom(a);
    out.difference(b);
    return out;
}

/// Computes the symmetric difference `a Δ b` without mutating either input.
pub fn intervalSetSymmetricDifference(a: IntervalSet, b: IntervalSet): IntervalSet {
    let out = IntervalSet.cloneFrom(a);
    out.symmetricDifference(b);
    return out;
}

/// Computes the complement of `a` without mutating `a`.
pub fn intervalSetNegate(a: IntervalSet): IntervalSet {
    let out = IntervalSet.cloneFrom(a);
    out.negate();
    return out;
}
