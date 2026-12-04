// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http::header_map_entry — `Entry`, `OccupiedEntry`, `VacantEntry`, `GetAll`, `Iter`, `Keys`, `Values`, `Drain`, `IntoIter`
// 1:1 parity port of crates.io `http` v1.5.0 `src/header/map.rs` (Entry API & Iterators).

import { HeaderName } from "./header_name.cp";
import { HeaderValue } from "./header_value.cp";
import {
    HeaderMap,
    HEADER_MAP_ENTRY_CAP,
    HEADER_MAP_EXTRA_CAP,
    POS_NONE,
    Link,
    Links,
    Bucket,
    ExtraValue,
    Pos,
    MaxSizeReached,
    InsertPhaseOneKind,
    DISPLACEMENT_THRESHOLD,
} from "./header_map.cp";

const FEATURE_STD: bool = true;

/// A `(HeaderName, HeaderValue)` pair yielded by `HeaderMap` iterators.
@[Copy, Clone, Debug]
pub struct HeaderPair {
    /// Header field name.
    pub name: HeaderName,
    /// Header field value.
    pub value: HeaderValue,
}

/// Optional-key header pair yielded by `IntoIter` / `Drain` (where `name` is
/// `Some` on the first value of a multi-valued header and `null` on subsequent values).
@[Copy, Clone, Debug]
pub struct DrainHeaderPair {
    /// Header name for the first value of a group, or `null` for extra values.
    pub name: HeaderName?,
    /// Header field value.
    pub value: HeaderValue,
}

/// Cursor tracking position within a bucket's primary + extra-value linked list (`Cursor`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum ValueCursor {
    /// Positioned at the primary value in `Bucket`.
    Head(usize),
    /// Positioned at a node in `extra_values`.
    Extra(u16),
    /// Iteration finished.
    Done,
}

/// A view to all values stored in a single entry (`http::header::GetAll`).
@[Copy, Clone, Debug]
pub struct GetAll {
    /// Index of the primary bucket in `HeaderMap.entries` (or `POS_NONE` if absent).
    pub entry_idx: u16,
    /// Total number of values associated with this key.
    pub total_values: usize,

    /// Construct a `GetAll` view for `key` in `map`.
    pub static fn fromMap(map: HeaderMap, key: HeaderName): GetAll {
        if (found := map.find(key)) {
            return GetAll {
                entry_idx: found.entry_idx as u16,
                total_values: map.valueCountFor(key),
            };
        }
        return GetAll {
            entry_idx: POS_NONE,
            total_values: 0,
        };
    }

    /// Return `true` if there are no values in this view.
    pub fn isEmpty(): bool {
        return _.entry_idx == POS_NONE || _.total_values == 0;
    }

    /// Return the number of values in this view.
    pub fn len(): usize {
        return _.total_values;
    }

    /// Return a `ValueIter` over all values in this `GetAll` view.
    pub fn iter(): ValueIter {
        if (_.entry_idx == POS_NONE) {
            return ValueIter {
                entry_idx: POS_NONE,
                cursor: ValueCursor.Done,
                remaining: 0,
            };
        }
        return ValueIter {
            entry_idx: _.entry_idx,
            cursor: ValueCursor.Head(_.entry_idx as usize),
            remaining: _.total_values,
        };
    }
}

/// An iterator over all values associated with a single header name (`http::header::ValueIter`).
@[Copy, Clone, Debug]
pub struct ValueIter {
    /// Primary bucket index.
    pub entry_idx: u16,
    /// Current cursor position.
    pub cursor: ValueCursor,
    /// Remaining value count.
    pub remaining: usize,

    /// Advance the iterator and return the next `HeaderValue` from `map`, or `null`.
    pub fn next(*_, map: HeaderMap): HeaderValue? {
        match (_.cursor) {
            ValueCursor.Done => return null,
            ValueCursor.Head(idx) => {
                if (!map.entries[idx].occupied) {
                    _.cursor = ValueCursor.Done;
                    _.remaining = 0;
                    return null;
                }
                const val = map.entries[idx].value;
                if (map.entries[idx].links.has_links) {
                    _.cursor = ValueCursor.Extra(map.entries[idx].links.next);
                } else {
                    _.cursor = ValueCursor.Done;
                }
                if (_.remaining > 0) {
                    _.remaining -= 1;
                }
                return val;
            }
            ValueCursor.Extra(extra_idx) => {
                if (extra_idx == POS_NONE || !map.extra_values[extra_idx as usize].occupied) {
                    _.cursor = ValueCursor.Done;
                    _.remaining = 0;
                    return null;
                }
                const val = map.extra_values[extra_idx as usize].value;
                match (map.extra_values[extra_idx as usize].next) {
                    Link.Extra(nxt) => { _.cursor = ValueCursor.Extra(nxt); }
                    _ => { _.cursor = ValueCursor.Done; }
                }
                if (_.remaining > 0) {
                    _.remaining -= 1;
                }
                return val;
            }
        }
    }

