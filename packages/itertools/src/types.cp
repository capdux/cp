// Source: crates.io/itertools (https://github.com/rust-itertools/itertools)
// Core types, enums, size-hint arithmetic, extrema sets, and macro utilities
// (1:1 port from itertools-0.13.0/src/{either_or_both.rs, minmax.rs, with_position.rs,
//  diff.rs, exactly_one_err.rs, size_hint.rs, extrema_set.rs, impl_macros.rs, lib.rs}).

/// Compile-time feature gate mirroring Cargo feature `use_alloc`.
const FEATURE_USE_ALLOC: bool = true;
/// Compile-time feature gate mirroring Cargo feature `use_std`.
const FEATURE_USE_STD: bool = true;

// ============================================================================
// 1. Core Iterator & Ordering Primitives
// ============================================================================

/// Ordering comparison result mirroring `core::cmp::Ordering`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Ordering {
    Less,
    Equal,
    Greater,

    /// Returns true if `Ordering.Less`.
    pub fn is_lt(): bool {
        return _ == Ordering.Less;
    }

    /// Returns true if `Ordering.Equal`.
    pub fn is_eq(): bool {
        return _ == Ordering.Equal;
    }

    /// Returns true if `Ordering.Greater`.
    pub fn is_gt(): bool {
        return _ == Ordering.Greater;
    }

    /// Returns true if `Less` or `Equal`.
    pub fn is_le(): bool {
        return _ != Ordering.Greater;
    }

    /// Returns true if `Greater` or `Equal`.
    pub fn is_ge(): bool {
        return _ != Ordering.Less;
    }

    /// Reverses the ordering (`Less` <-> `Greater`, `Equal` -> `Equal`).
    pub fn reverse(): Ordering {
        if (_ == Ordering.Less) {
            return Ordering.Greater;
        }
        if (_ == Ordering.Greater) {
            return Ordering.Less;
        }
        return Ordering.Equal;
    }

    /// Chains two orderings: returns `_` if non-equal, otherwise `other`.
    pub fn then(other: Ordering): Ordering {
        if (_ == Ordering.Equal) {
            return other;
        }
        return _;
    }
}

/// Compares two `i64` values and returns an `Ordering`.
pub fn cmpI64(a: i64, b: i64): Ordering {
    if (a < b) {
        return Ordering.Less;
    }
    if (a > b) {
        return Ordering.Greater;
    }
    return Ordering.Equal;
}

/// Compares two `usize` values and returns an `Ordering`.
pub fn cmpUsize(a: usize, b: usize): Ordering {
    if (a < b) {
        return Ordering.Less;
    }
    if (a > b) {
        return Ordering.Greater;
    }
    return Ordering.Equal;
}

/// Core `Iterator` trait mirroring `core::iter::Iterator`.
pub trait Iterator {
    /// Advances the iterator and returns the next value, or `null` when exhausted.
    fn next(*_): i64?;

    /// Returns the bounds on the remaining length of the iterator.
    fn size_hint(): SizeHint;
}

/// Core `DoubleEndedIterator` trait mirroring `core::iter::DoubleEndedIterator`.
pub trait DoubleEndedIterator {
    /// Removes and returns an element from the end of the iterator.
    fn next_back(*_): i64?;
}

/// Core `ExactSizeIterator` trait mirroring `core::iter::ExactSizeIterator`.
pub trait ExactSizeIterator {
    /// Returns the exact remaining length of the iterator.
    fn len(): usize;

    /// Returns true if the iterator is empty.
    fn is_empty(): bool;
}

/// Core `FusedIterator` marker trait mirroring `core::iter::FusedIterator`.
pub trait FusedIterator {
    /// Returns true if the iterator is guaranteed to keep returning `null` after exhaustion.
    fn is_fused(): bool;
}

/// Pair of two `i64` values used by combinators returning 2-tuples.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PairI64 {
    pub first: i64,
    pub second: i64,
}

/// A lightweight slice-backed iterator over `[]const i64` used as the default concrete source.
@[Copy, Clone, Debug]
pub struct SliceIter {
    pub data: []const i64,
    pub front: usize,
    pub back: usize,

    /// Creates a new `SliceIter` over `data`.
    pub static fn new(data: []const i64): SliceIter {
        return SliceIter {
            data: data,
            front: 0,
            back: data.len,
        };
    }

    /// Creates an empty `SliceIter`.
    pub static fn empty(): SliceIter {
        return SliceIter {
            data: &[],
            front: 0,
            back: 0,
        };
    }

    /// Returns the remaining unconsumed slice.
    pub fn as_slice(): []const i64 {
        if (_.front >= _.back) {
            return &[];
        }
        return _.data[_.front.._.back];
    }

