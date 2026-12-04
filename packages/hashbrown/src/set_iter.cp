// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// HashSet iterator suite: `SetIter<T>`, `SetIntoIter<T>`, `SetDrain<T>`,
// `SetExtractIf<T>`, `Intersection<T>`, `Difference<T>`,
// `SymmetricDifference<T>`, and `Union<T>` migrated 1:1 from hashbrown 0.14.5
// (`src/set.rs`).


/// Compile-time feature flag: enables `HashSet` iterator types.
pub const FEATURE_SET_ITER: bool = true;

// ============================================================================
// SetIter, SetIntoIter, SetDrain, SetExtractIf
// ============================================================================

/// An iterator over the items of a `HashSet<T>` in arbitrary order.
///
/// Mirrors `hashbrown::hash_set::Iter`.
@cfg(FEATURE_SET_ITER)
pub struct SetIter<T> {
    /// Snapshot of live set elements.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `SetIter<T>` from `items`.
    pub static fn new(items: Vec<T>): SetIter<T> {
        return SetIter<T> { items: items, pos: 0 };
    }

    /// Advances the iterator and returns the next element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the exact number of remaining elements (`ExactSizeIterator::len`).
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if no elements remain.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Clones this iterator at its current cursor position.
    pub fn cloneIter(): SetIter<T> {
        let copy: Vec<T> = [];
        let i: usize = 0;
        while (i < _.items.len) {
            copy.push(_.items[i]);
            i = i + 1;
        }
        return SetIter<T> { items: copy, pos: _.pos };
    }

    /// Collects all remaining elements into a `Vec<T>`.
    pub fn collect(*_): Vec<T> {
        let out: Vec<T> = [];
        while (_.pos < _.items.len) {
            out.push(_.items[_.pos]);
            _.pos = _.pos + 1;
        }
        return out;
    }
}

/// An owning iterator over the items of a `HashSet<T>`.
///
/// Mirrors `hashbrown::hash_set::IntoIter`.
@cfg(FEATURE_SET_ITER)
pub struct SetIntoIter<T> {
    /// Owned set elements.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `SetIntoIter<T>`.
    pub static fn new(items: Vec<T>): SetIntoIter<T> {
        return SetIntoIter<T> { items: items, pos: 0 };
    }

    /// Yields the next owned element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the exact number of remaining elements.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// A draining iterator over the items of a `HashSet<T>`.
///
/// Mirrors `hashbrown::hash_set::Drain`.
@cfg(FEATURE_SET_ITER)
pub struct SetDrain<T> {
    /// Drained set elements.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `SetDrain<T>`.
    pub static fn new(items: Vec<T>): SetDrain<T> {
        return SetDrain<T> { items: items, pos: 0 };
    }

    /// Yields the next drained element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the exact number of remaining drained elements.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// A conditional extraction iterator over the items of a `HashSet<T>`.
///
/// Mirrors `hashbrown::hash_set::ExtractIf`.
@cfg(FEATURE_SET_ITER)
pub struct SetExtractIf<T> {
    /// Elements extracted by the predicate.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `SetExtractIf<T>`.
    pub static fn new(items: Vec<T>): SetExtractIf<T> {
        return SetExtractIf<T> { items: items, pos: 0 };
    }

    /// Yields the next extracted element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the exact number of remaining extracted elements.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

// ============================================================================
// Set Algebra Iterators: Intersection, Difference, SymmetricDifference, Union
// ============================================================================

/// A lazy/materialized iterator producing elements in the intersection of two `HashSet<T>`s
/// (`self ∩ other`).
///
/// Mirrors `hashbrown::hash_set::Intersection`.
@cfg(FEATURE_SET_ITER)
pub struct Intersection<T> {
    /// Elements present in both sets.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs an `Intersection<T>` iterator.
    pub static fn new(items: Vec<T>): Intersection<T> {
        return Intersection<T> { items: items, pos: 0 };
    }

    /// Yields the next element in the intersection, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the remaining number of elements in the intersection.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Clones this `Intersection` iterator.
    pub fn cloneIter(): Intersection<T> {
        let copy: Vec<T> = [];
        let i: usize = 0;
        while (i < _.items.len) {
            copy.push(_.items[i]);
            i = i + 1;
        }
        return Intersection<T> { items: copy, pos: _.pos };
    }

