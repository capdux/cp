// Source: crates.io/ena@0.14.4 (https://github.com/rust-lang/ena, MIT OR Apache-2.0) | Upstream LOC: 1723 -> CP LOC: 1593 (92.5%)
//
// Union-find, snapshottable vectors, undo logs, and bit-vectors/bit-matrices
// extracted from rustc (`ena`).
//
// Modules ported 1:1 from upstream `crates.io/ena@0.14.4`:
// 1. `undo_log` — `UndoLogs`, `Snapshots`, `Rollback` traits, `NoUndo`,
//    `UndoSnapshot`, and `VecLog`.
// 2. `snapshot_vec` — `UndoLogKind`, `UndoLogEntry`, `SnapshotVecDelegate`,
//    `SnapshotVecSnapshot`, `SnapshotVec` (for `i32` and `u64` elements) with
//    nested snapshot/rollback/commit semantics.
// 3. `bitvec` — `BitVector`, `BitVectorIter` (sorted set-bit iterator using
//    trailing-zero bit-scanning), and `BitMatrix` (transitive reachability
//    square boolean matrix with `add`, `contains`, `intersection`, `merge`).
// 4. `unify` & `backing_vec` — `UnifyKey`, `UnifyValue`, `EqUnifyValue`,
//    `NoError`, `UnitKey`, `IntKey`, `VarValue`, `UnificationStoreBase`,
//    `UnificationStoreMut`, `UnificationStore`, `InPlaceUnificationTable`
//    (Tarjan union-find with union-by-rank, path compression, optional root
//    ordering, and undo-log snapshotting), and `PersistentUnificationTable`.

// ============================================================================
// 0. Capacity Constants
// ============================================================================

/// Default maximum number of elements in a `SnapshotVec` or `UnificationTable`.
pub const ENA_MAX_ELEMS: usize = 1024;

/// Default maximum number of undo log entries for nested snapshots.
pub const ENA_MAX_UNDO: usize = 2048;

/// Default maximum number of 64-bit words in a `BitVector` (up to 4096 bits).
pub const ENA_MAX_BITVEC_WORDS: usize = 64;

/// Default maximum number of 64-bit words in a `BitMatrix` (e.g. 64x64 or 128x128).
pub const ENA_MAX_MATRIX_WORDS: usize = 512;

// ============================================================================
// 1. Undo Log Module (`undo_log.rs` parity)
// ============================================================================

/// A trait which allows undo actions to be pushed and used to rollback
/// actions at a later time if needed.
///
/// The undo actions themselves are opaque to `UndoLogs`; only specified
/// `Rollback` implementations know how to reverse each action.
pub trait UndoLogs {
    /// True if a snapshot has started, false otherwise.
    fn inSnapshot(): bool;

    /// How many open snapshots this undo log currently has.
    fn numOpenSnapshots(): usize;

    /// Removes all items from the undo log and resets open snapshot count.
    fn clear();
}

/// A trait extending `UndoLogs` to allow snapshots to be taken at specific
/// points. Each snapshot must be consumed linearly with either `rollbackTo`
/// or `commit` in strict LIFO (stack) order.
pub trait Snapshots {
    /// Returns true if any changes were recorded since `snapshot` started.
    fn hasChanges(snapshot: UndoSnapshot): bool;

    /// Starts a new nested snapshot.
    fn startSnapshot(): UndoSnapshot;

    /// Commits changes made since `snapshot` began.
    fn commit(snapshot: UndoSnapshot);
}

/// A trait implemented for storage types (like `SnapshotVecStorage`) which can
/// be rolled back using recorded undo actions.
pub trait Rollback {
    /// Reverses the most recent undo entry on this storage.
    fn reverseLast(): bool;
}

/// A no-op undo log that never records actions and never has open snapshots.
/// Matches upstream `ena::undo_log::NoUndo`.
pub struct NoUndo {
    pub _marker: u8 = 0;

    /// Always returns `false`.
    pub fn inSnapshot(): bool {
        return false;
    }

    /// Always returns `0`.
    pub fn numOpenSnapshots(): usize {
        return 0;
    }

    /// No-op clear.
    pub fn clear() {
    }
}

/// Snapshot token created by `startSnapshot` and consumed linearly by
/// `rollbackTo` or `commit`.
/// Matches upstream `ena::undo_log::Snapshot`.
pub struct UndoSnapshot {
    /// Length of the undo log at the time the snapshot was taken.
    pub undo_len: usize = 0;
}

/// Discriminant for `SnapshotVec` undo log entries (`NewElem`, `SetElem`, `Other`).
/// Matches upstream `ena::snapshot_vec::UndoLog<D>`.
pub enum UndoLogKind: u8 {
    /// New variable with given index was created.
    NewElem = 0,
    /// Variable with given index was changed *from* the given old value.
    SetElem = 1,
    /// Extensible delegate-specific undo action.
    Other = 2,
}

/// An undo entry for `SnapshotVec` (stores `i64` element or custom action payload).
pub struct UndoLogEntry {
    pub kind: UndoLogKind = UndoLogKind.NewElem;
    pub index: usize = 0;
    pub old_value: i64 = 0;
    pub custom_action: i64 = 0;

    /// Constructs a `NewElem(index)` undo entry.
    pub static fn newElem(idx: usize): UndoLogEntry {
        return UndoLogEntry {
            kind: UndoLogKind.NewElem,
            index: idx,
            old_value: 0,
            custom_action: 0,
        };
    }

    /// Constructs a `SetElem(index, old_value)` undo entry.
    pub static fn setElem(idx: usize, old_val: i64): UndoLogEntry {
        return UndoLogEntry {
            kind: UndoLogKind.SetElem,
            index: idx,
            old_value: old_val,
            custom_action: 0,
        };
    }

    /// Constructs an `Other(action)` undo entry.
    pub static fn other(action: i64): UndoLogEntry {
        return UndoLogEntry {
            kind: UndoLogKind.Other,
            index: 0,
            old_value: 0,
            custom_action: action,
        };
    }
}

/// A basic undo log storing `UndoLogEntry` records with nested snapshot tracking.
/// Matches upstream `ena::undo_log::VecLog<T>`.
pub struct VecLog {
    pub entries: [ENA_MAX_UNDO]UndoLogEntry = [UndoLogEntry {}; ENA_MAX_UNDO];
    pub count: usize = 0;
    pub open_snapshots: usize = 0;

    /// Creates a new empty `VecLog`.
    pub static fn new(): VecLog {
        return VecLog {};
    }

    /// Returns `true` if at least one snapshot is currently open.
    pub fn inSnapshot(): bool {
        return _.open_snapshots > 0;
    }