    /// Advances the front by one and returns the element.
    pub fn next(*_): i64? {
        if (_.front >= _.back) {
            return null;
        }
        let v = _.data[_.front];
        _.front = _.front + 1;
        return v;
    }

    /// Advances the back by one and returns the element.
    pub fn next_back(*_): i64? {
        if (_.front >= _.back) {
            return null;
        }
        _.back = _.back - 1;
        return _.data[_.back];
    }

    /// Returns the exact remaining length.
    pub fn len(): usize {
        if (_.front >= _.back) {
            return 0;
        }
        return _.back - _.front;
    }

    /// Returns true if no elements remain.
    pub fn is_empty(): bool {
        return _.front >= _.back;
    }

    /// Returns exact `SizeHint` bounds.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }

    /// Peeks at the next front element without advancing.
    pub fn peek(): i64? {
        if (_.front >= _.back) {
            return null;
        }
        return _.data[_.front];
    }

    /// Peeks at the next back element without advancing.
    pub fn peek_back(): i64? {
        if (_.front >= _.back) {
            return null;
        }
        return _.data[_.back - 1];
    }

    /// Returns the `n`-th element from the front and advances past it.
    pub fn nth(*_, n: usize): i64? {
        if (n >= _.len()) {
            _.front = _.back;
            return null;
        }
        _.front = _.front + n;
        let v = _.data[_.front];
        _.front = _.front + 1;
        return v;
    }

    /// Returns the last element, consuming the iterator.
    pub fn last(*_): i64? {
        if (_.front >= _.back) {
            return null;
        }
        let v = _.data[_.back - 1];
        _.front = _.back;
        return v;
    }

    /// Counts remaining elements and exhausts the iterator.
    pub fn count(*_): usize {
        let n = _.len();
        _.front = _.back;
        return n;
    }

    /// Clones the iterator state.
    pub fn clone_iter(): SliceIter {
        return SliceIter {
            data: _.data,
            front: _.front,
            back: _.back,
        };
    }
}

impl Iterator for SliceIter {
    fn next(*_): i64? {
        if (_.front >= _.back) {
            return null;
        }
        let v = _.data[_.front];
        _.front = _.front + 1;
        return v;
    }

    fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

impl DoubleEndedIterator for SliceIter {
    fn next_back(*_): i64? {
        if (_.front >= _.back) {
            return null;
        }
        _.back = _.back - 1;
        return _.data[_.back];
    }
}

impl ExactSizeIterator for SliceIter {
    fn len(): usize {
        if (_.front >= _.back) {
            return 0;
        }
        return _.back - _.front;
    }

    fn is_empty(): bool {
        return _.front >= _.back;
    }
}

impl FusedIterator for SliceIter {
    fn is_fused(): bool {
        return true;
    }
}

// ============================================================================
// 2. SizeHint Arithmetic (`size_hint.rs`)
// ============================================================================

/// `SizeHint` is the return type of `Iterator::size_hint()`, representing
/// `(lower_bound, optional_upper_bound)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizeHint {
    pub lower: usize,
    pub upper: usize?,

    /// Creates a `SizeHint` with lower bound and optional upper bound.
    pub static fn new(lower: usize, upper: usize?): SizeHint {
        return SizeHint { lower: lower, upper: upper };
    }

    /// Creates an exact `SizeHint` where `lower == upper == n`.
    pub static fn exact(n: usize): SizeHint {
        return SizeHint { lower: n, upper: n };
    }

    /// Creates an unbounded `SizeHint` `(0, null)`.
    pub static fn unbounded(): SizeHint {
        return SizeHint { lower: 0, upper: null };
    }

    /// Returns true if upper bound is known and equals lower bound.
    pub fn is_exact(): bool {
        if (u := _.upper) {
            return u == _.lower;
        }
        return false;
    }
}

/// Saturating `usize` addition helper.
pub fn saturatingAdd(a: usize, b: usize): usize {
    let max_val = ~(0 as usize);
    if (a > max_val - b) {
        return max_val;
    }
    return a + b;
}

/// Saturating `usize` subtraction helper.
pub fn saturatingSub(a: usize, b: usize): usize {
    if (b >= a) {
        return 0;
    }
    return a - b;
}

/// Checked `usize` addition returning `null` on overflow.
pub fn checkedAdd(a: usize, b: usize): usize? {
    let max_val = ~(0 as usize);
    if (a > max_val - b) {
        return null;
    }
    return a + b;
}

