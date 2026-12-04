// Source: crates.io/smallvec (smallvec-1.15.1/src/lib.rs)
// Iterators: `Drain*`, `DrainFilter*`, `IntoIter*`, and `SmallVecIter*` matching Rust `smallvec`.

import {
    SMALLVEC_U64_CAP,
    SMALLVEC_U8_CAP,
    SMALLVEC_U32_CAP,
    SMALLVEC_I64_CAP,
    SMALLVEC_F64_CAP,
    SmallPopU64,
    SmallPopU8,
    SmallPopU32,
    SmallPopI64,
    SmallPopF64,
    SizeHint,
    IndexRange,
} from "./types.cp";

import {
    SmallVecU64,
    SmallVecU8,
} from "./vec_core.cp";

import {
    SmallVecU32,
    SmallVecI64,
    SmallVecF64,
} from "./vec_numeric.cp";

// ============================================================================
// `DrainU64` — Draining Double-Ended Iterator (`smallvec::Drain<'a, [u64; 64]>`)
// ============================================================================

/// An iterator that removes a specified range from a `SmallVecU64` and yields
/// the removed items by value from either end.
///
/// Mirrors `smallvec::Drain<'a, T>` (`smallvec-1.15.1/src/lib.rs:351`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DrainU64 {
    drained: SmallVecU64,
    front: usize,
    back: usize,
    tail_start: usize,
    tail_len: usize,

    /// Drains the half-open range `range` from `vec`, immediately shifting the
    /// untouched tail into place and returning an iterator over the removed items.
    pub static fn fromRange(vec: *SmallVecU64, range: IndexRange): DrainU64 {
        let out = SmallVecU64.new();
        if (!range.valid || range.end > vec.len()) {
            return DrainU64 {
                drained: out,
                front: 0,
                back: 0,
                tail_start: vec.len(),
                tail_len: 0,
            };
        }
        const orig_len = vec.len();
        const start = range.start;
        const end = range.end;
        const count = end - start;

        let i: usize = 0;
        while (i < count) {
            const item = vec.get(start + i);
            if (item.ok) {
                * = out.push(item.value);
            }
            i = i + 1;
        }

        // Compact remaining tail [end..orig_len) into [start..)
        const tail_len = orig_len - end;
        let t: usize = 0;
        while (t < tail_len) {
            const tv = vec.get(end + t);
            if (tv.ok) {
                * = vec.set(start + t, tv.value);
            }
            t = t + 1;
        }
        vec.setLen(start + tail_len);

        return DrainU64 {
            drained: out,
            front: 0,
            back: count,
            tail_start: end,
            tail_len: tail_len,
        };
    }

    /// Yields the next drained element from the front (`Iterator::next`).
    pub fn next(*_): SmallPopU64 {
        if (_.front >= _.back) { return SmallPopU64.none(); }
        const val = _.drained.get(_.front);
        _.front = _.front + 1;
        return val;
    }

    /// Yields the next drained element from the back (`DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): SmallPopU64 {
        if (_.front >= _.back) { return SmallPopU64.none(); }
        _.back = _.back - 1;
        return _.drained.get(_.back);
    }

    /// Returns exact remaining element count (`ExactSizeIterator::len`).
    pub fn len(): usize {
        if (_.back < _.front) { return 0; }
        return _.back - _.front;
    }

    /// Returns `true` if no drained elements remain.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Returns exact size bounds (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }

    /// Collects all remaining drained elements into a `SmallVecU64`.
    pub fn collectAll(*_): SmallVecU64 {
        let res = SmallVecU64.new();
        while (_.front < _.back) {
            const item = _.drained.get(_.front);
            if (item.ok) {
                * = res.push(item.value);
            }
            _.front = _.front + 1;
        }
        return res;
    }
}

// ============================================================================
// `DrainU8` — Draining Double-Ended Iterator (`smallvec::Drain<'a, [u8; 256]>`)
// ============================================================================