    /// Return the exact remaining number of values (`size_hint`).
    pub fn sizeHint(): usize {
        return _.remaining;
    }
}

/// Mutable iterator over all values for a single header name (`http::header::ValueIterMut`).
@[Copy, Clone, Debug]
pub struct ValueIterMut {
    /// Underlying cursor iterator.
    pub inner: ValueIter,

    /// Construct a `ValueIterMut` for a bucket index.
    pub static fn forEntry(entry_idx: usize, total: usize): ValueIterMut {
        return ValueIterMut {
            inner: ValueIter {
                entry_idx: entry_idx as u16,
                cursor: ValueCursor.Head(entry_idx),
                remaining: total,
            },
        };
    }

    /// Advance and return the next `HeaderValue` from `map`.
    pub fn next(*_, map: HeaderMap): HeaderValue? {
        return _.inner.next(map);
    }

    /// Replace the current value at `cursor` in `map` if positioned at a valid slot.
    pub fn setCurrent(*_, map: *HeaderMap, val: HeaderValue): bool {
        match (_.inner.cursor) {
            ValueCursor.Head(idx) => {
                if (map.entries[idx].occupied) {
                    map.entries[idx].value = val;
                    return true;
                }
                return false;
            }
            ValueCursor.Extra(extra_idx) => {
                if (extra_idx != POS_NONE && map.extra_values[extra_idx as usize].occupied) {
                    map.extra_values[extra_idx as usize].value = val;
                    return true;
                }
                return false;
            }
            ValueCursor.Done => return false,
        }
    }
}

/// A draining iterator over all values of a removed entry (`http::header::ValueDrain`).
@[Copy, Clone, Debug]
pub struct ValueDrain {
    /// Buffered drained values.
    pub values: [16]HeaderValue,
    /// Number of valid drained values.
    pub len_vals: usize,
    /// Current read position.
    pub pos: usize,

    /// Construct an empty `ValueDrain`.
    pub static fn empty(): ValueDrain {
        return ValueDrain {
            values: [HeaderValue.empty(); 16],
            len_vals: 0,
            pos: 0,
        };
    }

    /// Append a drained value into the buffer.
    pub fn push(*_, val: HeaderValue) {
        if (_.len_vals < 16) {
            _.values[_.len_vals] = val;
            _.len_vals += 1;
        }
    }

    /// Yield the next drained value, or `null` when exhausted.
    pub fn next(*_): HeaderValue? {
        if (_.pos >= _.len_vals) {
            return null;
        }
        const v = _.values[_.pos];
        _.pos += 1;
        return v;
    }

    /// Yield the last remaining drained value (`DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): HeaderValue? {
        if (_.pos >= _.len_vals) {
            return null;
        }
        _.len_vals -= 1;
        return _.values[_.len_vals];
    }

    /// Return the remaining number of drained values.
    pub fn len(): usize {
        if (_.len_vals >= _.pos) {
            return _.len_vals - _.pos;
        }
        return 0;
    }
}

/// A view into a single vacant entry in a `HeaderMap` (`http::header::VacantEntry`).
@[Copy, Clone, Debug]
pub struct VacantEntry {
    /// Key to be inserted.
    pub entry_key: HeaderName,
    /// Robin Hood probe slot computed during Phase 1.
    pub probe: usize,
    /// Whether this insertion requires Robin Hood displacement.
    pub robinhood: bool,

    /// Returns a copy of the key that would be used when inserting a value.
    pub fn key(): HeaderName {
        return _.entry_key;
    }

    /// Take ownership of the key (`into_key`).
    pub fn intoKey(): HeaderName {
        return _.entry_key;
    }

    /// Insert `value` into the map at this vacant entry.
    pub fn insert(map: *HeaderMap, value: HeaderValue): HeaderValue {
        * = map.insert(_.entry_key, value);
        return value;
    }

