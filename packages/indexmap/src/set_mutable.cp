// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Opt-in mutable value access trait (`MutableValues`) for `IndexSet`
// ported 1:1 from Rust `indexmap-2.14.2/src/set/mutable.rs`.

import { RandomState } from "./util.cp";
import { IndexSet, SetFullEntry } from "./set.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;

/// Opt-in mutable access to `IndexSet` values.
///
/// Mirrors `indexmap::set::MutableValues` (`src/set/mutable.rs`).
///
/// These methods expose mutable access to set values, which requires care: it is a
/// logic error to mutate a value in a way that changes its hash or equality relative
/// to other values in the set without rebuilding the hash table.
pub trait MutableValues<T> {
    /// Return `(index, value)` for `value` with mutable replacement capability
    /// (mirrors `MutableValues::get_full_mut2`).
    fn getFullMut2(*_, value: T): SetFullEntry<T>?;

    /// Return the value at dense index `idx` for mutable inspection/replacement
    /// (mirrors `MutableValues::get_index_mut2`).
    fn getIndexMut2(*_, idx: usize): T?;

    /// Retain only elements for which `keep(*value)` returns `true`, preserving order
    /// (mirrors `MutableValues::retain2`).
    fn retain2(*_, keep: fn(*T): bool);
}

/// Concrete `IndexSet<u64, RandomState>` specialization for `MutableValues`.
pub type MutableSetU64 = IndexSet<u64, RandomState>;
/// Concrete `IndexSet<string, RandomState>` specialization for `MutableValues`.
pub type MutableSetStr = IndexSet<string, RandomState>;

/// Concrete `MutableValues` implementation for `MutableSetU64`.
impl MutableValues<u64> for MutableSetU64 {
    fn getFullMut2(*_, value: u64): SetFullEntry<u64>? {
        return _.getFull(value);
    }

    fn getIndexMut2(*_, idx: usize): u64? {
        return _.getIndex(idx);
    }

    fn retain2(*_, keep: fn(*u64): bool) {
        let n = _.map.core.len();
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        let slice = _.map.core.asEntriesMut();
        while (read_idx < n) {
            if (keep(*slice[read_idx].key)) {
                if (write_idx != read_idx) {
                    slice[write_idx] = slice[read_idx];
                }
                write_idx += 1;
            }
            read_idx += 1;
        }
        if (write_idx < n) {
            _.map.core.entries.truncate(write_idx);
            _.map.core.rebuildHashTable();
        }
    }
}

/// Concrete `MutableValues` implementation for `MutableSetStr`.
impl MutableValues<string> for MutableSetStr {
    fn getFullMut2(*_, value: string): SetFullEntry<string>? {
        return _.getFull(value);
    }

    fn getIndexMut2(*_, idx: usize): string? {
        return _.getIndex(idx);
    }

    fn retain2(*_, keep: fn(*string): bool) {
        let n = _.map.core.len();
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        let slice = _.map.core.asEntriesMut();
        while (read_idx < n) {
            if (keep(*slice[read_idx].key)) {
                if (write_idx != read_idx) {
                    slice[write_idx] = slice[read_idx];
                }
                write_idx += 1;
            }
            read_idx += 1;
        }
        if (write_idx < n) {
            _.map.core.entries.truncate(write_idx);
            _.map.core.rebuildHashTable();
        }
    }
}

/// Generic `MutableValues::get_index_mut2` helper for any `IndexSet<T, S>`.
pub fn setGetIndexMut2<T, S>(set: *IndexSet<T, S>, idx: usize): *T? {
    if (idx >= set.map.core.len()) {
        return null;
    }
    let slice = set.map.core.asEntriesMut();
    return *slice[idx].key;
}

/// Generic `MutableValues::retain2` helper for any `IndexSet<T, S>`.
pub fn setRetain2<T, S>(set: *IndexSet<T, S>, keep: fn(*T): bool) {
    let n = set.map.core.len();
    let write_idx: usize = 0;
    let read_idx: usize = 0;
    let slice = set.map.core.asEntriesMut();
    while (read_idx < n) {
        if (keep(*slice[read_idx].key)) {
            if (write_idx != read_idx) {
                slice[write_idx] = slice[read_idx];
            }
            write_idx += 1;
        }
        read_idx += 1;
    }
    if (write_idx < n) {
        set.map.core.entries.truncate(write_idx);
        set.map.core.rebuildHashTable();
    }
}

/// Mutate the element at dense index `idx` in-place via `f(*elem)`.
pub fn setMutateValueAt<T, S>(set: *IndexSet<T, S>, idx: usize, f: fn(*T)): bool {
    if (idx >= set.map.core.len()) {
        return false;
    }
    let slice = set.map.core.asEntriesMut();
    f(*slice[idx].key);
    return true;
}
