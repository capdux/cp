// Entry API for `Map(K, V, N)`: `OccupiedEntry`, `VacantEntry`, and `MapEntry`.
// Ported 1:1 from Rust `micromap` 0.3.0 (`src/map/entry.rs`).

const std = @import("std");
import { KeyValue, MicroMapError } from "./common.cp";

/// A view into an occupied entry in a `Map(K, V, N)`.
/// Mirrors Rust `micromap::OccupiedEntry`.
pub fn OccupiedEntry(comptime K: type, comptime V: type, comptime N: usize): type {
    const Pair = KeyValue(K, V);
    return struct {
        const Self = @This();

        pairs: *[N]Pair,
        count_ptr: *usize,
        idx: usize,

        pub static fn init(pairs: *[N]Pair, count_ptr: *usize, idx: usize): Self {
            return Self{
                pairs: pairs,
                count_ptr: count_ptr,
                idx: idx,
            };
        }

        /// Returns the slot index of this occupied entry.
        pub fn index(): usize {
            return _.idx;
        }

        /// Gets a reference to the key in the entry.
        pub fn key(): *const K {
            return &_.pairs[_.idx].key;
        }

        /// Gets a reference to the value in the entry.
        pub fn get(): *const V {
            return &_.pairs[_.idx].value;
        }

        /// Gets a mutable reference to the value in the entry.
        pub fn getMut(*_): *V {
            return &_.pairs[_.idx].value;
        }

        /// Converts the entry into a mutable reference to its value.
        pub fn intoMut(): *V {
            return &_.pairs[_.idx].value;
        }

        /// Sets the value of the entry and returns the previous value.
        pub fn insert(*_, value: V): V {
            const prev = _.pairs[_.idx].value;
            _.pairs[_.idx].value = value;
            return prev;
        }

        /// Removes the entry from the map (swap-remove) and returns the `(key, value)` pair.
        pub fn removeEntry(*_): Pair {
            const removed = _.pairs[_.idx];
            const last_idx = _.count_ptr.* - 1;
            if (_.idx != last_idx) {
                _.pairs[_.idx] = _.pairs[last_idx];
            }
            _.count_ptr.* = last_idx;
            return removed;
        }

        /// Removes the entry from the map and returns its value.
        pub fn remove(*_): V {
            return _.removeEntry().value;
        }
    };
}

/// A view into a vacant entry in a `Map(K, V, N)`.
/// Mirrors Rust `micromap::VacantEntry`.
pub fn VacantEntry(comptime K: type, comptime V: type, comptime N: usize): type {
    const Pair = KeyValue(K, V);
    const Occ = OccupiedEntry(K, V, N);
    return struct {
        const Self = @This();

        pairs: *[N]Pair,
        count_ptr: *usize,
        entry_key: K,

        pub static fn init(pairs: *[N]Pair, count_ptr: *usize, entry_key: K): Self {
            return Self{
                pairs: pairs,
                count_ptr: count_ptr,
                entry_key: entry_key,
            };
        }

        /// Gets a reference to the key that would be used when inserting through this entry.
        pub fn key(): *const K {
            return &_.entry_key;
        }

        /// Takes ownership of the key.
        pub fn intoKey(): K {
            return _.entry_key;
        }

        /// Sets the value of the entry, returning `CapacityExceeded` if the map is already full.
        pub fn insertChecked(*_, value: V): MicroMapError!*V {
            const pos = _.count_ptr.*;
            if (pos >= N) {
                return MicroMapError.CapacityExceeded;
            }
            _.pairs[pos] = Pair{ key: _.entry_key, value: value };
            _.count_ptr.* = pos + 1;
            return &_.pairs[pos].value;
        }

        /// Sets the value of the entry and returns a mutable reference to it.
        /// Asserts that the map is not full.
        pub fn insert(*_, value: V): *V {
            const pos = _.count_ptr.*;
            std.debug.assert(pos < N);
            _.pairs[pos] = Pair{ key: _.entry_key, value: value };
            _.count_ptr.* = pos + 1;
            return &_.pairs[pos].value;
        }

        /// Sets the value of the entry and returns an `OccupiedEntry`, or `CapacityExceeded` if full.
        pub fn insertEntryChecked(*_, value: V): MicroMapError!Occ {
            const pos = _.count_ptr.*;
            if (pos >= N) {
                return MicroMapError.CapacityExceeded;
            }
            _.pairs[pos] = Pair{ key: _.entry_key, value: value };
            _.count_ptr.* = pos + 1;
            return Occ.init(_.pairs, _.count_ptr, pos);
        }

        /// Sets the value of the entry and returns an `OccupiedEntry`.
        pub fn insertEntry(*_, value: V): Occ {
            const pos = _.count_ptr.*;
            std.debug.assert(pos < N);
            _.pairs[pos] = Pair{ key: _.entry_key, value: value };
            _.count_ptr.* = pos + 1;
            return Occ.init(_.pairs, _.count_ptr, pos);
        }
    };
}