/// Draining double-ended iterator over a removed byte range of `SmallVecU8`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DrainU8 {
    drained: SmallVecU8,
    front: usize,
    back: usize,
    tail_start: usize,
    tail_len: usize,

    /// Drains `range` from `vec`, shifting the untouched tail into place.
    pub static fn fromRange(vec: *SmallVecU8, range: IndexRange): DrainU8 {
        let out = SmallVecU8.new();
        if (!range.valid || range.end > vec.len()) {
            return DrainU8 {
                drained: out,
                front: 0,
                back: 0,
                tail_start: vec.len(),
                tail_len: 0,
            };
        }
        const orig_len = vec.len();
        const start = range.start;
        const end = range.end;
        const count = end - start;

        let i: usize = 0;
        while (i < count) {
            const item = vec.get(start + i);
            if (item.ok) {
                * = out.push(item.value);
            }
            i = i + 1;
        }

        const tail_len = orig_len - end;
        let t: usize = 0;
        while (t < tail_len) {
            const tv = vec.get(end + t);
            if (tv.ok) {
                * = vec.set(start + t, tv.value);
            }
            t = t + 1;
        }
        vec.setLen(start + tail_len);

        return DrainU8 {
            drained: out,
            front: 0,
            back: count,
            tail_start: end,
            tail_len: tail_len,
        };
    }

    /// Yields the next element from the front (`Iterator::next`).
    pub fn next(*_): SmallPopU8 {
        if (_.front >= _.back) { return SmallPopU8.none(); }
        const val = _.drained.get(_.front);
        _.front = _.front + 1;
        return val;
    }

    /// Yields the next element from the back (`DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): SmallPopU8 {
        if (_.front >= _.back) { return SmallPopU8.none(); }
        _.back = _.back - 1;
        return _.drained.get(_.back);
    }

    /// Returns the number of elements currently stored in the vector.
    pub fn len(): usize {
        if (_.back < _.front) { return 0; }
        return _.back - _.front;
    }

    /// Returns `true` if the vector contains no elements.
    pub fn isEmpty(): bool { return _.front >= _.back; }
    /// Returns exact remaining size bounds (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint { return SizeHint.exact(_.len()); }

    /// Collects all remaining drained elements into a new vector.
    pub fn collectAll(*_): SmallVecU8 {
        let res = SmallVecU8.new();
        while (_.front < _.back) {
            const item = _.drained.get(_.front);
            if (item.ok) {
                * = res.push(item.value);
            }
            _.front = _.front + 1;
        }
        return res;
    }
}

// ============================================================================
// `DrainU32` — Draining Double-Ended Iterator (`smallvec::Drain<'a, [u32; 64]>`)
// ============================================================================

/// Draining double-ended iterator over a removed range of `SmallVecU32`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DrainU32 {
    drained: SmallVecU32,
    front: usize,
    back: usize,

    /// Drains `range` from `vec`, shifting the untouched tail into place.
    pub static fn fromRange(vec: *SmallVecU32, range: IndexRange): DrainU32 {
        let out = SmallVecU32.new();
        if (!range.valid || range.end > vec.len()) {
            return DrainU32 { drained: out, front: 0, back: 0 };
        }
        const orig_len = vec.len();
        const start = range.start;
        const end = range.end;
        const count = end - start;

        let i: usize = 0;
        while (i < count) {
            const item = vec.get(start + i);
            if (item.ok) { * = out.push(item.value); }
            i = i + 1;
        }

        const tail_len = orig_len - end;
        let t: usize = 0;
        while (t < tail_len) {
            const tv = vec.get(end + t);
            if (tv.ok) { * = vec.set(start + t, tv.value); }
            t = t + 1;
        }
        vec.setLen(start + tail_len);

        return DrainU32 { drained: out, front: 0, back: count };
    }

    /// Yields the next element from the front (`Iterator::next`).
    pub fn next(*_): SmallPopU32 {
        if (_.front >= _.back) { return SmallPopU32.none(); }
        const val = _.drained.get(_.front);
        _.front = _.front + 1;
        return val;
    }

    /// Yields the next element from the back (`DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): SmallPopU32 {
        if (_.front >= _.back) { return SmallPopU32.none(); }
        _.back = _.back - 1;
        return _.drained.get(_.back);
    }

    /// Returns the number of elements currently stored in the vector.
    pub fn len(): usize {
        if (_.back < _.front) { return 0; }
        return _.back - _.front;
    }

    /// Returns `true` if the vector contains no elements.
    pub fn isEmpty(): bool { return _.front >= _.back; }
    /// Returns exact remaining size bounds (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint { return SizeHint.exact(_.len()); }
}

// ============================================================================
// `DrainFilterU64` & `DrainFilterU8` (`smallvec::DrainFilter` + `keep_rest`)
// ============================================================================