    /// Insert `value` into the map and return an `OccupiedEntry` (`insert_entry`).
    pub fn insertEntry(map: *HeaderMap, value: HeaderValue): OccupiedEntry? {
        * = map.insert(_.entry_key, value);
        if (found := map.find(_.entry_key)) {
            return OccupiedEntry {
                entry_key: _.entry_key,
                probe: found.probe,
                entry_idx: found.entry_idx,
            };
        }
        return null;
    }
}

/// A view into a single occupied entry in a `HeaderMap` (`http::header::OccupiedEntry`).
@[Copy, Clone, Debug]
pub struct OccupiedEntry {
    /// Key of the occupied entry.
    pub entry_key: HeaderName,
    /// Robin Hood index table slot.
    pub probe: usize,
    /// Primary bucket index in `HeaderMap.entries`.
    pub entry_idx: usize,

    /// Returns a copy of the entry's key.
    pub fn key(): HeaderName {
        return _.entry_key;
    }

    /// Gets the first value in the entry.
    pub fn get(map: HeaderMap): HeaderValue {
        return map.entries[_.entry_idx].value;
    }

    /// Replace the first value in the entry in place (`get_mut` equivalent).
    pub fn setFirst(map: *HeaderMap, val: HeaderValue) {
        map.entries[_.entry_idx].value = val;
    }

    /// Sets the value of the entry, removing any extra values, and returns the previous first value.
    pub fn insert(map: *HeaderMap, value: HeaderValue): HeaderValue {
        const prev = map.entries[_.entry_idx].value;
        map.drainExtraValues(_.entry_idx);
        map.entries[_.entry_idx].value = value;
        return prev;
    }

    /// Appends a new value to the entry without overwriting existing values.
    pub fn append(map: *HeaderMap, value: HeaderValue): bool {
        return map.append(_.entry_key, value);
    }

    /// Removes the entry from the map and returns the first value.
    pub fn remove(map: *HeaderMap): HeaderValue {
        if (v := map.remove(_.entry_key)) {
            return v;
        }
        return HeaderValue.empty();
    }

    /// Removes the entry from the map and returns `(HeaderName, HeaderValue)`.
    pub fn removeEntry(map: *HeaderMap): HeaderPair {
        const val = _.remove(map);
        return HeaderPair {
            name: _.entry_key,
            value: val,
        };
    }

    /// Removes the entry from the map and returns a `ValueDrain` over all its values (`remove_entry_mult`).
    pub fn removeEntryMult(map: *HeaderMap): ValueDrain {
        let drain = ValueDrain.empty();
        if (map.entries[_.entry_idx].occupied) {
            drain.push(map.entries[_.entry_idx].value);
            if (map.entries[_.entry_idx].links.has_links) {
                let cur_idx = map.entries[_.entry_idx].links.next;
                let guard: usize = 0;
                while (cur_idx != POS_NONE && guard < HEADER_MAP_EXTRA_CAP) : (guard += 1) {
                    drain.push(map.extra_values[cur_idx as usize].value);
                    match (map.extra_values[cur_idx as usize].next) {
                        Link.Extra(nxt) => { cur_idx = nxt; }
                        _ => { cur_idx = POS_NONE; }
                    }
                }
            }
            * = map.remove(_.entry_key);
        }
        return drain;
    }

    /// Return a `ValueIter` over all values stored in this occupied entry.
    pub fn iter(map: HeaderMap): ValueIter {
        return GetAll.fromMap(map, _.entry_key).iter();
    }
}

/// A view into a single location in a `HeaderMap`, which may be vacant or occupied (`http::header::Entry`).
@[Copy, Clone, Debug]
pub enum Entry {
    /// An occupied entry.
    Occupied(OccupiedEntry),
    /// A vacant entry.
    Vacant(VacantEntry),

    /// Look up or prepare an `Entry` for `hdr_key` in `map` (`HeaderMap::entry`).
    pub static fn fromMap(map: HeaderMap, hdr_key: HeaderName): Entry {
        const phase1 = map.insertPhaseOne(hdr_key);
        match (phase1.kind) {
            InsertPhaseOneKind.Occupied => {
                return Entry.Occupied(OccupiedEntry {
                    entry_key: hdr_key,
                    probe: phase1.probe,
                    entry_idx: phase1.pos,
                });
            }
            InsertPhaseOneKind.RobinHood => {
                return Entry.Vacant(VacantEntry {
                    entry_key: hdr_key,
                    probe: phase1.probe,
                    robinhood: true,
                });
            }
            _ => {
                return Entry.Vacant(VacantEntry {
                    entry_key: hdr_key,
                    probe: phase1.probe,
                    robinhood: false,
                });
            }
        }
    }