    /// Returns the number of currently open nested snapshots.
    pub fn numOpenSnapshots(): usize {
        return _.open_snapshots;
    }

    /// Returns the total number of recorded undo entries.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns `true` if the undo log contains no entries.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Pushes a new undo entry onto the log. Returns `false` if capacity is full.
    pub fn push(*_, undo: UndoLogEntry): bool {
        if (_.count >= ENA_MAX_UNDO) {
            return false;
        }
        _.entries[_.count] = undo;
        _.count += 1;
        return true;
    }

    /// Pops the most recent undo entry from the log, or returns `null` if empty.
    pub fn pop(*_): UndoLogEntry? {
        if (_.count == 0) {
            return null;
        }
        _.count -= 1;
        return _.entries[_.count];
    }

    /// Returns the undo entry at `idx`, or `null` if out of bounds.
    pub fn get(idx: usize): UndoLogEntry? {
        if (idx >= _.count) {
            return null;
        }
        return _.entries[idx];
    }

    /// Removes all items from the undo log and resets open snapshots to 0.
    pub fn clear(*_) {
        _.count = 0;
        _.open_snapshots = 0;
    }

    /// Returns `true` if any actions have been pushed since `snapshot` started.
    pub fn hasChanges(snapshot: UndoSnapshot): bool {
        return _.count > snapshot.undo_len;
    }

    /// Returns the slice of actions recorded since `snapshot` began.
    pub fn actionsSinceSnapshot(snapshot: UndoSnapshot): []const UndoLogEntry {
        if (snapshot.undo_len >= _.count) {
            return _.entries[0..0];
        }
        return _.entries[snapshot.undo_len.._.count];
    }

    /// Starts a new snapshot and returns its `UndoSnapshot` token.
    pub fn startSnapshot(*_): UndoSnapshot {
        _.open_snapshots += 1;
        return UndoSnapshot { undo_len: _.count };
    }

    /// Validates LIFO stack discipline for an open snapshot.
    pub fn isValidOpenSnapshot(snapshot: UndoSnapshot): bool {
        return _.count >= snapshot.undo_len && _.open_snapshots > 0;
    }

    /// Commits changes made since `snapshot` began.
    /// If this was the outermost (root) snapshot, clears the undo log.
    pub fn commit(*_, snapshot: UndoSnapshot): bool {
        if (!_.isValidOpenSnapshot(snapshot)) {
            return false;
        }
        if (_.open_snapshots == 1) {
            _.count = 0;
        }
        _.open_snapshots -= 1;
        return true;
    }
}

// ============================================================================
// 2. SnapshotVec Module (`snapshot_vec.rs` parity)
// ============================================================================

/// Snapshot token for `SnapshotVec`, tracking both the element count and the
/// undo log watermark at the time `startSnapshot()` was called.
/// Matches upstream `ena::snapshot_vec::Snapshot`.
pub struct SnapshotVecSnapshot {
    pub value_count: usize = 0;
    pub undo: UndoSnapshot = UndoSnapshot {};
}

/// Delegate trait for custom undo actions on a `SnapshotVec`.
/// Matches upstream `ena::snapshot_vec::SnapshotVecDelegate`.
pub trait SnapshotVecDelegate {
    /// Returns a human-readable tag identifying this delegate.
    fn delegateTag(): string;
}

/// A snapshottable vector of `i64` (covers `i32`, `u32`, `i64`, handle IDs).
///
/// Permits taking nested snapshots via `startSnapshot()`, mutating elements
/// via `push()`, `set()`, `setAll()`, `update()`, `extend()`, and then either
/// rolling back all changes via `rollbackTo()` or committing via `commit()`.
///
/// Matches upstream `ena::snapshot_vec::SnapshotVec`.
pub struct SnapshotVec {
    pub values: [ENA_MAX_ELEMS]i64 = [0; ENA_MAX_ELEMS];
    pub length: usize = 0;
    pub undo_log: VecLog = VecLog {};
    pub last_custom_undone: i64 = 0;
    pub custom_undo_count: usize = 0;

    /// Creates a new empty `SnapshotVec`.
    pub static fn new(): SnapshotVec {
        return SnapshotVec {};
    }

    /// Creates a new `SnapshotVec` (capacity parameter accepted for API parity).
    pub static fn withCapacity(cap: usize): SnapshotVec {
        let _unused = cap;
        return SnapshotVec {};
    }

    /// Returns the number of elements currently stored.
    pub fn len(): usize {
        return _.length;
    }

    /// Returns `true` if the vector has no elements.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Returns the element at `index`, or `null` if out of bounds.
    pub fn get(index: usize): i64? {
        if (index >= _.length) {
            return null;
        }
        return _.values[index];
    }

    /// Returns a read-only slice view of all current elements.
    pub fn asSlice(): []const i64 {
        return _.values[0.._.length];
    }

    /// Reserve space hint (no-op for fixed-capacity inline backing).
    pub fn reserve(additional: usize) {
        let _unused = additional;
    }

    /// Returns `true` if a snapshot is currently active.
    pub fn inSnapshot(): bool {
        return _.undo_log.inSnapshot();
    }

    /// Returns the number of currently open nested snapshots.
    pub fn numOpenSnapshots(): usize {
        return _.undo_log.numOpenSnapshots();
    }

    /// Records a custom delegate undo action if a snapshot is active.
    pub fn record(*_, action: i64) {
        if (_.inSnapshot()) {
            let _ok = _.undo_log.push(UndoLogEntry.other(action));
        }
    }

    /// Appends `elem` to the vector and returns its index (or `null` if full).
    /// Records `UndoLogKind.NewElem` if a snapshot is active.
    pub fn push(*_, elem: i64): usize? {
        if (_.length >= ENA_MAX_ELEMS) {
            return null;
        }
        const idx = _.length;
        _.values[idx] = elem;
        _.length += 1;
        if (_.inSnapshot()) {
            let _ok = _.undo_log.push(UndoLogEntry.newElem(idx));
        }
        return idx;
    }

    /// Updates the element at `index` to `new_elem`.
    /// Saves the previous value in the undo log if a snapshot is active.
    pub fn set(*_, index: usize, new_elem: i64): bool {
        if (index >= _.length) {
            return false;
        }
        const old_elem = _.values[index];
        _.values[index] = new_elem;
        if (_.inSnapshot()) {
            let _ok = _.undo_log.push(UndoLogEntry.setElem(index, old_elem));
        }
        return true;
    }