/// Predicate-driven draining iterator over `SmallVecU64`.
///
/// Mirrors `smallvec::DrainFilter<'a, T, F>` (`smallvec-1.15.1/src/lib.rs:435`)
/// including `keepRest` (`drain_keep_rest` feature, lines 560-619).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DrainFilterU64 {
    /// Index of the next item to inspect.
    pub idx: usize,
    /// Number of items removed so far.
    pub del: usize,
    /// Original length of the source vector prior to draining.
    pub old_len: usize,

    /// Initializes a `DrainFilterU64` cursor for a vector of length `old_len`.
    pub static fn new(old_len: usize): DrainFilterU64 {
        return DrainFilterU64 { idx: 0, del: 0, old_len: old_len };
    }

    /// Advances the filter over `vec` using predicate `pred`, returning the next
    /// removed element or `SmallPopU64.none()` when exhausted.
    pub fn nextWith(*_, vec: *SmallVecU64, pred: fn(u64): bool): SmallPopU64 {
        while (_.idx < _.old_len) {
            const i = _.idx;
            const elem = vec.get(i);
            _.idx = _.idx + 1;
            if (!elem.ok) {
                return SmallPopU64.none();
            }
            if (pred(elem.value)) {
                _.del = _.del + 1;
                return elem;
            } else if (_.del > 0) {
                * = vec.set(i - _.del, elem.value);
            }
        }
        return SmallPopU64.none();
    }

    /// Returns `(0, Some(old_len - idx))` matching `DrainFilter::size_hint`.
    pub fn sizeHint(): SizeHint {
        const rem = if (_.old_len > _.idx) { _.old_len - _.idx } else { 0 };
        return SizeHint.bounded(0, rem);
    }

    /// Keeps all unyielded trailing elements in `vec` without calling `pred` on them.
    ///
    /// Mirrors `DrainFilter::keep_rest` (`smallvec-1.15.1/src/lib.rs:585`).
    pub fn keepRest(*_, vec: *SmallVecU64) {
        if (_.idx < _.old_len && _.del > 0) {
            let k = _.idx;
            while (k < _.old_len) {
                const tv = vec.get(k);
                if (tv.ok) {
                    * = vec.set(k - _.del, tv.value);
                }
                k = k + 1;
            }
        }
        vec.setLen(_.old_len - _.del);
        _.idx = _.old_len;
    }

    /// Consumes all remaining elements through `pred` and finalizes `vec`'s length
    /// (mirrors `Drop for DrainFilter`).
    pub fn finishWith(*_, vec: *SmallVecU64, pred: fn(u64): bool): usize {
        let removed_more: usize = 0;
        while (true) {
            const popped = _.nextWith(vec, pred);
            if (!popped.ok) { break; }
            removed_more = removed_more + 1;
        }
        vec.setLen(_.old_len - _.del);
        return removed_more;
    }
}

/// Predicate-driven draining iterator over `SmallVecU8`.
///
/// Mirrors `smallvec::DrainFilter<'a, [u8; 256], F>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DrainFilterU8 {
    pub idx: usize,
    pub del: usize,
    pub old_len: usize,

    pub static fn new(old_len: usize): DrainFilterU8 {
        return DrainFilterU8 { idx: 0, del: 0, old_len: old_len };
    }

    /// Advances the filter over `vec` using predicate `pred`.
    pub fn nextWith(*_, vec: *SmallVecU8, pred: fn(u8): bool): SmallPopU8 {
        while (_.idx < _.old_len) {
            const i = _.idx;
            const elem = vec.get(i);
            _.idx = _.idx + 1;
            if (!elem.ok) {
                return SmallPopU8.none();
            }
            if (pred(elem.value)) {
                _.del = _.del + 1;
                return elem;
            } else if (_.del > 0) {
                * = vec.set(i - _.del, elem.value);
            }
        }
        return SmallPopU8.none();
    }

    /// Returns exact remaining size bounds (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint {
        const rem = if (_.old_len > _.idx) { _.old_len - _.idx } else { 0 };
        return SizeHint.bounded(0, rem);
    }

    /// Keeps all unyielded trailing bytes in `vec`. Mirrors `DrainFilter::keep_rest`.
    pub fn keepRest(*_, vec: *SmallVecU8) {
        if (_.idx < _.old_len && _.del > 0) {
            let k = _.idx;
            while (k < _.old_len) {
                const tv = vec.get(k);
                if (tv.ok) {
                    * = vec.set(k - _.del, tv.value);
                }
                k = k + 1;
            }
        }
        vec.setLen(_.old_len - _.del);
        _.idx = _.old_len;
    }

    /// Consumes remaining elements through `pred` and finalizes length.
    pub fn finishWith(*_, vec: *SmallVecU8, pred: fn(u8): bool): usize {
        let removed_more: usize = 0;
        while (true) {
            const popped = _.nextWith(vec, pred);
            if (!popped.ok) { break; }
            removed_more = removed_more + 1;
        }
        vec.setLen(_.old_len - _.del);
        return removed_more;
    }
}