    /// Returns the key of this entry.
    pub fn key(): HeaderName {
        match (_) {
            Entry.Occupied(o) => return o.key(),
            Entry.Vacant(v) => return v.key(),
        }
    }

    /// Ensures a value is in the entry by inserting `default_val` if empty,
    /// returning the resulting `HeaderValue`.
    pub fn orInsert(map: *HeaderMap, default_val: HeaderValue): HeaderValue {
        match (_) {
            Entry.Occupied(o) => return o.get(map.*),
            Entry.Vacant(v) => return v.insert(map, default_val),
        }
    }

    /// Return `true` if this entry is occupied.
    pub fn isOccupied(): bool {
        match (_) {
            Entry.Occupied(_) => return true,
            Entry.Vacant(_) => return false,
        }
    }

    /// Return `true` if this entry is vacant.
    pub fn isVacant(): bool {
        match (_) {
            Entry.Occupied(_) => return false,
            Entry.Vacant(_) => return true,
        }
    }
}

/// An iterator over all `(HeaderName, HeaderValue)` entries in a `HeaderMap` (`http::header::Iter`).
@[Copy, Clone, Debug]
pub struct Iter {
    /// Current bucket index in `0..HEADER_MAP_ENTRY_CAP`.
    pub entry_idx: usize,
    /// Cursor within current bucket's extra-value chain (`POS_NONE` means head not yet emitted).
    pub extra_cursor: u16,
    /// Whether the head of `entry_idx` has already been emitted.
    pub head_emitted: bool,

    /// Construct a new `Iter` starting at the beginning of a `HeaderMap`.
    pub static fn new(): Iter {
        return Iter {
            entry_idx: 0,
            extra_cursor: POS_NONE,
            head_emitted: false,
        };
    }

    /// Advance and return the next `HeaderPair` from `map`, or `null`.
    pub fn next(*_, map: HeaderMap): HeaderPair? {
        while (_.entry_idx < HEADER_MAP_ENTRY_CAP) {
            const idx = _.entry_idx;
            if (!map.entries[idx].occupied) {
                _.entry_idx += 1;
                _.head_emitted = false;
                _.extra_cursor = POS_NONE;
                continue;
            }
            if (!_.head_emitted) {
                _.head_emitted = true;
                if (map.entries[idx].links.has_links) {
                    _.extra_cursor = map.entries[idx].links.next;
                } else {
                    _.extra_cursor = POS_NONE;
                }
                return HeaderPair {
                    name: map.entries[idx].key,
                    value: map.entries[idx].value,
                };
            }
            if (_.extra_cursor != POS_NONE) {
                const cur = _.extra_cursor;
                const val = map.extra_values[cur as usize].value;
                match (map.extra_values[cur as usize].next) {
                    Link.Extra(nxt) => { _.extra_cursor = nxt; }
                    _ => { _.extra_cursor = POS_NONE; }
                }
                return HeaderPair {
                    name: map.entries[idx].key,
                    value: val,
                };
            }
            _.entry_idx += 1;
            _.head_emitted = false;
            _.extra_cursor = POS_NONE;
        }
        return null;
    }
}

/// Mutable iterator over all `(HeaderName, HeaderValue)` entries (`http::header::IterMut`).
@[Copy, Clone, Debug]
pub struct IterMut {
    /// Underlying iteration state.
    pub inner: Iter,

    /// Construct a new `IterMut`.
    pub static fn new(): IterMut {
        return IterMut { inner: Iter.new() };
    }

    /// Advance and return the next `HeaderPair` from `map`.
    pub fn next(*_, map: HeaderMap): HeaderPair? {
        return _.inner.next(map);
    }
}

/// An iterator over distinct `HeaderName` keys in a `HeaderMap` (`http::header::Keys`).
@[Copy, Clone, Debug]
pub struct Keys {
    /// Current bucket index.
    pub entry_idx: usize,

    /// Construct a new `Keys` iterator.
    pub static fn new(): Keys {
        return Keys { entry_idx: 0 };
    }

    /// Advance and return the next distinct `HeaderName`, or `null`.
    pub fn next(*_, map: HeaderMap): HeaderName? {
        while (_.entry_idx < HEADER_MAP_ENTRY_CAP) {
            const idx = _.entry_idx;
            _.entry_idx += 1;
            if (map.entries[idx].occupied) {
                return map.entries[idx].key;
            }
        }
        return null;
    }
}

