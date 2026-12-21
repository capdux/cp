// Source: crates.io/type-map@0.5.1 (https://github.com/kardeiz/type-map, MIT/Apache-2.0) | Upstream LOC: 402 -> CP LOC: 450 (111.9%)

//! A typesafe store which can store one value of each type.
//!
//! Mirrors `crates.io/type-map` with both single-threaded `TypeMap` and
//! thread-safe `concurrent.TypeMap`, backed by a lazy FxHash map and
//! compile-time unique `TypeId`s.

const std = @import("std");

/// Unique runtime identifier for any compile-time type `T`.
pub type TypeId = usize;

/// Returns a globally unique `TypeId` for compile-time type `T`.
pub fn typeIdOf(comptime T: type) -> TypeId {
    const Holder = struct {
        pub var marker: u8 = 0;
        pub const _type_anchor = T;
    };
    return unsafe { @intFromPtr(&Holder.marker) };
}

/// Fast non-cryptographic FxHash context mirroring `rustc_hash::FxHasher`.
pub struct FxTypeIdContext {
    pub fn hash(key: TypeId) -> u64 {
        const k: u64 = @intCast(key);
        return (std.math.rotl(u64, k, 5) ^ k) *% 0x517cc1b727220a95;
    }

    pub fn eql(a: TypeId, b: TypeId) -> bool {
        return a == b;
    }
}

/// Type-erased heap-allocated value with type-checked downcast and destructor.
pub struct BoxedAny {
    pub ptr: *anyopaque,
    pub type_id: TypeId,
    pub destroy_fn: *const fn (std.mem.Allocator, *anyopaque) void,

    pub static fn create(allocator: std.mem.Allocator, comptime T: type, value: T) -> std.mem.Allocator.Error!BoxedAny {
        let slot = try unsafe { allocator.create(T) };
        slot.* = value;
        const Helper = struct {
            static fn destroy(alloc: std.mem.Allocator, raw: *anyopaque) {
                const typed: *T = unsafe { @ptrCast(@alignCast(raw)) };
                unsafe { alloc.destroy(typed); }
            }
        };
        return BoxedAny {
            ptr: unsafe { @ptrCast(slot) },
            type_id: typeIdOf(T),
            destroy_fn: &Helper.destroy,
        };
    }

    /// Returns `true` if the boxed value has concrete type `T`.
    pub fn is(comptime T: type) -> bool {
        return _.type_id == typeIdOf(T);
    }

    /// Returns a read-only pointer to `T` if the type matches, otherwise `null`.
    pub fn downcastRef(comptime T: type) -> (*const T)? {
        if (_.type_id != typeIdOf(T)) return null;
        return unsafe { @ptrCast(@alignCast(_.ptr)) };
    }

    /// Returns a mutable pointer to `T` if the type matches, otherwise `null`.
    pub fn downcastMut(*_, comptime T: type) -> (*T)? {
        if (_.type_id != typeIdOf(T)) return null;
        return unsafe { @ptrCast(@alignCast(_.ptr)) };
    }

    /// Unboxes and frees the heap slot, returning the owned value `T` if the type matches.
    pub fn downcast(*_, allocator: std.mem.Allocator, comptime T: type) -> T? {
        if (_.type_id != typeIdOf(T)) return null;
        const typed: *T = unsafe { @ptrCast(@alignCast(_.ptr)) };
        const val = typed.*;
        unsafe { allocator.destroy(typed); }
        return val;
    }

    /// Frees the underlying heap allocation using the stored type-erased destructor.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.destroy_fn(allocator, _.ptr);
    }
}

type InnerMap = std.HashMapUnmanaged(TypeId, BoxedAny, FxTypeIdContext, std.hash_map.default_max_load_percentage);

/// Prepared key-value pair for deferred insertion into a `TypeMap`.
pub struct KvPair {
    pub key: TypeId,
    pub value: BoxedAny,

    /// Allocates a new `KvPair` wrapping `value` of type `T`.
    pub static fn new(allocator: std.mem.Allocator, comptime T: type, value: T) -> std.mem.Allocator.Error!KvPair {
        const boxed = try BoxedAny.create(allocator, T, value);
        return KvPair {
            key: typeIdOf(T),
            value: boxed,
        };
    }

    /// Attempts to extract the concrete value `T` from this `KvPair`.
    /// On success, frees the box and returns `T`. On type mismatch, returns `null`
    /// and leaves the `KvPair` intact so the caller retains ownership.
    pub fn extract(*_, allocator: std.mem.Allocator, comptime T: type) -> T? {
        return _.value.downcast(allocator, T);
    }

    /// Frees the boxed value inside this `KvPair`.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.value.deinit(allocator);
    }
}