// ============================================================================
// `IntoIter*` — Consuming Double-Ended Iterators (`smallvec::IntoIter<A>`)
// ============================================================================

/// Consuming double-ended iterator over a `SmallVecU64`.
///
/// Mirrors `smallvec::IntoIter<[u64; 64]>` (`smallvec-1.15.1/src/lib.rs:2233`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct IntoIterU64 {
    data: SmallVecU64,
    current: usize,
    end: usize,

    /// Consumes `vec` and returns an `IntoIterU64` yielding its elements by value.
    pub static fn new(vec: SmallVecU64): IntoIterU64 {
        const n = vec.len();
        return IntoIterU64 { data: vec, current: 0, end: n };
    }

    /// Yields the next element from the front.
    pub fn next(*_): SmallPopU64 {
        if (_.current >= _.end) { return SmallPopU64.none(); }
        const val = _.data.get(_.current);
        _.current = _.current + 1;
        return val;
    }

    /// Yields the next element from the back.
    pub fn nextBack(*_): SmallPopU64 {
        if (_.current >= _.end) { return SmallPopU64.none(); }
        _.end = _.end - 1;
        return _.data.get(_.end);
    }

    /// Returns the exact number of remaining elements.
    pub fn len(): usize {
        if (_.end < _.current) { return 0; }
        return _.end - _.current;
    }

    /// Returns `true` if no elements remain.
    pub fn isEmpty(): bool { return _.current >= _.end; }

    /// Returns exact size bounds `(remaining, Some(remaining))`.
    pub fn sizeHint(): SizeHint { return SizeHint.exact(_.len()); }

    /// Copies the remaining elements into a new `SmallVecU64`.
    pub fn collectRemaining(): SmallVecU64 {
        let res = SmallVecU64.new();
        let i = _.current;
        while (i < _.end) {
            const item = _.data.get(i);
            if (item.ok) { * = res.push(item.value); }
            i = i + 1;
        }
        return res;
    }
}

/// Consuming double-ended iterator over a `SmallVecU8`.
///
/// Mirrors `smallvec::IntoIter<[u8; 256]>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct IntoIterU8 {
    data: SmallVecU8,
    current: usize,
    end: usize,

    pub static fn new(vec: SmallVecU8): IntoIterU8 {
        const n = vec.len();
        return IntoIterU8 { data: vec, current: 0, end: n };
    }

    /// Yields the next element from the front (`Iterator::next`).
    pub fn next(*_): SmallPopU8 {
        if (_.current >= _.end) { return SmallPopU8.none(); }
        const val = _.data.get(_.current);
        _.current = _.current + 1;
        return val;
    }

    /// Yields the next element from the back (`DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): SmallPopU8 {
        if (_.current >= _.end) { return SmallPopU8.none(); }
        _.end = _.end - 1;
        return _.data.get(_.end);
    }

    /// Returns the number of elements currently stored in the vector.
    pub fn len(): usize {
        if (_.end < _.current) { return 0; }
        return _.end - _.current;
    }

    /// Returns `true` if the vector contains no elements.
    pub fn isEmpty(): bool { return _.current >= _.end; }
    /// Returns exact remaining size bounds (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint { return SizeHint.exact(_.len()); }

    /// Copies all remaining elements into a new vector.
    pub fn collectRemaining(): SmallVecU8 {
        let res = SmallVecU8.new();
        let i = _.current;
        while (i < _.end) {
            const item = _.data.get(i);
            if (item.ok) { * = res.push(item.value); }
            i = i + 1;
        }
        return res;
    }
}