/// Checked `usize` multiplication returning `null` on overflow.
pub fn checkedMul(a: usize, b: usize): usize? {
    if (a == 0 || b == 0) {
        return 0;
    }
    let max_val = ~(0 as usize);
    if (a > max_val / b) {
        return null;
    }
    return a * b;
}

/// Saturating `usize` multiplication helper.
pub fn saturatingMul(a: usize, b: usize): usize {
    if (v := checkedMul(a, b)) {
        return v;
    }
    return ~(0 as usize);
}

/// Add `SizeHint` correctly (`size_hint::add`).
pub fn sizeHintAdd(sh1: SizeHint, sh2: SizeHint): SizeHint {
    let min_v = saturatingAdd(sh1.lower, sh2.lower);
    let max_v: usize? = null;
    if (x := sh1.upper) {
        if (y := sh2.upper) {
            max_v = checkedAdd(x, y);
        }
    }
    return SizeHint { lower: min_v, upper: max_v };
}

/// Add `x` correctly to a `SizeHint` (`size_hint::add_scalar`).
pub fn sizeHintAddScalar(sh: SizeHint, x: usize): SizeHint {
    let min_v = saturatingAdd(sh.lower, x);
    let max_v: usize? = null;
    if (u := sh.upper) {
        max_v = checkedAdd(u, x);
    }
    return SizeHint { lower: min_v, upper: max_v };
}

/// Subtract `x` correctly from a `SizeHint` (`size_hint::sub_scalar`).
pub fn sizeHintSubScalar(sh: SizeHint, x: usize): SizeHint {
    let min_v = saturatingSub(sh.lower, x);
    let max_v: usize? = null;
    if (u := sh.upper) {
        max_v = saturatingSub(u, x);
    }
    return SizeHint { lower: min_v, upper: max_v };
}

/// Multiply `SizeHint` correctly (`size_hint::mul`).
pub fn sizeHintMul(sh1: SizeHint, sh2: SizeHint): SizeHint {
    let min_v = saturatingMul(sh1.lower, sh2.lower);
    let max_v: usize? = null;
    if (x := sh1.upper) {
        if (y := sh2.upper) {
            max_v = checkedMul(x, y);
        }
    }
    return SizeHint { lower: min_v, upper: max_v };
}

/// Multiply `x` correctly with a `SizeHint` (`size_hint::mul_scalar`).
pub fn sizeHintMulScalar(sh: SizeHint, x: usize): SizeHint {
    let min_v = saturatingMul(sh.lower, x);
    let max_v: usize? = null;
    if (u := sh.upper) {
        max_v = checkedMul(u, x);
    }
    return SizeHint { lower: min_v, upper: max_v };
}

/// Return the maximum of two `SizeHint`s (`size_hint::max`).
pub fn sizeHintMax(sh1: SizeHint, sh2: SizeHint): SizeHint {
    let min_v = if (sh1.lower > sh2.lower) sh1.lower else sh2.lower;
    let max_v: usize? = null;
    if (x := sh1.upper) {
        if (y := sh2.upper) {
            max_v = if (x > y) x else y;
        }
    }
    return SizeHint { lower: min_v, upper: max_v };
}

/// Return the minimum of two `SizeHint`s (`size_hint::min`).
pub fn sizeHintMin(sh1: SizeHint, sh2: SizeHint): SizeHint {
    let min_v = if (sh1.lower < sh2.lower) sh1.lower else sh2.lower;
    let max_v: usize? = null;
    if (x := sh1.upper) {
        if (y := sh2.upper) {
            max_v = if (x < y) x else y;
        } else {
            max_v = x;
        }
    } else if (y := sh2.upper) {
        max_v = y;
    }
    return SizeHint { lower: min_v, upper: max_v };
}

/// Computes binomial coefficient `C(n, k)` with overflow checking (`size_hint::checked_binomial`).
pub fn checkedBinomial(n: usize, k: usize): usize? {
    if (k > n) {
        return 0;
    }
    let kk = if (k > n - k) n - k else k;
    let res: usize = 1;
    let i: usize = 0;
    while (i < kk) {
        let num = n - i;
        let den = i + 1;
        if (p := checkedMul(res, num)) {
            res = p / den;
        } else {
            return null;
        }
        i = i + 1;
    }
    return res;
}

// ============================================================================
// 3. `Either<L, R>` (re-exported by Rust `itertools` from `either` crate)
// ============================================================================

/// Tag discriminant for `Either<L, R>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EitherKind {
    Left,
    Right,
}

