// packages/enum-map/src/iter.cp — Double-ended iterators for EnumMap<K, V>
// Mirrors crates.io/enum-map src/iter.rs: Iter, IterMut, IntoIter, Values, ValuesMut, IntoValues, Keys.

import {
    Entry,
    EntryRef,
    EntryMut,
    EnumStorage,
    enumLen,
    fromUsize,
} from "./internal.cp";

/// Immutable double-ended iterator over `(K, *const V)` entries in an `EnumMap<K, V>`.
pub struct Iter<K, V> {
    slice: []const V;
    front: usize;
    back: usize;

    pub static fn init(slice: []const V): Iter<K, V> {
        return Iter<K, V> {
            slice: slice,
            front: 0,
            back: slice.len,
        };
    }

    pub fn len(): usize {
        return if (_.back >= _.front) _.back - _.front else 0;
    }

    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    pub fn next(*_): EntryRef<K, V>? {
        if (_.front >= _.back) return null;
        const idx = _.front;
        _.front += 1;
        return EntryRef<K, V> {
            key: fromUsize(K, idx),
            value: &_.slice[idx],
        };
    }

    pub fn nextBack(*_): EntryRef<K, V>? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        const idx = _.back;
        return EntryRef<K, V> {
            key: fromUsize(K, idx),
            value: &_.slice[idx],
        };
    }

    pub fn peek(*_): EntryRef<K, V>? {
        if (_.front >= _.back) return null;
        return EntryRef<K, V> {
            key: fromUsize(K, _.front),
            value: &_.slice[_.front],
        };
    }

    pub fn peekBack(*_): EntryRef<K, V>? {
        if (_.front >= _.back) return null;
        const idx = _.back - 1;
        return EntryRef<K, V> {
            key: fromUsize(K, idx),
            value: &_.slice[idx],
        };
    }

    pub fn nth(*_, n: usize): EntryRef<K, V>? {
        if (n >= _.len()) {
            _.front = _.back;
            return null;
        }
        _.front += n;
        return _.next();
    }

    pub fn nthBack(*_, n: usize): EntryRef<K, V>? {
        if (n >= _.len()) {
            _.back = _.front;
            return null;
        }
        _.back -= n;
        return _.nextBack();
    }

    pub fn count(*_): usize {
        const rem = _.len();
        _.front = _.back;
        return rem;
    }

    pub fn reset(*_) {
        _.front = 0;
        _.back = _.slice.len;
    }
}

/// Mutable double-ended iterator over `(K, *V)` entries in an `EnumMap<K, V>`.
pub struct IterMut<K, V> {
    slice: []V;
    front: usize;
    back: usize;

    pub static fn init(slice: []V): IterMut<K, V> {
        return IterMut<K, V> {
            slice: slice,
            front: 0,
            back: slice.len,
        };
    }

    pub fn len(): usize {
        return if (_.back >= _.front) _.back - _.front else 0;
    }

    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    pub fn next(*_): EntryMut<K, V>? {
        if (_.front >= _.back) return null;
        const idx = _.front;
        _.front += 1;
        return EntryMut<K, V> {
            key: fromUsize(K, idx),
            value: &_.slice[idx],
        };
    }

    pub fn nextBack(*_): EntryMut<K, V>? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        const idx = _.back;
        return EntryMut<K, V> {
            key: fromUsize(K, idx),
            value: &_.slice[idx],
        };
    }

    pub fn nth(*_, n: usize): EntryMut<K, V>? {
        if (n >= _.len()) {
            _.front = _.back;
            return null;
        }
        _.front += n;
        return _.next();
    }

    pub fn nthBack(*_, n: usize): EntryMut<K, V>? {
        if (n >= _.len()) {
            _.back = _.front;
            return null;
        }
        _.back -= n;
        return _.nextBack();
    }

    pub fn count(*_): usize {
        const rem = _.len();
        _.front = _.back;
        return rem;
    }

    pub fn reset(*_) {
        _.front = 0;
        _.back = _.slice.len;
    }
}

/// Owning double-ended iterator over `(K, V)` pairs moved out of an `EnumMap<K, V>`.
pub struct IntoIter<K, V> {
    array: EnumStorage(K, V);
    front: usize;
    back: usize;

    pub static fn init(arr: EnumStorage(K, V)): IntoIter<K, V> {
        return IntoIter<K, V> {
            array: arr,
            front: 0,
            back: enumLen(K),
        };
    }