/// A view into an occupied entry in a `TypeMap`.
pub fn OccupiedEntry(comptime T: type) -> type {
    return struct {
        allocator: std.mem.Allocator,
        map: *InnerMap,
        value_ptr: *BoxedAny,

        const Self = @This();

        /// Gets a reference to the value in the entry.
        pub fn get() -> *const T {
            return _.value_ptr.downcastRef(T).?;
        }

        /// Gets a mutable reference to the value in the entry.
        pub fn getMut(*_) -> *T {
            return _.value_ptr.downcastMut(T).?;
        }

        /// Converts the `OccupiedEntry` into a mutable reference bound to the map.
        pub fn intoMut(*_) -> *T {
            return _.value_ptr.downcastMut(T).?;
        }

        /// Sets the value of the entry, returning the entry's old value.
        pub fn insert(*_, value: T) -> std.mem.Allocator.Error!T {
            const next_box = try BoxedAny.create(_.allocator, T, value);
            let old_box = _.value_ptr.*;
            _.value_ptr.* = next_box;
            return old_box.downcast(_.allocator, T).?;
        }

        /// Takes the value out of the entry and removes it from the map.
        pub fn remove(*_) -> T {
            const removed = _.map.fetchRemove(typeIdOf(T)).?;
            let old_box = removed.value;
            return old_box.downcast(_.allocator, T).?;
        }
    };
}

/// A view into a vacant entry in a `TypeMap`.
pub fn VacantEntry(comptime T: type) -> type {
    return struct {
        allocator: std.mem.Allocator,
        map: *InnerMap,

        const Self = @This();

        /// Sets the value of the entry with the key of the `VacantEntry`,
        /// returning a mutable reference to the inserted value.
        pub fn insert(*_, value: T) -> std.mem.Allocator.Error!*T {
            const boxed = try BoxedAny.create(_.allocator, T, value);
            errdefer {
                let b = boxed;
                b.deinit(_.allocator);
            }
            let gop = try _.map.getOrPut(_.allocator, typeIdOf(T));
            gop.value_ptr.* = boxed;
            return gop.value_ptr.downcastMut(T).?;
        }
    };
}

/// A view into a single entry in a `TypeMap`, which may either be vacant or occupied.
pub fn Entry(comptime T: type) -> type {
    return union(enum) {
        Occupied: OccupiedEntry(T),
        Vacant: VacantEntry(T),

        const Self = @This();

        /// Ensures a value is in the entry by inserting `default_val` if empty,
        /// and returns a mutable reference to the value in the entry.
        pub fn orInsert(*_, default_val: T) -> std.mem.Allocator.Error!*T {
            switch (_.*) {
                .Occupied => |*inner| return inner.intoMut(),
                .Vacant => |*inner| return inner.insert(default_val),
            }
        }

        /// Ensures a value is in the entry by inserting the result of `default_fn`
        /// if empty, and returns a mutable reference to the value in the entry.
        pub fn orInsertWith(*_, default_fn: *const fn () T) -> std.mem.Allocator.Error!*T {
            switch (_.*) {
                .Occupied => |*inner| return inner.intoMut(),
                .Vacant => |*inner| return inner.insert(default_fn()),
            }
        }
    };
}

/// The typemap container storing at most one value per concrete type `T`.
pub struct TypeMap {
    allocator: std.mem.Allocator,
    map: InnerMap?,

    /// Create an empty `TypeMap` without allocating until the first insertion.
    pub static fn new(allocator: std.mem.Allocator) -> TypeMap {
        return TypeMap {
            allocator: allocator,
            map: null,
        };
    }

    fn ensureMap(*_) -> *InnerMap {
        if (_.map == null) {
            _.map = InnerMap.empty;
        }
        return &_.map.?;
    }

    /// Insert a prepared `KvPair` into this `TypeMap`.
    ///
    /// If a value of this type already exists, the old `KvPair` is returned.
    pub fn insertKvPair(*_, pair: KvPair) -> std.mem.Allocator.Error!KvPair? {
        const m = _.ensureMap();
        let gop = try m.getOrPut(_.allocator, pair.key);
        if (gop.found_existing) {
            const old = KvPair {
                key: pair.key,
                value: gop.value_ptr.*,
            };
            gop.value_ptr.* = pair.value;
            return old;
        }
        gop.value_ptr.* = pair.value;
        return null;
    }

    /// Insert a value into this `TypeMap`.
    ///
    /// If a value of this type already exists, the previous value is returned.
    pub fn insert(*_, comptime T: type, val: T) -> std.mem.Allocator.Error!T? {
        const boxed = try BoxedAny.create(_.allocator, T, val);
        errdefer {
            let b = boxed;
            b.deinit(_.allocator);
        }
        const m = _.ensureMap();
        let gop = try m.getOrPut(_.allocator, typeIdOf(T));
        if (gop.found_existing) {
            let old_box = gop.value_ptr.*;
            gop.value_ptr.* = boxed;
            return old_box.downcast(_.allocator, T);
        }
        gop.value_ptr.* = boxed;
        return null;
    }

    /// Check if container contains a value for type `T`.
    pub fn contains(comptime T: type) -> bool {
        if (m := _.map) {
            return m.get(typeIdOf(T)) != null;
        }
        return false;
    }