/// The sum type `Either<L, R>` with variants `Left` and `Right` (mirrors `itertools::Either`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Either<L, R> {
    pub kind: EitherKind,
    pub left_val: L?,
    pub right_val: R?,

    /// Constructs the `Left` variant.
    pub static fn make_left(val: L): Either<L, R> {
        return Either<L, R> {
            kind: EitherKind.Left,
            left_val: val,
            right_val: null,
        };
    }

    /// Constructs the `Right` variant.
    pub static fn make_right(val: R): Either<L, R> {
        return Either<L, R> {
            kind: EitherKind.Right,
            left_val: null,
            right_val: val,
        };
    }

    /// Return true if the value is the `Left` variant.
    pub fn is_left(): bool {
        return _.kind == EitherKind.Left;
    }

    /// Return true if the value is the `Right` variant.
    pub fn is_right(): bool {
        return _.kind == EitherKind.Right;
    }

    /// Convert the left side of `Either<L, R>` to an optional `L?`.
    pub fn left(): L? {
        if (_.kind == EitherKind.Left) {
            return _.left_val;
        }
        return null;
    }

    /// Convert the right side of `Either<L, R>` to an optional `R?`.
    pub fn right(): R? {
        if (_.kind == EitherKind.Right) {
            return _.right_val;
        }
        return null;
    }

    /// Swap `Left` and `Right` variants (`Either::flip`).
    pub fn flip(): Either<R, L> {
        if (_.kind == EitherKind.Left) {
            return Either<R, L> {
                kind: EitherKind.Right,
                left_val: null,
                right_val: _.left_val,
            };
        }
        return Either<R, L> {
            kind: EitherKind.Left,
            left_val: _.right_val,
            right_val: null,
        };
    }

    /// Return the `Left` value, or `fallback` if `Right`.
    pub fn left_or(fallback: L): L {
        if (l := _.left()) {
            return l;
        }
        return fallback;
    }

    /// Return the `Right` value, or `fallback` if `Left`.
    pub fn right_or(fallback: R): R {
        if (r := _.right()) {
            return r;
        }
        return fallback;
    }
}

// ============================================================================
// 4. `EitherOrBoth<A, B>` (`either_or_both.rs`)
// ============================================================================

/// Tag discriminant for `EitherOrBoth<A, B>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EitherOrBothKind {
    Both,
    Left,
    Right,
}

/// Value that either holds a single `A` or `B`, or both (`itertools::EitherOrBoth`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EitherOrBoth<A, B> {
    pub kind: EitherOrBothKind,
    pub left_val: A?,
    pub right_val: B?,

    /// Constructs `EitherOrBoth.Both(a, b)`.
    pub static fn make_both(a: A, b: B): EitherOrBoth<A, B> {
        return EitherOrBoth<A, B> {
            kind: EitherOrBothKind.Both,
            left_val: a,
            right_val: b,
        };
    }

    /// Constructs `EitherOrBoth.Left(a)`.
    pub static fn make_left(a: A): EitherOrBoth<A, B> {
        return EitherOrBoth<A, B> {
            kind: EitherOrBothKind.Left,
            left_val: a,
            right_val: null,
        };
    }

    /// Constructs `EitherOrBoth.Right(b)`.
    pub static fn make_right(b: B): EitherOrBoth<A, B> {
        return EitherOrBoth<A, B> {
            kind: EitherOrBothKind.Right,
            left_val: null,
            right_val: b,
        };
    }

    /// If `Left`, or `Both`, return true, otherwise return false.
    pub fn has_left(): bool {
        return _.kind == EitherOrBothKind.Left || _.kind == EitherOrBothKind.Both;
    }

    /// If `Right`, or `Both`, return true, otherwise return false.
    pub fn has_right(): bool {
        return _.kind == EitherOrBothKind.Right || _.kind == EitherOrBothKind.Both;
    }

    /// If `Left`, return true, otherwise return false.
    pub fn is_left(): bool {
        return _.kind == EitherOrBothKind.Left;
    }

    /// If `Right`, return true, otherwise return false.
    pub fn is_right(): bool {
        return _.kind == EitherOrBothKind.Right;
    }

    /// If `Both`, return true, otherwise return false.
    pub fn is_both(): bool {
        return _.kind == EitherOrBothKind.Both;
    }

    /// If `Left`, or `Both`, return the left value, otherwise `null`.
    pub fn left(): A? {
        if (_.has_left()) {
            return _.left_val;
        }
        return null;
    }

    /// If `Right`, or `Both`, return the right value, otherwise `null`.
    pub fn right(): B? {
        if (_.has_right()) {
            return _.right_val;
        }
        return null;
    }

    /// If `Left`, return the left value, otherwise `null`.
    pub fn just_left(): A? {
        if (_.kind == EitherOrBothKind.Left) {
            return _.left_val;
        }
        return null;
    }

    /// If `Right`, return the right value, otherwise `null`.
    pub fn just_right(): B? {
        if (_.kind == EitherOrBothKind.Right) {
            return _.right_val;
        }
        return null;
    }

    /// Converts from `EitherOrBoth<A, B>` to `EitherOrBoth<B, A>`.
    pub fn flip(): EitherOrBoth<B, A> {
        if (_.kind == EitherOrBothKind.Left) {
            return EitherOrBoth<B, A> {
                kind: EitherOrBothKind.Right,
                left_val: null,
                right_val: _.left_val,
            };
        }
        if (_.kind == EitherOrBothKind.Right) {
            return EitherOrBoth<B, A> {
                kind: EitherOrBothKind.Left,
                left_val: _.right_val,
                right_val: null,
            };
        }
        return EitherOrBoth<B, A> {
            kind: EitherOrBothKind.Both,
            left_val: _.right_val,
            right_val: _.left_val,
        };
    }

    /// Return the left value or a fallback default `a`.
    pub fn left_or(a: A): A {
        if (v := _.left()) {
            return v;
        }
        return a;
    }

    /// Return the right value or a fallback default `b`.
    pub fn right_or(b: B): B {
        if (v := _.right()) {
            return v;
        }
        return b;
    }

    /// Inserts a left value, promoting `Right(b)` to `Both(a, b)`.
    pub fn insert_left(*_, a: A) {
        _.left_val = a;
        if (_.kind == EitherOrBothKind.Right) {
            _.kind = EitherOrBothKind.Both;
        }
    }

    /// Inserts a right value, promoting `Left(a)` to `Both(a, b)`.
    pub fn insert_right(*_, b: B) {
        _.right_val = b;
        if (_.kind == EitherOrBothKind.Left) {
            _.kind = EitherOrBothKind.Both;
        }
    }

    /// Converts an `Either<A, B>` into `EitherOrBoth<A, B>`.
    pub static fn from_either(e: Either<A, B>): EitherOrBoth<A, B> {
        if (e.is_left()) {
            return EitherOrBoth<A, B> {
                kind: EitherOrBothKind.Left,
                left_val: e.left_val,
                right_val: null,
            };
        }
        return EitherOrBoth<A, B> {
            kind: EitherOrBothKind.Right,
            left_val: null,
            right_val: e.right_val,
        };
    }
}