/// An iterator over all `HeaderValue` values in a `HeaderMap` (`http::header::Values`).
@[Copy, Clone, Debug]
pub struct Values {
    /// Underlying pair iterator.
    pub inner: Iter,

    /// Construct a new `Values` iterator.
    pub static fn new(): Values {
        return Values { inner: Iter.new() };
    }

    /// Advance and return the next `HeaderValue`, or `null`.
    pub fn next(*_, map: HeaderMap): HeaderValue? {
        if (pair := _.inner.next(map)) {
            return pair.value;
        }
        return null;
    }
}

/// Mutable iterator over all `HeaderValue` values (`http::header::ValuesMut`).
@[Copy, Clone, Debug]
pub struct ValuesMut {
    /// Underlying pair iterator.
    pub inner: Iter,

    /// Construct a new `ValuesMut` iterator.
    pub static fn new(): ValuesMut {
        return ValuesMut { inner: Iter.new() };
    }

    /// Advance and return the next `HeaderValue`, or `null`.
    pub fn next(*_, map: HeaderMap): HeaderValue? {
        if (pair := _.inner.next(map)) {
            return pair.value;
        }
        return null;
    }
}

/// A draining iterator over a `HeaderMap` (`http::header::Drain`).
///
/// Yields `(Option<HeaderName>, HeaderValue)` where the key is `Some` for the
/// first value of each header name and `null` for any additional values.
@[Copy, Clone, Debug]
pub struct Drain {
    /// Current bucket index.
    pub entry_idx: usize,
    /// Extra-value cursor for the currently draining bucket.
    pub extra_cursor: u16,
    /// Whether the head of the current bucket has been drained.
    pub head_drained: bool,

    /// Construct a new `Drain` iterator.
    pub static fn new(): Drain {
        return Drain {
            entry_idx: 0,
            extra_cursor: POS_NONE,
            head_drained: false,
        };
    }

    /// Drain and return the next `DrainHeaderPair` from `map`, clearing slots as it goes.
    pub fn next(*_, map: *HeaderMap): DrainHeaderPair? {
        while (_.entry_idx < HEADER_MAP_ENTRY_CAP) {
            const idx = _.entry_idx;
            if (!_.head_drained) {
                if (!map.entries[idx].occupied) {
                    _.entry_idx += 1;
                    continue;
                }
                const k = map.entries[idx].key;
                const v = map.entries[idx].value;
                if (map.entries[idx].links.has_links) {
                    _.extra_cursor = map.entries[idx].links.next;
                } else {
                    _.extra_cursor = POS_NONE;
                }
                map.entries[idx] = Bucket.empty();
                if (map.entries_len > 0) {
                    map.entries_len -= 1;
                }
                _.head_drained = true;
                return DrainHeaderPair {
                    name: k,
                    value: v,
                };
            }
            if (_.extra_cursor != POS_NONE) {
                const cur = _.extra_cursor;
                const val = map.extra_values[cur as usize].value;
                match (map.extra_values[cur as usize].next) {
                    Link.Extra(nxt) => { _.extra_cursor = nxt; }
                    _ => { _.extra_cursor = POS_NONE; }
                }
                map.extra_values[cur as usize] = ExtraValue.empty();
                if (map.extra_len > 0) {
                    map.extra_len -= 1;
                }
                return DrainHeaderPair {
                    name: null,
                    value: val,
                };
            }
            _.entry_idx += 1;
            _.head_drained = false;
            _.extra_cursor = POS_NONE;
        }
        map.clear();
        return null;
    }
}

/// An owning iterator over the entries of a `HeaderMap` (`http::header::IntoIter`).
@[Clone, Debug]
pub struct IntoIter {
    /// Owned copy of the map being consumed.
    pub map: HeaderMap,
    /// Underlying drain state.
    pub drain: Drain,

    /// Construct an `IntoIter` from a `HeaderMap`.
    pub static fn fromMap(map: HeaderMap): IntoIter {
        return IntoIter {
            map: map,
            drain: Drain.new(),
        };
    }

    /// Advance and return the next `DrainHeaderPair`, or `null`.
    pub fn next(*_): DrainHeaderPair? {
        return _.drain.next(*_.map);
    }

    /// Return the remaining number of values yet to be drained.
    pub fn remainingLen(): usize {
        return _.map.len();
    }
}