    /// Updates all elements to `new_val`. Equivalent to calling `set(i, new_val)`
    /// for each element, with a fast path when no snapshot is active.
    pub fn setAll(*_, new_val: i64) {
        let i: usize = 0;
        if (!_.inSnapshot()) {
            while (i < _.length) {
                _.values[i] = new_val;
                i += 1;
            }
        } else {
            while (i < _.length) {
                let _ok = _.set(i, new_val);
                i += 1;
            }
        }
    }

    /// Extends the vector with every element in `items`.
    pub fn extend(*_, items: []const i64): usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < items.len) {
            const pushed = _.push(items[i]);
            if (pushed == null) {
                break;
            }
            added += 1;
            i += 1;
        }
        return added;
    }

    /// Starts a new snapshot. Must be balanced with `rollbackTo` or `commit`.
    pub fn startSnapshot(*_): SnapshotVecSnapshot {
        return SnapshotVecSnapshot {
            value_count: _.length,
            undo: _.undo_log.startSnapshot(),
        };
    }

    /// Returns `true` if any changes occurred since `snapshot` began.
    pub fn hasChanges(snapshot: SnapshotVecSnapshot): bool {
        return _.undo_log.hasChanges(snapshot.undo);
    }

    /// Returns the slice of undo log entries recorded since `snapshot` began.
    pub fn actionsSinceSnapshot(snapshot: SnapshotVecSnapshot): []const UndoLogEntry {
        return _.undo_log.actionsSinceSnapshot(snapshot.undo);
    }

    /// Reverses a single `UndoLogEntry` on the values array.
    fn reverseEntry(*_, entry: UndoLogEntry) {
        match (entry.kind) {
            UndoLogKind.NewElem => {
                if (_.length > 0) {
                    _.length -= 1;
                }
            },
            UndoLogKind.SetElem => {
                if (entry.index < _.length) {
                    _.values[entry.index] = entry.old_value;
                }
            },
            UndoLogKind.Other => {
                _.last_custom_undone = entry.custom_action;
                _.custom_undo_count += 1;
            },
        }
    }

    /// Rolls back all changes made since `snapshot` started.
    pub fn rollbackTo(*_, snapshot: SnapshotVecSnapshot): bool {
        if (!_.undo_log.isValidOpenSnapshot(snapshot.undo)) {
            return false;
        }
        while (_.undo_log.count > snapshot.undo.undo_len) {
            const popped = _.undo_log.pop();
            if (popped != null) {
                _.reverseEntry(popped ?? UndoLogEntry {});
            }
        }
        _.undo_log.open_snapshots -= 1;
        return true;
    }

    /// Commits all changes made since `snapshot` started.
    /// Changes can still be undone if an enclosing outer snapshot is rolled back.
    pub fn commit(*_, snapshot: SnapshotVecSnapshot): bool {
        return _.undo_log.commit(snapshot.undo);
    }

    /// Clears all elements and resets the undo log.
    pub fn clear(*_) {
        _.length = 0;
        _.undo_log.clear();
    }
}

// ============================================================================
// 3. BitVector & BitMatrix Module (`bitvec.rs` parity)
// ============================================================================

/// Returns the number of 64-bit words required to hold `elements` bits.
pub fn u64sForBits(elements: usize): usize {
    return (elements + 63) / 64;
}

/// Returns `(word_index, bit_mask)` for `bit`.
fn bitWordIndex(bit: usize): usize {
    return bit / 64;
}

fn bitWordMask(bit: usize): u64 {
    const shift: u6 = (bit % 64) as u6;
    return (1 as u64) << shift;
}

/// Counts trailing zero bits in a non-zero `u64` (software portable ctz).
fn trailingZerosU64(v: u64): usize {
    if (v == 0) {
        return 64;
    }
    let n: usize = 0;
    let x: u64 = v;
    if ((x & 0x0000_0000_FFFF_FFFF) == 0) {
        n += 32;
        x = x >> 32;
    }
    if ((x & 0x0000_0000_0000_FFFF) == 0) {
        n += 16;
        x = x >> 16;
    }
    if ((x & 0x0000_0000_0000_00FF) == 0) {
        n += 8;
        x = x >> 8;
    }
    if ((x & 0x0000_0000_0000_000F) == 0) {
        n += 4;
        x = x >> 4;
    }
    if ((x & 0x0000_0000_0000_0003) == 0) {
        n += 2;
        x = x >> 2;
    }
    if ((x & 0x0000_0000_0000_0001) == 0) {
        n += 1;
    }
    return n;
}

/// Counts set bits in a `u64` (SWAR popcount).
fn popcountU64(v: u64): usize {
    let x: u64 = v;
    x = x - ((x >> 1) & 0x5555_5555_5555_5555);
    x = (x & 0x3333_3333_3333_3333) + ((x >> 2) & 0x3333_3333_3333_3333);
    x = (x + (x >> 4)) & 0x0F0F_0F0F_0F0F_0F0F;
    return ((x *% 0x0101_0101_0101_0101) >> 56) as usize;
}

/// Iterator over set bit indices of a `BitVector` in ascending sorted order.
/// Matches upstream `ena::bitvec::BitVectorIter`.
pub struct BitVectorIter {
    pub data: [ENA_MAX_BITVEC_WORDS]u64 = [0; ENA_MAX_BITVEC_WORDS];
    pub num_words: usize = 0;
    pub word_cursor: usize = 0;
    pub current: u64 = 0;
    pub idx: usize = 0;

    /// Yields the next set bit index in ascending order, or `null` when exhausted.
    pub fn next(*_): usize? {
        while (_.current == 0) {
            if (_.word_cursor >= _.num_words) {
                return null;
            }
            const word = _.data[_.word_cursor];
            _.word_cursor += 1;
            if (word == 0) {
                _.idx += 64;
                continue;
            } else {
                _.idx = u64sForBits(_.idx) * 64;
                _.current = word;
            }
        }
        const offset = trailingZerosU64(_.current);
        const shift: u6 = offset as u6;
        _.current = _.current >> shift;
        _.current = _.current >> 1; // avoid shift overflow when offset == 63
        _.idx += offset + 1;
        return _.idx - 1;
    }
}

/// A simple dense `BitVector` backed by `u64` words.
/// Matches upstream `ena::bitvec::BitVector`.
pub struct BitVector {
    pub data: [ENA_MAX_BITVEC_WORDS]u64 = [0; ENA_MAX_BITVEC_WORDS];
    pub num_words: usize = 0;