// ============================================================================
// 5. `MinMaxResult<T>` (`minmax.rs`) & `ExtremaSet` (`extrema_set.rs`)
// ============================================================================

/// Tag discriminant for `MinMaxResult`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MinMaxKind {
    /// Empty iterator.
    NoElements,
    /// Iterator with one element, so the minimum and maximum are the same.
    OneElement,
    /// More than one element; `min <= max`.
    MinMax,
}

/// `MinMaxResult` is returned by `minmax` (`itertools::MinMaxResult`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MinMaxResult {
    pub kind: MinMaxKind,
    pub empty: bool,
    pub min: i64,
    pub max: i64,

    /// Constructs `MinMaxResult::NoElements`.
    pub static fn no_elements(): MinMaxResult {
        return MinMaxResult {
            kind: MinMaxKind.NoElements,
            empty: true,
            min: 0,
            max: 0,
        };
    }

    /// Constructs `MinMaxResult::OneElement(v)`.
    pub static fn one_element(v: i64): MinMaxResult {
        return MinMaxResult {
            kind: MinMaxKind.OneElement,
            empty: false,
            min: v,
            max: v,
        };
    }

    /// Constructs `MinMaxResult::MinMax(lo, hi)`.
    pub static fn min_max(lo: i64, hi: i64): MinMaxResult {
        return MinMaxResult {
            kind: MinMaxKind.MinMax,
            empty: false,
            min: lo,
            max: hi,
        };
    }

    /// Returns true if `NoElements`.
    pub fn is_empty(): bool {
        return _.kind == MinMaxKind.NoElements;
    }

    /// `into_option` creates an optional `PairI64` for `OneElement` and `MinMax`,
    /// or `null` for `NoElements`.
    pub fn into_option(): PairI64? {
        if (_.kind == MinMaxKind.NoElements) {
            return null;
        }
        return PairI64 { first: _.min, second: _.max };
    }

    /// Returns the minimum value if present, or `null` if `NoElements`.
    pub fn min_value(): i64? {
        if (_.kind == MinMaxKind.NoElements) {
            return null;
        }
        return _.min;
    }

    /// Returns the maximum value if present, or `null` if `NoElements`.
    pub fn max_value(): i64? {
        if (_.kind == MinMaxKind.NoElements) {
            return null;
        }
        return _.max;
    }
}