/// Double-ended reverse value iterator walking a header's multi-value linked list
/// from tail to head (mirroring `DoubleEndedIterator for ValueIter`).
@[Copy, Clone, Debug]
pub struct ReverseValueIter {
    /// Primary bucket index.
    pub entry_idx: u16,
    /// Current cursor walking backwards (`Extra` -> ... -> `Head` -> `Done`).
    pub cursor: ValueCursor,
    /// Remaining value count.
    pub remaining: usize,

    /// Construct a `ReverseValueIter` for `key` in `map`.
    pub static fn fromMap(map: HeaderMap, key: HeaderName): ReverseValueIter {
        if (found := map.find(key)) {
            const total = map.valueCountFor(key);
            const b = map.entries[found.entry_idx];
            if (b.links.has_links && b.links.tail != POS_NONE) {
                return ReverseValueIter {
                    entry_idx: found.entry_idx as u16,
                    cursor: ValueCursor.Extra(b.links.tail),
                    remaining: total,
                };
            }
            return ReverseValueIter {
                entry_idx: found.entry_idx as u16,
                cursor: ValueCursor.Head(found.entry_idx),
                remaining: total,
            };
        }
        return ReverseValueIter {
            entry_idx: POS_NONE,
            cursor: ValueCursor.Done,
            remaining: 0,
        };
    }

    /// Yield the next `HeaderValue` in reverse insertion order (`next_back`).
    pub fn nextBack(*_, map: HeaderMap): HeaderValue? {
        match (_.cursor) {
            ValueCursor.Done => return null,
            ValueCursor.Head(idx) => {
                _.cursor = ValueCursor.Done;
                if (_.remaining > 0) {
                    _.remaining -= 1;
                }
                if (map.entries[idx].occupied) {
                    return map.entries[idx].value;
                }
                return null;
            }
            ValueCursor.Extra(extra_idx) => {
                if (extra_idx == POS_NONE || !map.extra_values[extra_idx as usize].occupied) {
                    _.cursor = ValueCursor.Done;
                    _.remaining = 0;
                    return null;
                }
                const val = map.extra_values[extra_idx as usize].value;
                match (map.extra_values[extra_idx as usize].prev) {
                    Link.Extra(prev_idx) => { _.cursor = ValueCursor.Extra(prev_idx); }
                    Link.Entry(head_idx) => { _.cursor = ValueCursor.Head(head_idx as usize); }
                    Link.None => { _.cursor = ValueCursor.Done; }
                }
                if (_.remaining > 0) {
                    _.remaining -= 1;
                }
                return val;
            }
        }
    }
}

/// Collect all `(HeaderName, HeaderValue)` pairs from `map` into caller buffer `out`.
/// Returns the number of pairs written.
pub fn collectHeaderPairs(map: HeaderMap, out: []HeaderPair): usize {
    let it = Iter.new();
    let count: usize = 0;
    while (count < out.len) {
        if (pair := it.next(map)) {
            out[count] = pair;
            count += 1;
        } else {
            break;
        }
    }
    return count;
}

/// Collect all distinct `HeaderName` keys from `map` into caller buffer `out`.
/// Returns the number of keys written.
pub fn collectHeaderKeys(map: HeaderMap, out: []HeaderName): usize {
    let it = Keys.new();
    let count: usize = 0;
    while (count < out.len) {
        if (k := it.next(map)) {
            out[count] = k;
            count += 1;
        } else {
            break;
        }
    }
    return count;
}

/// Collect all `HeaderValue` values from `map` into caller buffer `out`.
/// Returns the number of values written.
pub fn collectHeaderValues(map: HeaderMap, out: []HeaderValue): usize {
    let it = Values.new();
    let count: usize = 0;
    while (count < out.len) {
        if (v := it.next(map)) {
            out[count] = v;
            count += 1;
        } else {
            break;
        }
    }
    return count;
}

/// Collect all `(HeaderName, HeaderValue)` pairs whose lowercased name starts with `prefix`.
/// Returns the number of matching pairs written into `out`.
pub fn collectHeadersWithPrefix(map: HeaderMap, prefix: string, out: []HeaderPair): usize {
    let it = Iter.new();
    let count: usize = 0;
    while (count < out.len) {
        if (pair := it.next(map)) {
            const name_str = pair.name.asStr();
            if (name_str.len >= prefix.len) {
                let matched: bool = true;
                let i: usize = 0;
                while (i < prefix.len) : (i += 1) {
                    if (name_str[i] != prefix[i]) {
                        matched = false;
                        break;
                    }
                }
                if (matched) {
                    out[count] = pair;
                    count += 1;
                }
            }
        } else {
            break;
        }
    }
    return count;
}