    /// Creates a new zero-initialized `BitVector` capable of holding `num_bits` bits.
    pub static fn new(num_bits: usize): BitVector {
        let words = u64sForBits(num_bits);
        if (words > ENA_MAX_BITVEC_WORDS) {
            words = ENA_MAX_BITVEC_WORDS;
        }
        return BitVector { num_words: words };
    }

    /// Returns `true` if `bit` is set.
    pub fn contains(bit: usize): bool {
        const word = bitWordIndex(bit);
        if (word >= _.num_words) {
            return false;
        }
        return (_.data[word] & bitWordMask(bit)) != 0;
    }

    /// Sets `bit`. Returns `true` if the bit changed from 0 to 1.
    pub fn insert(*_, bit: usize): bool {
        const word = bitWordIndex(bit);
        if (word >= _.num_words) {
            return false;
        }
        const mask = bitWordMask(bit);
        const old_val = _.data[word];
        const new_val = old_val | mask;
        _.data[word] = new_val;
        return new_val != old_val;
    }

    /// Clears `bit`. Returns `true` if the bit changed from 1 to 0.
    pub fn remove(*_, bit: usize): bool {
        const word = bitWordIndex(bit);
        if (word >= _.num_words) {
            return false;
        }
        const mask = bitWordMask(bit);
        const old_val = _.data[word];
        const new_val = old_val & (~mask);
        _.data[word] = new_val;
        return new_val != old_val;
    }

    /// Bitwise-ORs all bits from `other` into `self`.
    /// Returns `true` if any bit in `self` changed.
    pub fn insertAll(*_, other: BitVector): bool {
        const n = if (_.num_words < other.num_words) _.num_words else other.num_words;
        let changed = false;
        let i: usize = 0;
        while (i < n) {
            const old_val = _.data[i];
            const new_val = old_val | other.data[i];
            _.data[i] = new_val;
            if (new_val != old_val) {
                changed = true;
            }
            i += 1;
        }
        return changed;
    }

    /// Grows the `BitVector` to hold at least `num_bits` bits (zero-filled).
    pub fn grow(*_, num_bits: usize) {
        let target_words = u64sForBits(num_bits);
        if (target_words > ENA_MAX_BITVEC_WORDS) {
            target_words = ENA_MAX_BITVEC_WORDS;
        }
        while (_.num_words < target_words) {
            _.data[_.num_words] = 0;
            _.num_words += 1;
        }
    }

    /// Returns the total number of set bits (population count).
    pub fn countOnes(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.num_words) {
            total += popcountU64(_.data[i]);
            i += 1;
        }
        return total;
    }

    /// Clears all bits to 0.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.num_words) {
            _.data[i] = 0;
            i += 1;
        }
    }

    /// Returns an iterator over the indices of all set bits in sorted order.
    pub fn iter(): BitVectorIter {
        let it = BitVectorIter {
            num_words: _.num_words,
            word_cursor: 0,
            current: 0,
            idx: 0,
        };
        let i: usize = 0;
        while (i < _.num_words) {
            it.data[i] = _.data[i];
            i += 1;
        }
        return it;
    }
}

/// A square boolean matrix (`elements x elements`) stored as a flat `u64`
/// bit-array, ideal for transitive reachability graphs.
/// Matches upstream `ena::bitvec::BitMatrix`.
pub struct BitMatrix {
    pub elements: usize = 0;
    pub words_per_elem: usize = 0;
    pub vector: [ENA_MAX_MATRIX_WORDS]u64 = [0; ENA_MAX_MATRIX_WORDS];

    /// Creates a new `elements x elements` matrix, initially all false.
    pub static fn new(elements: usize): BitMatrix {
        const wpe = u64sForBits(elements);
        return BitMatrix {
            elements: elements,
            words_per_elem: wpe,
        };
    }

    /// Returns the starting word offset for `element`'s row.
    fn rowStart(element: usize): usize {
        return element * _.words_per_elem;
    }

    /// Sets the edge `(source -> target)`. Returns `true` if it was not already set.
    pub fn add(*_, source: usize, target: usize): bool {
        if (source >= _.elements || target >= _.elements) {
            return false;
        }
        const start = _.rowStart(source);
        const word = bitWordIndex(target);
        const idx = start + word;
        if (idx >= ENA_MAX_MATRIX_WORDS) {
            return false;
        }
        const mask = bitWordMask(target);
        const v1 = _.vector[idx];
        const v2 = v1 | mask;
        _.vector[idx] = v2;
        return v1 != v2;
    }

    /// Returns `true` if `source` can reach `target`.
    pub fn contains(source: usize, target: usize): bool {
        if (source >= _.elements || target >= _.elements) {
            return false;
        }
        const start = _.rowStart(source);
        const word = bitWordIndex(target);
        const idx = start + word;
        if (idx >= ENA_MAX_MATRIX_WORDS) {
            return false;
        }
        return (_.vector[idx] & bitWordMask(target)) != 0;
    }

    /// Writes all indices reachable from both `a` and `b` into `out`,
    /// returning the number of intersecting indices written.
    /// Matches upstream `BitMatrix::intersection`.
    pub fn intersection(a: usize, b: usize, out: []usize): usize {
        if (a >= _.elements || b >= _.elements) {
            return 0;
        }
        const a_start = _.rowStart(a);
        const b_start = _.rowStart(b);
        let written: usize = 0;
        let base: usize = 0;

        while (base < _.words_per_elem) {
            const ai = a_start + base;
            const bi = b_start + base;
            if (ai >= ENA_MAX_MATRIX_WORDS || bi >= ENA_MAX_MATRIX_WORDS) {
                break;
            }
            let v: u64 = _.vector[ai] & _.vector[bi];
            let bit: usize = 0;
            while (bit < 64 && v != 0) {
                if ((v & 1) != 0) {
                    if (written < out.len) {
                        out[written] = base * 64 + bit;
                        written += 1;
                    }
                }
                v = v >> 1;
                bit += 1;
            }
            base += 1;
        }
        return written;
    }

    /// Adds all bits from row `read` into row `write` (`write |= read`).
    /// Returns `true` if any bit in row `write` changed.
    /// Matches upstream `BitMatrix::merge`.
    pub fn merge(*_, read: usize, write: usize): bool {
        if (read >= _.elements || write >= _.elements) {
            return false;
        }
        const read_start = _.rowStart(read);
        const write_start = _.rowStart(write);
        let changed = false;
        let offset: usize = 0;

        while (offset < _.words_per_elem) {
            const ri = read_start + offset;
            const wi = write_start + offset;
            if (ri >= ENA_MAX_MATRIX_WORDS || wi >= ENA_MAX_MATRIX_WORDS) {
                break;
            }
            const v1 = _.vector[wi];
            const v2 = v1 | _.vector[ri];
            _.vector[wi] = v2;
            if (v1 != v2) {
                changed = true;
            }
            offset += 1;
        }
        return changed;
    }