    pub fn len(): usize {
        return if (_.back >= _.front) _.back - _.front else 0;
    }

    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    pub fn next(*_): Entry<K, V>? {
        if (_.front >= _.back) return null;
        const idx = _.front;
        _.front += 1;
        return Entry<K, V> {
            key: fromUsize(K, idx),
            value: _.array[idx],
        };
    }

    pub fn nextBack(*_): Entry<K, V>? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        const idx = _.back;
        return Entry<K, V> {
            key: fromUsize(K, idx),
            value: _.array[idx],
        };
    }

    pub fn asSlice(*_): []const V {
        return _.array[_.front .. _.back];
    }

    pub fn asMutSlice(*_): []V {
        return _.array[_.front .. _.back];
    }

    pub fn nth(*_, n: usize): Entry<K, V>? {
        if (n >= _.len()) {
            _.front = _.back;
            return null;
        }
        _.front += n;
        return _.next();
    }

    pub fn clear(*_) {
        _.front = _.back;
    }
}

/// Immutable double-ended iterator over `*const V` values of an `EnumMap`.
pub struct Values<V> {
    slice: []const V;
    front: usize;
    back: usize;

    pub static fn init(slice: []const V): Values<V> {
        return Values<V> {
            slice: slice,
            front: 0,
            back: slice.len,
        };
    }

    pub fn len(): usize {
        return if (_.back >= _.front) _.back - _.front else 0;
    }

    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    pub fn next(*_): (*const V)? {
        if (_.front >= _.back) return null;
        const idx = _.front;
        _.front += 1;
        return &_.slice[idx];
    }

    pub fn nextBack(*_): (*const V)? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        return &_.slice[_.back];
    }

    pub fn asSlice(): []const V {
        return _.slice[_.front .. _.back];
    }

    pub fn nth(*_, n: usize): (*const V)? {
        if (n >= _.len()) {
            _.front = _.back;
            return null;
        }
        _.front += n;
        return _.next();
    }
}

/// Mutable double-ended iterator over `*V` values of an `EnumMap`.
pub struct ValuesMut<V> {
    slice: []V;
    front: usize;
    back: usize;

    pub static fn init(slice: []V): ValuesMut<V> {
        return ValuesMut<V> {
            slice: slice,
            front: 0,
            back: slice.len,
        };
    }

    pub fn len(): usize {
        return if (_.back >= _.front) _.back - _.front else 0;
    }

    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    pub fn next(*_): (*V)? {
        if (_.front >= _.back) return null;
        const idx = _.front;
        _.front += 1;
        return &_.slice[idx];
    }

    pub fn nextBack(*_): (*V)? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        return &_.slice[_.back];
    }

    pub fn asSlice(): []const V {
        return _.slice[_.front .. _.back];
    }

    pub fn asMutSlice(*_): []V {
        return _.slice[_.front .. _.back];
    }

    pub fn nth(*_, n: usize): (*V)? {
        if (n >= _.len()) {
            _.front = _.back;
            return null;
        }
        _.front += n;
        return _.next();
    }
}

/// Owning double-ended iterator over `V` values moved out of an `EnumMap<K, V>`.
pub struct IntoValues<K, V> {
    inner: IntoIter<K, V>;

    pub static fn init(arr: EnumStorage(K, V)): IntoValues<K, V> {
        return IntoValues<K, V> {
            inner: IntoIter<K, V>.init(arr),
        };
    }

    pub fn len(): usize { return _.inner.len(); }
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }

    pub fn next(*_): V? {
        if (entry := _.inner.next()) {
            return entry.value;
        }
        return null;
    }

    pub fn nextBack(*_): V? {
        if (entry := _.inner.nextBack()) {
            return entry.value;
        }
        return null;
    }

    pub fn asSlice(*_): []const V {
        return _.inner.asSlice();
    }

    pub fn asMutSlice(*_): []V {
        return _.inner.asMutSlice();
    }
}

/// Double-ended iterator over all variants of a finite enum type `K`.
pub struct Keys<K> {
    front: usize;
    back: usize;

    pub static fn init(): Keys<K> {
        return Keys<K> {
            front: 0,
            back: enumLen(K),
        };
    }

    pub fn len(): usize {
        return if (_.back >= _.front) _.back - _.front else 0;
    }

    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    pub fn next(*_): K? {
        if (_.front >= _.back) return null;
        const idx = _.front;
        _.front += 1;
        return fromUsize(K, idx);
    }

    pub fn nextBack(*_): K? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        return fromUsize(K, _.back);
    }

    pub fn nth(*_, n: usize): K? {
        if (n >= _.len()) {
            _.front = _.back;
            return null;
        }
        _.front += n;
        return _.next();
    }
}