/// Consuming double-ended iterator over a `SmallVecU32`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct IntoIterU32 {
    data: SmallVecU32,
    current: usize,
    end: usize,

    pub static fn new(vec: SmallVecU32): IntoIterU32 {
        const n = vec.len();
        return IntoIterU32 { data: vec, current: 0, end: n };
    }

    /// Yields the next element from the front (`Iterator::next`).
    pub fn next(*_): SmallPopU32 {
        if (_.current >= _.end) { return SmallPopU32.none(); }
        const val = _.data.get(_.current);
        _.current = _.current + 1;
        return val;
    }

    /// Yields the next element from the back (`DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): SmallPopU32 {
        if (_.current >= _.end) { return SmallPopU32.none(); }
        _.end = _.end - 1;
        return _.data.get(_.end);
    }

    /// Returns the number of elements currently stored in the vector.
    pub fn len(): usize {
        if (_.end < _.current) { return 0; }
        return _.end - _.current;
    }

    /// Returns `true` if the vector contains no elements.
    pub fn isEmpty(): bool { return _.current >= _.end; }
    /// Returns exact remaining size bounds (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint { return SizeHint.exact(_.len()); }
}

/// Consuming double-ended iterator over a `SmallVecI64`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct IntoIterI64 {
    data: SmallVecI64,
    current: usize,
    end: usize,

    pub static fn new(vec: SmallVecI64): IntoIterI64 {
        const n = vec.len();
        return IntoIterI64 { data: vec, current: 0, end: n };
    }

    /// Yields the next element from the front (`Iterator::next`).
    pub fn next(*_): SmallPopI64 {
        if (_.current >= _.end) { return SmallPopI64.none(); }
        const val = _.data.get(_.current);
        _.current = _.current + 1;
        return val;
    }

    /// Yields the next element from the back (`DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): SmallPopI64 {
        if (_.current >= _.end) { return SmallPopI64.none(); }
        _.end = _.end - 1;
        return _.data.get(_.end);
    }

    /// Returns the number of elements currently stored in the vector.
    pub fn len(): usize {
        if (_.end < _.current) { return 0; }
        return _.end - _.current;
    }

    /// Returns `true` if the vector contains no elements.
    pub fn isEmpty(): bool { return _.current >= _.end; }
    /// Returns exact remaining size bounds (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint { return SizeHint.exact(_.len()); }
}

/// Consuming double-ended iterator over a `SmallVecF64`.
@[Copy, Clone, PartialEq, Debug]
pub struct IntoIterF64 {
    data: SmallVecF64,
    current: usize,
    end: usize,

    pub static fn new(vec: SmallVecF64): IntoIterF64 {
        const n = vec.len();
        return IntoIterF64 { data: vec, current: 0, end: n };
    }

    /// Yields the next element from the front (`Iterator::next`).
    pub fn next(*_): SmallPopF64 {
        if (_.current >= _.end) { return SmallPopF64.none(); }
        const val = _.data.get(_.current);
        _.current = _.current + 1;
        return val;
    }

    /// Yields the next element from the back (`DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): SmallPopF64 {
        if (_.current >= _.end) { return SmallPopF64.none(); }
        _.end = _.end - 1;
        return _.data.get(_.end);
    }

    /// Returns the number of elements currently stored in the vector.
    pub fn len(): usize {
        if (_.end < _.current) { return 0; }
        return _.end - _.current;
    }

    /// Returns `true` if the vector contains no elements.
    pub fn isEmpty(): bool { return _.current >= _.end; }
    /// Returns exact remaining size bounds (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint { return SizeHint.exact(_.len()); }
}

/// Convenience helper: drains `range` from `vec` into a `DrainU64` iterator.
pub fn drainU64(vec: *SmallVecU64, range: IndexRange): DrainU64 {
    return DrainU64.fromRange(vec, range);
}

/// Convenience helper: drains `range` from `vec` into a `DrainU8` iterator.
pub fn drainU8(vec: *SmallVecU8, range: IndexRange): DrainU8 {
    return DrainU8.fromRange(vec, range);
}

/// Convenience helper: drains `range` from `vec` into a `DrainU32` iterator.
pub fn drainU32(vec: *SmallVecU32, range: IndexRange): DrainU32 {
    return DrainU32.fromRange(vec, range);
}

/// Convenience helper: consumes `vec` into an `IntoIterU64`.
pub fn intoIterU64(vec: SmallVecU64): IntoIterU64 {
    return IntoIterU64.new(vec);
}

/// Convenience helper: consumes `vec` into an `IntoIterU8`.
pub fn intoIterU8(vec: SmallVecU8): IntoIterU8 {
    return IntoIterU8.new(vec);
}