    /// Clears all entries in the matrix.
    pub fn clear(*_) {
        const total = _.elements * _.words_per_elem;
        const limit = if (total < ENA_MAX_MATRIX_WORDS) total else ENA_MAX_MATRIX_WORDS;
        let i: usize = 0;
        while (i < limit) {
            _.vector[i] = 0;
            i += 1;
        }
    }
}

// ============================================================================
// 4. Unification Traits & Key/Value Types (`unify/mod.rs` & `backing_vec.rs`)
// ============================================================================

/// Trait implemented by any type that can serve as a unification key (type variable).
/// Matches upstream `ena::unify::UnifyKey`.
pub trait UnifyKey {
    /// Returns the zero-based `u32` index of this key.
    fn index(): u32;

    /// Returns a static diagnostic tag for this key type.
    fn tag(): string;
}

/// Trait implemented for values associated with a unification key, defining
/// how two values are merged when their keys are unified.
/// Matches upstream `ena::unify::UnifyValue`.
pub trait UnifyValue {
    /// Returns `true` if this value represents an unassigned (`None`) slot.
    fn isNone(): bool;
}

/// Marker trait for values that unify iff they are equal (`EqUnifyValue`).
/// Matches upstream `ena::unify::EqUnifyValue`.
pub trait EqUnifyValue {
    /// Equality check used during unification.
    fn eqVal(other_raw: i64): bool;
}

/// Uninstantiable-semantics error type for infallible unification (`NoError`).
/// Matches upstream `ena::unify::NoError`.
pub struct NoError {
    pub _dummy: u8 = 0;
}

/// Canonical unit key (`Value = ()`, infallible union-find).
/// Matches `UnitKey` in upstream `ena/src/unify/tests.rs`.
pub struct UnitKey {
    pub id: u32 = 0;

    pub static fn fromIndex(u: u32): UnitKey {
        return UnitKey { id: u };
    }

    pub fn index(): u32 {
        return _.id;
    }

    pub fn tag(): string {
        return "UnitKey";
    }

    pub fn eq(other: UnitKey): bool {
        return _.id == other.id;
    }
}

/// Canonical integer-valued unification key (`Value = Option<i64>`).
/// Matches `IntKey` / `ValKey` in upstream `ena/src/unify/tests.rs`.
pub struct IntKey {
    pub id: u32 = 0;

    pub static fn fromIndex(u: u32): IntKey {
        return IntKey { id: u };
    }

    pub fn index(): u32 {
        return _.id;
    }

    pub fn tag(): string {
        return "IntKey";
    }

    pub fn eq(other: IntKey): bool {
        return _.id == other.id;
    }
}

/// Half-open range of unification key indices `[start, end)`.
/// Returned by `varsSinceSnapshot`.
pub struct KeyRange {
    pub start: u32 = 0;
    pub end: u32 = 0;

    /// Number of keys in this range.
    pub fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return (_.end - _.start) as usize;
    }

    /// Returns `true` if the range is empty.
    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    /// Returns `true` if `key` lies within `[start, end)`.
    pub fn contains(key: u32): bool {
        return key >= _.start && key < _.end;
    }
}

/// Value of a unification key node in Tarjan's union-find forest.
///
/// - When `parent == self_index`, this node is a root and `value`/`rank` are active.
/// - Otherwise `parent` redirects toward the root.
/// Matches upstream `ena::unify::VarValue<K>`.
pub struct VarValue {
    pub parent: u32 = 0;
    pub has_value: bool = false;
    pub value: i64 = 0;
    pub rank: u32 = 0;

    /// Creates a fresh root variable with `rank = 0`.
    pub static fn newVar(key: u32, has_val: bool, val: i64): VarValue {
        return VarValue {
            parent: key,
            has_value: has_val,
            value: val,
            rank: 0,
        };
    }

    /// Creates a `VarValue` with explicit `parent`, `value`, and `rank`.
    pub static fn new(parent: u32, has_val: bool, val: i64, rank: u32): VarValue {
        return VarValue {
            parent: parent,
            has_value: has_val,
            value: val,
            rank: rank,
        };
    }

    /// Redirects this node to point at `to`.
    pub fn redirect(*_, to: u32) {
        _.parent = to;
    }

    /// Updates this root node's `rank` and associated value.
    pub fn root(*_, new_rank: u32, has_val: bool, new_val: i64) {
        _.rank = new_rank;
        _.has_value = has_val;
        _.value = new_val;
    }
}

/// Optional value representation (`Option<i64>`) associated with a key.
pub struct UnifyVal {
    pub has_value: bool = false;
    pub value: i64 = 0;

    pub static fn none(): UnifyVal {
        return UnifyVal { has_value: false, value: 0 };
    }

    pub static fn some(v: i64): UnifyVal {
        return UnifyVal { has_value: true, value: v };
    }

    pub fn isNone(): bool {
        return !_.has_value;
    }

    pub fn isSome(): bool {
        return _.has_value;
    }

    pub fn eq(other: UnifyVal): bool {
        if (_.has_value != other.has_value) {
            return false;
        }
        if (!_.has_value) {
            return true;
        }
        return _.value == other.value;
    }
}

/// Result of unifying two variables or a variable and a value.
/// On conflict (`ok == false`), `left` and `right` report the conflicting values
/// (matching upstream `EqUnifyValue` error `(v1, v2)`).
pub struct UnifyResult {
    pub ok: bool = true;
    pub left: i64 = 0;
    pub right: i64 = 0;

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }

    pub static fn success(): UnifyResult {
        return UnifyResult { ok: true, left: 0, right: 0 };
    }

    pub static fn conflict(a: i64, b: i64): UnifyResult {
        return UnifyResult { ok: false, left: a, right: b };
    }
}

/// Pair `(root_key, value)` returned by `inlinedProbeKeyValue`.
pub struct KeyValuePair {
    pub root: u32 = 0;
    pub value: UnifyVal = UnifyVal {};
}

/// Policy determining how two `UnifyVal` values are merged during unification.
pub enum MergePolicy: u8 {
    /// Infallible unit merge (`()` -> always succeeds).
    Unit = 0,
    /// `Option<EqUnifyValue>` merge: `None`+`Some(v)` -> `Some(v)`, `Some(a)`+`Some(b)` -> `Ok(a)` iff `a == b`.
    OptionEq = 1,
    /// Infallible minimum lattice (`Some(min(a, b))`).
    MinLattice = 2,
    /// Infallible maximum lattice (`Some(max(a, b))`).
    MaxLattice = 3,
    /// Infallible bitwise-OR lattice (`Some(a | b)`).
    BitOrLattice = 4,
    /// Infallible bitwise-AND lattice (`Some(a & b)`).
    BitAndLattice = 5,
}