/// Computes `MinMaxResult` in a single pass with at most `3n/2` comparisons
/// (1:1 pairwise tournament algorithm from `minmax.rs`).
pub fn minmaxBySlice(data: []const i64, cmp: fn(i64, i64): Ordering): MinMaxResult {
    if (data.len == 0) {
        return MinMaxResult.no_elements();
    }
    if (data.len == 1) {
        return MinMaxResult.one_element(data[0]);
    }
    let min_v = data[0];
    let max_v = data[1];
    if (cmp(max_v, min_v) == Ordering.Less) {
        let tmp = min_v;
        min_v = max_v;
        max_v = tmp;
    }
    let i: usize = 2;
    while (i + 1 < data.len) {
        let a = data[i];
        let b = data[i + 1];
        if (cmp(b, a) == Ordering.Less) {
            if (cmp(b, min_v) == Ordering.Less) {
                min_v = b;
            }
            if (cmp(a, max_v) != Ordering.Less) {
                max_v = a;
            }
        } else {
            if (cmp(a, min_v) == Ordering.Less) {
                min_v = a;
            }
            if (cmp(b, max_v) != Ordering.Less) {
                max_v = b;
            }
        }
        i = i + 2;
    }
    if (i < data.len) {
        let last = data[i];
        if (cmp(last, min_v) == Ordering.Less) {
            min_v = last;
        } else if (cmp(last, max_v) != Ordering.Less) {
            max_v = last;
        }
    }
    return MinMaxResult.min_max(min_v, max_v);
}

/// Finds all elements that compare equal to the minimum/maximum (`extrema_set.rs`).
/// Writes the extrema into `out` and returns the count written.
@cfg(FEATURE_USE_ALLOC)
pub fn extremaSetImpl(
    data: []const i64,
    find_max: bool,
    cmp: fn(i64, i64): Ordering,
    out: []i64
): usize {
    if (data.len == 0 || out.len == 0) {
        return 0;
    }
    let best = data[0];
    out[0] = best;
    let count: usize = 1;
    let i: usize = 1;
    while (i < data.len) {
        let v = data[i];
        let ord = cmp(v, best);
        let is_better = if (find_max) (ord == Ordering.Greater) else (ord == Ordering.Less);
        if (is_better) {
            best = v;
            out[0] = v;
            count = 1;
        } else if (ord == Ordering.Equal) {
            if (count < out.len) {
                out[count] = v;
                count = count + 1;
            }
        }
        i = i + 1;
    }
    return count;
}

// ============================================================================
// 6. `FoldWhile<T>` (`lib.rs`)
// ============================================================================

/// Control discriminant for `FoldWhile<T>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FoldWhileKind {
    Continue,
    Done,
}

/// An enum-backed value used for controlling the execution of `fold_while` (`itertools::FoldWhile`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FoldWhile<T> {
    pub kind: FoldWhileKind,
    pub value: T,

    /// Continue folding with this value.
    pub static fn make_continue(val: T): FoldWhile<T> {
        return FoldWhile<T> { kind: FoldWhileKind.Continue, value: val };
    }

    /// Fold is complete and will return this value.
    pub static fn make_done(val: T): FoldWhile<T> {
        return FoldWhile<T> { kind: FoldWhileKind.Done, value: val };
    }

    /// Return the value in the continue or done.
    pub fn into_inner(): T {
        return _.value;
    }

    /// Return true if `self` is `Done`, false if it is `Continue`.
    pub fn is_done(): bool {
        return _.kind == FoldWhileKind.Done;
    }

    /// Return true if `self` is `Continue`, false if it is `Done`.
    pub fn is_continue(): bool {
        return _.kind == FoldWhileKind.Continue;
    }
}

// ============================================================================
// 7. `Position<T>` & `WithPosition` (`with_position.rs`)
// ============================================================================

/// Discriminant for `Position<T>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PositionKind {
    First,
    Middle,
    Last,
    Only,
}

/// A value yielded by `WithPosition`, indicating the position of this element in the iterator.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Position<T> {
    pub kind: PositionKind,
    pub value: T,

    /// Creates `Position::First(val)`.
    pub static fn first(val: T): Position<T> {
        return Position<T> { kind: PositionKind.First, value: val };
    }

    /// Creates `Position::Middle(val)`.
    pub static fn middle(val: T): Position<T> {
        return Position<T> { kind: PositionKind.Middle, value: val };
    }

    /// Creates `Position::Last(val)`.
    pub static fn last(val: T): Position<T> {
        return Position<T> { kind: PositionKind.Last, value: val };
    }

    /// Creates `Position::Only(val)`.
    pub static fn only(val: T): Position<T> {
        return Position<T> { kind: PositionKind.Only, value: val };
    }

    /// Return the inner value (`Position::into_inner`).
    pub fn into_inner(): T {
        return _.value;
    }

    /// Returns true if this is the first or only element.
    pub fn is_first(): bool {
        return _.kind == PositionKind.First || _.kind == PositionKind.Only;
    }

    /// Returns true if this is the last or only element.
    pub fn is_last(): bool {
        return _.kind == PositionKind.Last || _.kind == PositionKind.Only;
    }

    /// Returns true if this is the only element.
    pub fn is_only(): bool {
        return _.kind == PositionKind.Only;
    }
}