    /// Get a read-only reference to a value previously inserted into this `TypeMap`.
    pub fn get(comptime T: type) -> (*const T)? {
        if (m := _.map) {
            if (boxed := m.get(typeIdOf(T))) {
                return boxed.downcastRef(T);
            }
        }
        return null;
    }

    /// Get a mutable reference to a value previously inserted into this `TypeMap`.
    pub fn getMut(*_, comptime T: type) -> (*T)? {
        if (_.map != null) {
            const m = &_.map.?;
            if (boxed_ptr := m.getPtr(typeIdOf(T))) {
                return boxed_ptr.downcastMut(T);
            }
        }
        return null;
    }

    /// Remove a value from this `TypeMap`.
    ///
    /// If a value of this type exists, it is removed and returned.
    pub fn remove(*_, comptime T: type) -> T? {
        if (_.map != null) {
            const m = &_.map.?;
            if (kv := m.fetchRemove(typeIdOf(T))) {
                let old_box = kv.value;
                return old_box.downcast(_.allocator, T);
            }
        }
        return null;
    }

    /// Returns the number of distinct types currently stored.
    pub fn len() -> usize {
        if (m := _.map) {
            return m.count();
        }
        return 0;
    }

    /// Returns `true` if no values are stored.
    pub fn isEmpty() -> bool {
        return _.len() == 0;
    }

    /// Clear the `TypeMap` of all inserted values and free their allocations.
    pub fn clear(*_) {
        if (_.map != null) {
            const m = &_.map.?;
            let it = m.valueIterator();
            while (val_ptr := it.next()) {
                val_ptr.deinit(_.allocator);
            }
            m.deinit(_.allocator);
            _.map = null;
        }
    }

    /// Alias for `clear()`, releasing all stored values and internal table memory.
    pub fn deinit(*_) {
        _.clear();
    }

    /// Get an entry in the `TypeMap` for in-place manipulation.
    pub fn entry(*_, comptime T: type) -> Entry(T) {
        const E = Entry(T);
        const Occ = OccupiedEntry(T);
        const Vac = VacantEntry(T);
        const m = _.ensureMap();
        if (val_ptr := m.getPtr(typeIdOf(T))) {
            return E {
                Occupied: Occ {
                    allocator: _.allocator,
                    map: m,
                    value_ptr: val_ptr,
                },
            };
        }
        return E {
            Vacant: Vac {
                allocator: _.allocator,
                map: m,
            },
        };
    }
}

const RootKvPair = KvPair;
const RootTypeMap = TypeMap;
const RootOccupiedEntry = OccupiedEntry;
const RootVacantEntry = VacantEntry;
const RootEntry = Entry;

/// Thread-safe `TypeMap` container protecting internal map operations with a spinlock.
/// Exposed as `concurrent.TypeMap` to mirror `type_map::concurrent::TypeMap`.
pub struct ConcurrentTypeMap {
    inner: RootTypeMap,
    lock_state: std.atomic.Value(u32),

    pub static fn new(allocator: std.mem.Allocator) -> ConcurrentTypeMap {
        return ConcurrentTypeMap {
            inner: RootTypeMap.new(allocator),
            lock_state: std.atomic.Value(u32).init(0),
        };
    }

    fn acquire(*_) {
        while (_.lock_state.cmpxchgWeak(0, 1, .acquire, .monotonic) != null) {
            std.atomic.spinLoopHint();
        }
    }

    fn release(*_) {
        _.lock_state.store(0, .release);
    }

    pub fn insert(*_, comptime T: type, val: T) -> std.mem.Allocator.Error!T? {
        _.acquire();
        defer _.release();
        return _.inner.insert(T, val);
    }

    pub fn insertKvPair(*_, pair: RootKvPair) -> std.mem.Allocator.Error!RootKvPair? {
        _.acquire();
        defer _.release();
        return _.inner.insertKvPair(pair);
    }

    pub fn contains(*_, comptime T: type) -> bool {
        _.acquire();
        defer _.release();
        return _.inner.contains(T);
    }

    pub fn get(*_, comptime T: type) -> (*const T)? {
        _.acquire();
        defer _.release();
        return _.inner.get(T);
    }

    pub fn getMut(*_, comptime T: type) -> (*T)? {
        _.acquire();
        defer _.release();
        return _.inner.getMut(T);
    }

    pub fn remove(*_, comptime T: type) -> T? {
        _.acquire();
        defer _.release();
        return _.inner.remove(T);
    }

    pub fn clear(*_) {
        _.acquire();
        defer _.release();
        _.inner.clear();
    }

    pub fn deinit(*_) {
        _.clear();
    }
}

/// Provides the same `TypeMap` container with lightweight atomic synchronization
/// for concurrent access across threads (mirroring `type_map::concurrent`).
pub const concurrent = struct {
    pub const KvPair = RootKvPair;
    pub const OccupiedEntry = RootOccupiedEntry;
    pub const VacantEntry = RootVacantEntry;
    pub const Entry = RootEntry;
    pub const TypeMap = ConcurrentTypeMap;
};