/// Policy for `UnifyKey::order_roots`: controls whether root selection uses
/// standard union-by-rank or forces a deterministic root ordering.
pub enum RootOrderPolicy: u8 {
    /// Standard union-by-rank (default, optimal amortized O(alpha(n))).
    ByRank = 0,
    /// Always choose the smaller key index as the new root.
    PreferSmallerKey = 1,
    /// Always choose the larger key index as the new root.
    PreferLargerKey = 2,
}

/// Undo entry specifically for `InPlaceUnificationTable`'s `VarValue` vector.
pub struct VarUndoEntry {
    pub kind: UndoLogKind = UndoLogKind.NewElem;
    pub index: usize = 0;
    pub old_val: VarValue = VarValue {};
}

/// Snapshot token for `InPlaceUnificationTable`.
/// Matches upstream `ena::unify::Snapshot<InPlace<K>>`.
pub struct UnifySnapshot {
    pub value_count: usize = 0;
    pub undo_len: usize = 0;
}

/// Internal value-merge helper implementing `UnifyValue::unify_values`.
struct MergeOutcome {
    pub ok: bool = true;
    pub merged: UnifyVal = UnifyVal {};
    pub err_left: i64 = 0;
    pub err_right: i64 = 0;
}

fn mergeUnifyValues(policy: MergePolicy, a: UnifyVal, b: UnifyVal): MergeOutcome {
    if (policy == MergePolicy.Unit) {
        return MergeOutcome { ok: true, merged: UnifyVal.none() };
    }
    if (!a.has_value && !b.has_value) {
        return MergeOutcome { ok: true, merged: UnifyVal.none() };
    }
    if (a.has_value && !b.has_value) {
        return MergeOutcome { ok: true, merged: a };
    }
    if (!a.has_value && b.has_value) {
        return MergeOutcome { ok: true, merged: b };
    }

    // Both have values
    if (policy == MergePolicy.OptionEq) {
        if (a.value == b.value) {
            return MergeOutcome { ok: true, merged: a };
        }
        return MergeOutcome {
            ok: false,
            merged: UnifyVal.none(),
            err_left: a.value,
            err_right: b.value,
        };
    }
    return match (policy) {
        MergePolicy.Unit => MergeOutcome { ok: true, merged: UnifyVal.none() },
        MergePolicy.OptionEq => MergeOutcome { ok: true, merged: a },
        MergePolicy.MinLattice => MergeOutcome {
            ok: true,
            merged: UnifyVal.some(if (a.value < b.value) a.value else b.value),
        },
        MergePolicy.MaxLattice => MergeOutcome {
            ok: true,
            merged: UnifyVal.some(if (a.value > b.value) a.value else b.value),
        },
        MergePolicy.BitOrLattice => MergeOutcome {
            ok: true,
            merged: UnifyVal.some(a.value | b.value),
        },
        MergePolicy.BitAndLattice => MergeOutcome {
            ok: true,
            merged: UnifyVal.some(a.value & b.value),
        },
    };
}

// ============================================================================
// 5. InPlaceUnificationTable (`UnificationTable<InPlace<K>>` parity)
// ============================================================================

/// Standard mutable in-place Union-Find unification table with Tarjan path
/// compression, union-by-rank, optional custom root ordering, and LIFO
/// snapshot/rollback/commit support via an internal undo log.
///
/// Matches upstream `ena::unify::InPlaceUnificationTable<K>`.
pub struct InPlaceUnificationTable {
    pub values: [ENA_MAX_ELEMS]VarValue = [VarValue {}; ENA_MAX_ELEMS];
    pub length: usize = 0;
    pub undo_entries: [ENA_MAX_UNDO]VarUndoEntry = [VarUndoEntry {}; ENA_MAX_UNDO];
    pub undo_len: usize = 0;
    pub open_snapshots: usize = 0;
    pub policy: MergePolicy = MergePolicy.OptionEq;
    pub root_order: RootOrderPolicy = RootOrderPolicy.ByRank;

    /// Creates a new `InPlaceUnificationTable` with `MergePolicy.OptionEq`.
    pub static fn new(): InPlaceUnificationTable {
        return InPlaceUnificationTable {
            policy: MergePolicy.OptionEq,
            root_order: RootOrderPolicy.ByRank,
        };
    }

    /// Creates a new `InPlaceUnificationTable` with an explicit `MergePolicy`.
    pub static fn withPolicy(policy: MergePolicy): InPlaceUnificationTable {
        return InPlaceUnificationTable {
            policy: policy,
            root_order: RootOrderPolicy.ByRank,
        };
    }

    /// Creates a new unit-valued infallible unification table (`Value = ()`).
    pub static fn newUnit(): InPlaceUnificationTable {
        return InPlaceUnificationTable {
            policy: MergePolicy.Unit,
            root_order: RootOrderPolicy.ByRank,
        };
    }

    /// Sets the root ordering policy (mirrors `UnifyKey::order_roots`).
    pub fn setRootOrder(*_, order: RootOrderPolicy) {
        _.root_order = order;
    }

    /// Returns the number of keys created so far.
    pub fn len(): usize {
        return _.length;
    }

    /// Returns `true` if no keys have been created yet.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Reserve capacity hint for `num_new_keys` (no-op for inline backing).
    pub fn reserve(num_new_keys: usize) {
        let _unused = num_new_keys;
    }

    /// Returns `true` if at least one snapshot is currently open.
    pub fn inSnapshot(): bool {
        return _.open_snapshots > 0;
    }

    /// Returns the number of currently open nested snapshots.
    pub fn numOpenSnapshots(): usize {
        return _.open_snapshots;
    }

    /// Internal helper: records an undo entry if a snapshot is open.
    fn pushUndo(*_, entry: VarUndoEntry) {
        if (_.open_snapshots > 0 && _.undo_len < ENA_MAX_UNDO) {
            _.undo_entries[_.undo_len] = entry;
            _.undo_len += 1;
        }
    }

    /// Creates a fresh key with an unassigned (`None`) value.
    pub fn newKey(*_): u32 {
        return _.newKeyWith(UnifyVal.none());
    }

    /// Creates a fresh key initialized with `Some(v)`.
    pub fn newKeyValue(*_, v: i64): u32 {
        return _.newKeyWith(UnifyVal.some(v));
    }