/// Tag for `MapEntry(K, V, N)`.
pub enum EntryKind {
    Occupied,
    Vacant,
}

/// A view into a single entry in a `Map(K, V, N)`, which may be either vacant or occupied.
/// Mirrors Rust `micromap::Entry`.
pub fn MapEntry(comptime K: type, comptime V: type, comptime N: usize): type {
    const Occ = OccupiedEntry(K, V, N);
    const Vac = VacantEntry(K, V, N);
    return struct {
        const Self = @This();

        kind: EntryKind,
        occupied: Occ,
        vacant: Vac,

        pub static fn fromOccupied(occ: Occ): Self {
            return Self{
                kind: .Occupied,
                occupied: occ,
                vacant: undefined,
            };
        }

        pub static fn fromVacant(vac: Vac): Self {
            return Self{
                kind: .Vacant,
                occupied: undefined,
                vacant: vac,
            };
        }

        /// Returns `true` if the entry is occupied.
        pub fn isOccupied(): bool {
            return _.kind == .Occupied;
        }

        /// Returns `true` if the entry is vacant.
        pub fn isVacant(): bool {
            return _.kind == .Vacant;
        }

        /// Returns a reference to this entry's key.
        pub fn key(): *const K {
            return switch (_.kind) {
                .Occupied => _.occupied.key(),
                .Vacant => _.vacant.key(),
            };
        }

        /// Provides in-place mutable access to an occupied entry before any potential inserts.
        pub fn andModify(*_, f: fn(*V) void): *Self {
            if (_.kind == .Occupied) {
                f(_.occupied.getMut());
            }
            return _;
        }

        /// Context-carrying variant of `andModify`.
        pub fn andModifyCtx(*_, comptime Ctx: type, ctx: *Ctx, f: fn(*Ctx, *V) void): *Self {
            if (_.kind == .Occupied) {
                f(ctx, _.occupied.getMut());
            }
            return _;
        }

        /// Ensures a value is in the entry by inserting `default_val` if empty,
        /// returning a mutable reference to the value.
        pub fn orInsert(*_, default_val: V): *V {
            return switch (_.kind) {
                .Occupied => _.occupied.intoMut(),
                .Vacant => _.vacant.insert(default_val),
            };
        }

        /// Checked variant of `orInsert` returning `CapacityExceeded` if vacant and full.
        pub fn orInsertChecked(*_, default_val: V): MicroMapError!*V {
            return switch (_.kind) {
                .Occupied => _.occupied.intoMut(),
                .Vacant => try _.vacant.insertChecked(default_val),
            };
        }

        /// Ensures a value is in the entry by inserting the result of `default_fn()` if empty.
        pub fn orInsertWith(*_, default_fn: fn() V): *V {
            return switch (_.kind) {
                .Occupied => _.occupied.intoMut(),
                .Vacant => _.vacant.insert(default_fn()),
            };
        }

        /// Checked variant of `orInsertWith`.
        pub fn orInsertWithChecked(*_, default_fn: fn() V): MicroMapError!*V {
            return switch (_.kind) {
                .Occupied => _.occupied.intoMut(),
                .Vacant => try _.vacant.insertChecked(default_fn()),
            };
        }

        /// Ensures a value is in the entry by inserting the result of `default_fn(key)` if empty.
        pub fn orInsertWithKey(*_, default_fn: fn(*const K) V): *V {
            return switch (_.kind) {
                .Occupied => _.occupied.intoMut(),
                .Vacant => _.vacant.insert(default_fn(_.vacant.key())),
            };
        }

        /// Checked variant of `orInsertWithKey`.
        pub fn orInsertWithKeyChecked(*_, default_fn: fn(*const K) V): MicroMapError!*V {
            return switch (_.kind) {
                .Occupied => _.occupied.intoMut(),
                .Vacant => try _.vacant.insertChecked(default_fn(_.vacant.key())),
            };
        }

        /// Sets the value of the entry, returning an `OccupiedEntry`.
        pub fn insertEntry(*_, value: V): Occ {
            switch (_.kind) {
                .Occupied => {
                    * = _.occupied.insert(value);
                    return _.occupied;
                },
                .Vacant => return _.vacant.insertEntry(value),
            }
        }

        /// Checked variant of `insertEntry`.
        pub fn insertEntryChecked(*_, value: V): MicroMapError!Occ {
            switch (_.kind) {
                .Occupied => {
                    * = _.occupied.insert(value);
                    return _.occupied;
                },
                .Vacant => return try _.vacant.insertEntryChecked(value),
            }
        }

        /// Ensures a value is in the entry by inserting `std.mem.zeroes(V)` if empty.
        pub fn orDefault(*_): *V {
            return _.orInsert(std.mem.zeroes(V));
        }
    };
}