    /// Collects all remaining intersection elements into a `Vec<T>`.
    pub fn collect(*_): Vec<T> {
        let out: Vec<T> = [];
        while (_.pos < _.items.len) {
            out.push(_.items[_.pos]);
            _.pos = _.pos + 1;
        }
        return out;
    }
}

/// An iterator producing elements in the difference of two `HashSet<T>`s
/// (`self \ other`: values in `self` but not in `other`).
///
/// Mirrors `hashbrown::hash_set::Difference`.
@cfg(FEATURE_SET_ITER)
pub struct Difference<T> {
    /// Elements present in `self` and absent from `other`.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `Difference<T>` iterator.
    pub static fn new(items: Vec<T>): Difference<T> {
        return Difference<T> { items: items, pos: 0 };
    }

    /// Yields the next element in the difference, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the remaining number of elements in the difference.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Clones this `Difference` iterator.
    pub fn cloneIter(): Difference<T> {
        let copy: Vec<T> = [];
        let i: usize = 0;
        while (i < _.items.len) {
            copy.push(_.items[i]);
            i = i + 1;
        }
        return Difference<T> { items: copy, pos: _.pos };
    }

    /// Collects all remaining difference elements into a `Vec<T>`.
    pub fn collect(*_): Vec<T> {
        let out: Vec<T> = [];
        while (_.pos < _.items.len) {
            out.push(_.items[_.pos]);
            _.pos = _.pos + 1;
        }
        return out;
    }
}

/// An iterator producing elements in the symmetric difference of two `HashSet<T>`s
/// (`(self \ other) ∪ (other \ self)`).
///
/// Mirrors `hashbrown::hash_set::SymmetricDifference`.
@cfg(FEATURE_SET_ITER)
pub struct SymmetricDifference<T> {
    /// Elements present in exactly one of `self` or `other`.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `SymmetricDifference<T>` iterator.
    pub static fn new(items: Vec<T>): SymmetricDifference<T> {
        return SymmetricDifference<T> { items: items, pos: 0 };
    }

    /// Yields the next element in the symmetric difference, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the remaining number of elements in the symmetric difference.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Clones this `SymmetricDifference` iterator.
    pub fn cloneIter(): SymmetricDifference<T> {
        let copy: Vec<T> = [];
        let i: usize = 0;
        while (i < _.items.len) {
            copy.push(_.items[i]);
            i = i + 1;
        }
        return SymmetricDifference<T> { items: copy, pos: _.pos };
    }

    /// Collects all remaining symmetric difference elements into a `Vec<T>`.
    pub fn collect(*_): Vec<T> {
        let out: Vec<T> = [];
        while (_.pos < _.items.len) {
            out.push(_.items[_.pos]);
            _.pos = _.pos + 1;
        }
        return out;
    }
}

/// An iterator producing elements in the union of two `HashSet<T>`s
/// (`self ∪ other`, yielding each unique element once).
///
/// Mirrors `hashbrown::hash_set::Union`.
@cfg(FEATURE_SET_ITER)
pub struct Union<T> {
    /// Unique elements from `self` followed by elements in `other \ self`.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `Union<T>` iterator.
    pub static fn new(items: Vec<T>): Union<T> {
        return Union<T> { items: items, pos: 0 };
    }

    /// Yields the next element in the union, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the remaining number of elements in the union.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Clones this `Union` iterator.
    pub fn cloneIter(): Union<T> {
        let copy: Vec<T> = [];
        let i: usize = 0;
        while (i < _.items.len) {
            copy.push(_.items[i]);
            i = i + 1;
        }
        return Union<T> { items: copy, pos: _.pos };
    }

    /// Collects all remaining union elements into a `Vec<T>`.
    pub fn collect(*_): Vec<T> {
        let out: Vec<T> = [];
        while (_.pos < _.items.len) {
            out.push(_.items[_.pos]);
            _.pos = _.pos + 1;
        }
        return out;
    }
}