    /// Creates a fresh key with the given `UnifyVal` (`Some(v)` or `None`).
    pub fn newKeyWith(*_, val: UnifyVal): u32 {
        const idx = _.length;
        const key: u32 = idx as u32;
        if (idx < ENA_MAX_ELEMS) {
            _.values[idx] = VarValue.newVar(key, val.has_value, val.value);
            _.length += 1;
            _.pushUndo(VarUndoEntry {
                kind: UndoLogKind.NewElem,
                index: idx,
                old_val: VarValue {},
            });
        }
        return key;
    }

    /// Starts a new snapshot. Must be rolled back or committed in LIFO order.
    pub fn snapshot(*_): UnifySnapshot {
        _.open_snapshots += 1;
        return UnifySnapshot {
            value_count: _.length,
            undo_len: _.undo_len,
        };
    }

    /// Reverses all changes since `snap`, including removing keys created since then.
    pub fn rollbackTo(*_, snap: UnifySnapshot): bool {
        if (_.open_snapshots == 0 || _.undo_len < snap.undo_len) {
            return false;
        }
        while (_.undo_len > snap.undo_len) {
            _.undo_len -= 1;
            const entry = _.undo_entries[_.undo_len];
            if (entry.kind == UndoLogKind.NewElem) {
                if (_.length > 0) {
                    _.length -= 1;
                }
            } else if (entry.kind == UndoLogKind.SetElem) {
                if (entry.index < _.length) {
                    _.values[entry.index] = entry.old_val;
                }
            }
        }
        _.open_snapshots -= 1;
        return true;
    }

    /// Commits all changes since `snap`. Clears the undo log if this was the
    /// outermost snapshot.
    pub fn commit(*_, snap: UnifySnapshot): bool {
        if (_.open_snapshots == 0 || _.undo_len < snap.undo_len) {
            return false;
        }
        if (_.open_snapshots == 1) {
            _.undo_len = 0;
        }
        _.open_snapshots -= 1;
        return true;
    }

    /// Returns the half-open `KeyRange` of all variables created since `snap`.
    pub fn varsSinceSnapshot(snap: UnifySnapshot): KeyRange {
        return KeyRange {
            start: snap.value_count as u32,
            end: _.length as u32,
        };
    }

    /// Clears all unifications, resetting every existing key to a standalone
    /// root with `val` and `rank = 0`.
    pub fn resetUnifications(*_, val: UnifyVal) {
        let i: usize = 0;
        while (i < _.length) {
            const old = _.values[i];
            _.pushUndo(VarUndoEntry {
                kind: UndoLogKind.SetElem,
                index: i,
                old_val: old,
            });
            _.values[i] = VarValue.newVar(i as u32, val.has_value, val.value);
            i += 1;
        }
    }

    /// Updates the `VarValue` at `key`, saving the old value to the undo log
    /// if a snapshot is active.
    fn setVarValue(*_, key: u32, new_vv: VarValue) {
        const idx: usize = key as usize;
        if (idx >= _.length) {
            return;
        }
        const old = _.values[idx];
        _.pushUndo(VarUndoEntry {
            kind: UndoLogKind.SetElem,
            index: idx,
            old_val: old,
        });
        _.values[idx] = new_vv;
    }

    /// Finds the root key for `vid` with Tarjan path compression.
    fn getRootKey(*_, vid: u32): u32 {
        const idx: usize = vid as usize;
        if (idx >= _.length) {
            return vid;
        }
        let curr: u32 = vid;
        // Walk up to root
        while (_.values[curr as usize].parent != curr) {
            curr = _.values[curr as usize].parent;
        }
        const root_key = curr;

        // Path compression pass
        let node: u32 = vid;
        while (_.values[node as usize].parent != root_key) {
            const next_parent = _.values[node as usize].parent;
            let vv = _.values[node as usize];
            vv.redirect(root_key);
            _.setVarValue(node, vv);
            node = next_parent;
        }

        return root_key;
    }

    /// Redirects `old_root_key` to point to `new_root_key` and updates the
    /// new root's `rank` and `value`.
    fn redirectRoot(*_, new_rank: u32, old_root_key: u32, new_root_key: u32, new_val: UnifyVal) {
        let old_vv = _.values[old_root_key as usize];
        old_vv.redirect(new_root_key);
        _.setVarValue(old_root_key, old_vv);

        let new_vv = _.values[new_root_key as usize];
        new_vv.root(new_rank, new_val.has_value, new_val.value);
        _.setVarValue(new_root_key, new_vv);
    }

    /// Merges two distinct root keys according to `root_order` or union-by-rank.
    fn unifyRoots(*_, key_a: u32, key_b: u32, new_val: UnifyVal) {
        const rank_a = _.values[key_a as usize].rank;
        const rank_b = _.values[key_b as usize].rank;

        if (_.root_order != RootOrderPolicy.ByRank) {
            const pick_a = if (_.root_order == RootOrderPolicy.PreferSmallerKey)
                key_a < key_b
            else
                key_a > key_b;
            if (pick_a) {
                const new_rank = if (rank_a > rank_b) rank_a else rank_b + 1;
                _.redirectRoot(new_rank, key_b, key_a, new_val);
            } else {
                const new_rank = if (rank_b > rank_a) rank_b else rank_a + 1;
                _.redirectRoot(new_rank, key_a, key_b, new_val);
            }
            return;
        }

        if (rank_a > rank_b) {
            _.redirectRoot(rank_a, key_b, key_a, new_val);
        } else if (rank_a < rank_b) {
            _.redirectRoot(rank_b, key_a, key_b, new_val);
        } else {
            _.redirectRoot(rank_a + 1, key_a, key_b, new_val);
        }
    }

    /// Obtains current value for `id` without pointer chasing; returns `null`
    /// if `id` is not currently a root (has been redirected).
    /// Matches upstream `UnificationTable::try_probe_value`.
    pub fn tryProbeValue(id: u32): UnifyVal? {
        const idx: usize = id as usize;
        if (idx >= _.length) {
            return null;
        }
        const v = _.values[idx];
        if (v.parent == id) {
            return UnifyVal { has_value: v.has_value, value: v.value };
        }
        return null;
    }

    /// Given a key, returns its current root key (with path compression).
    pub fn find(*_, id: u32): u32 {
        return _.getRootKey(id);
    }

    /// Returns `true` if `a_id` and `b_id` belong to the same equivalence class.
    pub fn unioned(*_, a_id: u32, b_id: u32): bool {
        return _.find(a_id) == _.find(b_id);
    }