/// An iterator adaptor that wraps each element in a `Position` (`with_position.rs`).
@[Copy, Clone, Debug]
pub struct WithPosition {
    pub handled_first: bool,
    pub iter: SliceIter,

    /// Creates a new `WithPosition` adaptor over `iter`.
    pub static fn new(iter: SliceIter): WithPosition {
        return WithPosition {
            handled_first: false,
            iter: iter,
        };
    }

    /// Returns the next element wrapped in `Position<i64>`.
    pub fn next(*_): Position<i64>? {
        if (val := _.iter.next()) {
            let has_next = _.iter.peek() != null;
            if (!_.handled_first) {
                _.handled_first = true;
                if (has_next) {
                    return Position<i64>.first(val);
                }
                return Position<i64>.only(val);
            }
            if (has_next) {
                return Position<i64>.middle(val);
            }
            return Position<i64>.last(val);
        }
        return null;
    }

    /// Returns the size hint of the underlying iterator.
    pub fn size_hint(): SizeHint {
        return _.iter.size_hint();
    }

    /// Returns the exact remaining length.
    pub fn len(): usize {
        return _.iter.len();
    }
}

// ============================================================================
// 8. `Diff` (`diff.rs`)
// ============================================================================

/// Kind discriminant for `Diff`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DiffKind {
    FirstMismatch,
    Shorter,
    Longer,
}

/// A type returned by the `diff_with` function (`diff.rs`).
/// `Diff` represents the way in which the elements yielded by two iterators differ.
@[Copy, Clone, Debug]
pub struct Diff {
    pub kind: DiffKind,
    pub index: usize,
    pub first: SliceIter,
    pub second: SliceIter,

    /// Constructs `Diff::FirstMismatch`.
    pub static fn first_mismatch(index: usize, first: SliceIter, second: SliceIter): Diff {
        return Diff {
            kind: DiffKind.FirstMismatch,
            index: index,
            first: first,
            second: second,
        };
    }

    /// Constructs `Diff::Shorter` (first iterator ended earlier; remaining is in `second`).
    pub static fn shorter(index: usize, remaining: SliceIter): Diff {
        return Diff {
            kind: DiffKind.Shorter,
            index: index,
            first: SliceIter.empty(),
            second: remaining,
        };
    }

    /// Constructs `Diff::Longer` (first iterator was longer; remaining is in `first`).
    pub static fn longer(index: usize, remaining: SliceIter): Diff {
        return Diff {
            kind: DiffKind.Longer,
            index: index,
            first: remaining,
            second: SliceIter.empty(),
        };
    }
}

/// Compares every element yielded by both `i` and `j` with the given function in lock-step
/// and returns a `Diff` which describes how `j` differs from `i` (`diff::diff_with`).
pub fn diffWith(
    i_in: SliceIter,
    j_in: SliceIter,
    is_equal: fn(i64, i64): bool
): Diff? {
    let i = i_in.clone_iter();
    let j = j_in.clone_iter();
    let idx: usize = 0;
    while (true) {
        let i_before = i;
        let j_before = j;
        let a = i.next();
        let b = j.next();
        if (va := a) {
            if (vb := b) {
                if (!is_equal(va, vb)) {
                    return Diff.first_mismatch(idx, i_before, j_before);
                }
                idx = idx + 1;
            } else {
                return Diff.longer(idx, i_before);
            }
        } else {
            if (b != null) {
                return Diff.shorter(idx, j_before);
            }
            return null;
        }
    }
    return null;
}

// ============================================================================
// 9. `ExactlyOneError` (`exactly_one_err.rs`)
// ============================================================================

/// Iterator returned for the error case of `Itertools::exactly_one` (`exactly_one_err.rs`).
/// Yields either 0 elements (when input was empty) or >= 2 elements (the first two plus tail).
@[Copy, Clone, Debug]
pub struct ExactlyOneError {
    pub has_first: bool,
    pub first: i64,
    pub has_second: bool,
    pub second: i64,
    pub rest: SliceIter,

    /// Creates an error representing an empty iterator (0 elements).
    pub static fn empty(): ExactlyOneError {
        return ExactlyOneError {
            has_first: false,
            first: 0,
            has_second: false,
            second: 0,
            rest: SliceIter.empty(),
        };
    }

    /// Creates an error representing an iterator with at least 2 elements.
    pub static fn multiple(first: i64, second: i64, rest: SliceIter): ExactlyOneError {
        return ExactlyOneError {
            has_first: true,
            first: first,
            has_second: true,
            second: second,
            rest: rest,
        };
    }

    /// Advances the error iterator, yielding all original elements.
    pub fn next(*_): i64? {
        if (_.has_first) {
            _.has_first = false;
            return _.first;
        }
        if (_.has_second) {
            _.has_second = false;
            return _.second;
        }
        return _.rest.next();
    }

    /// Returns the size hint of remaining elements in the error iterator.
    pub fn size_hint(): SizeHint {
        let extra: usize = 0;
        if (_.has_first) {
            extra = extra + 1;
        }
        if (_.has_second) {
            extra = extra + 1;
        }
        return sizeHintAddScalar(_.rest.size_hint(), extra);
    }

    /// Returns the exact number of remaining elements.
    pub fn len(): usize {
        let extra: usize = 0;
        if (_.has_first) {
            extra = extra + 1;
        }
        if (_.has_second) {
            extra = extra + 1;
        }
        return extra + _.rest.len();
    }

    /// Formats a human-readable error message (`Display` impl in `exactly_one_err.rs`).
    pub fn display_message(): string {
        if (_.has_first || _.has_second || !_.rest.is_empty()) {
            return "got at least 2 elements when expecting 1";
        }
        return "got 0 elements when expecting 1";
    }
}

/// Result of `exactly_one`: either `ok == true` with `value`, or `err`.
@[Copy, Clone, Debug]
pub struct ExactlyOneResult {
    pub is_ok: bool,
    pub value: i64,
    pub err: ExactlyOneError,

    /// Constructs an Ok result.
    pub static fn make_ok(v: i64): ExactlyOneResult {
        return ExactlyOneResult {
            is_ok: true,
            value: v,
            err: ExactlyOneError.empty(),
        };
    }

    /// Constructs an Err result.
    pub static fn make_err(e: ExactlyOneError): ExactlyOneResult {
        return ExactlyOneResult {
            is_ok: false,
            value: 0,
            err: e,
        };
    }
}

// ============================================================================
// 10. Migrated `impl_macros.rs` (`debug_fmt_fields!`, `clone_fields!`,
//     `ignore_ident!`, `count_ident!`)
// ============================================================================

/// Internal zero-heap string copy helper for formatting utilities.
pub fn copyStrToBuf(dst: []u8, pos: usize, src: string): usize {
    let i: usize = 0;
    let p = pos;
    while (i < src.len && p < dst.len) {
        dst[p] = src[i];
        p = p + 1;
        i = i + 1;
    }
    return p;
}

/// Migrated from Rust `debug_fmt_fields!` macro in `impl_macros.rs`.
/// Formats a struct name and field labels into a caller buffer.
pub fn debugFmtFields(
    struct_name: string,
    field_names: []const string,
    out: []u8
): usize {
    let pos: usize = 0;
    pos = copyStrToBuf(out, pos, struct_name);
    pos = copyStrToBuf(out, pos, " { ");
    let i: usize = 0;
    while (i < field_names.len) {
        if (i > 0) {
            pos = copyStrToBuf(out, pos, ", ");
        }
        pos = copyStrToBuf(out, pos, field_names[i]);
        i = i + 1;
    }
    pos = copyStrToBuf(out, pos, " }");
    return pos;
}

/// Pair of two `SliceIter` instances returned by `cloneIterPair`.
@[Copy, Clone, Debug]
pub struct SliceIterPair {
    pub first: SliceIter,
    pub second: SliceIter,
}

/// Migrated from Rust `clone_fields!` macro in `impl_macros.rs`.
/// Clones a `SliceIter` field pair cleanly.
pub fn cloneIterPair(a: SliceIter, b: SliceIter): SliceIterPair {
    return SliceIterPair { first: a.clone_iter(), second: b.clone_iter() };
}

/// Migrated from Rust `ignore_ident!` macro in `impl_macros.rs`.
/// Discards the identifier argument and returns a constant replacement token value.
pub fn ignoreIdent<T, U>(_ignored: T, replacement: U): U {
    return replacement;
}

/// Migrated from Rust `count_ident!` macro in `impl_macros.rs`.
/// Counts the number of identifiers/items in a list.
pub fn countIdent(items: []const string): usize {
    return items.len;
}