    /// Unions two keys without returning an error (for infallible policies such
    /// as `Unit`, `MinLattice`, `MaxLattice`, `BitOrLattice`, `BitAndLattice`).
    pub fn unionKeys(*_, a_id: u32, b_id: u32) {
        let _res = _.unifyVarVar(a_id, b_id);
    }

    /// Unions a key with a value without returning an error (for infallible policies).
    pub fn unionValue(*_, id: u32, val: UnifyVal) {
        let _res = _.unifyVarValue(id, val);
    }

    /// Unions two variables, merging their values according to `_.policy`.
    /// If merging fails, returns `UnifyResult.conflict(v1, v2)` and leaves the
    /// table unchanged.
    pub fn unifyVarVar(*_, a_id: u32, b_id: u32): UnifyResult {
        const root_a = _.getRootKey(a_id);
        const root_b = _.getRootKey(b_id);
        if (root_a == root_b) {
            return UnifyResult.success();
        }

        const va = UnifyVal {
            has_value: _.values[root_a as usize].has_value,
            value: _.values[root_a as usize].value,
        };
        const vb = UnifyVal {
            has_value: _.values[root_b as usize].has_value,
            value: _.values[root_b as usize].value,
        };
        const outcome = mergeUnifyValues(_.policy, va, vb);
        if (!outcome.ok) {
            return UnifyResult.conflict(outcome.err_left, outcome.err_right);
        }

        _.unifyRoots(root_a, root_b, outcome.merged);
        return UnifyResult.success();
    }

    /// Sets/merges the value of key `a_id` with `b`.
    /// Returns `UnifyResult.conflict(old, b)` if merging fails.
    pub fn unifyVarValue(*_, a_id: u32, b: UnifyVal): UnifyResult {
        const root_a = _.getRootKey(a_id);
        const va = UnifyVal {
            has_value: _.values[root_a as usize].has_value,
            value: _.values[root_a as usize].value,
        };
        const outcome = mergeUnifyValues(_.policy, va, b);
        if (!outcome.ok) {
            return UnifyResult.conflict(outcome.err_left, outcome.err_right);
        }

        let vv = _.values[root_a as usize];
        vv.has_value = outcome.merged.has_value;
        vv.value = outcome.merged.value;
        _.setVarValue(root_a, vv);
        return UnifyResult.success();
    }

    /// Returns the current value for `id` (following redirects to its root).
    pub fn probeValue(*_, id: u32): UnifyVal {
        const root = _.getRootKey(id);
        const vv = _.values[root as usize];
        return UnifyVal { has_value: vv.has_value, value: vv.value };
    }

    /// Hot-path alias for `probeValue`.
    pub fn inlinedProbeValue(*_, id: u32): UnifyVal {
        return _.probeValue(id);
    }

    /// Returns both the root key and current value for `id`.
    pub fn inlinedProbeKeyValue(*_, id: u32): KeyValuePair {
        const root = _.getRootKey(id);
        const vv = _.values[root as usize];
        return KeyValuePair {
            root: root,
            value: UnifyVal { has_value: vv.has_value, value: vv.value },
        };
    }
}

// ============================================================================
// 6. PersistentUnificationTable (`Persistent<K>` parity)
// ============================================================================

/// Snapshot for `PersistentUnificationTable` — stores a full value snapshot
/// enabling non-LIFO / branching rollback semantics.
pub struct PersistentSnapshot {
    pub values: [ENA_MAX_ELEMS]VarValue = [VarValue {}; ENA_MAX_ELEMS];
    pub length: usize = 0;
}

/// Persistent-snapshot unification table matching `ena::unify::PersistentUnificationTable`.
/// Snapshotting clones the table state so multiple independent branches can be
/// rolled back in any order.
pub struct PersistentUnificationTable {
    pub inner: InPlaceUnificationTable = InPlaceUnificationTable {},

    /// Creates a new `PersistentUnificationTable` with `MergePolicy.OptionEq`.
    pub static fn new(): PersistentUnificationTable {
        return PersistentUnificationTable {
            inner: InPlaceUnificationTable.new(),
        };
    }

    /// Creates a new `PersistentUnificationTable` with an explicit `MergePolicy`.
    pub static fn withPolicy(policy: MergePolicy): PersistentUnificationTable {
        return PersistentUnificationTable {
            inner: InPlaceUnificationTable.withPolicy(policy),
        };
    }

    /// Returns the number of keys created so far.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Creates a fresh unassigned key.
    pub fn newKey(*_): u32 {
        return _.inner.newKey();
    }

    /// Creates a fresh key initialized with `Some(v)`.
    pub fn newKeyValue(*_, v: i64): u32 {
        return _.inner.newKeyValue(v);
    }

    /// Takes a persistent snapshot of the entire table.
    pub fn snapshot(): PersistentSnapshot {
        let snap = PersistentSnapshot { length: _.inner.length };
        let i: usize = 0;
        while (i < _.inner.length) {
            snap.values[i] = _.inner.values[i];
            i += 1;
        }
        return snap;
    }

    /// Restores the table to the exact state captured in `snap`.
    pub fn rollbackTo(*_, snap: PersistentSnapshot) {
        _.inner.length = snap.length;
        _.inner.undo_len = 0;
        _.inner.open_snapshots = 0;
        let i: usize = 0;
        while (i < snap.length) {
            _.inner.values[i] = snap.values[i];
            i += 1;
        }
    }

    /// Commits a persistent snapshot (no-op, matching upstream `Persistent::commit`).
    pub fn commit(snap: PersistentSnapshot) {
        let _unused = snap;
    }

    /// Returns the keys created since `snap`.
    pub fn varsSinceSnapshot(snap: PersistentSnapshot): KeyRange {
        return KeyRange {
            start: snap.length as u32,
            end: _.inner.length as u32,
        };
    }

    /// Finds the root key for `id`.
    pub fn find(*_, id: u32): u32 {
        return _.inner.find(id);
    }

    /// Returns `true` if `a` and `b` are unified.
    pub fn unioned(*_, a: u32, b: u32): bool {
        return _.inner.unioned(a, b);
    }

    /// Unifies two variables.
    pub fn unifyVarVar(*_, a: u32, b: u32): UnifyResult {
        return _.inner.unifyVarVar(a, b);
    }

    /// Unifies a variable with a value.
    pub fn unifyVarValue(*_, a: u32, v: UnifyVal): UnifyResult {
        return _.inner.unifyVarValue(a, v);
    }

    /// Probes the current value of `id`.
    pub fn probeValue(*_, id: u32): UnifyVal {
        return _.inner.probeValue(id);
    }
}
