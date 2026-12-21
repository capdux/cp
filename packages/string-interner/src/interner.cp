// StringInterner frontend with open-addressing dedup hash table (crates.io/string-interner@0.20.0)
const std = @import("std");
import { hashString } from "cap:wyhash";
import { InternerError } from "./symbol";
import { DefaultBackend } from "./backend_string";

/// Default hash function using `cap:wyhash` (`hashString` with fixed seed 0).
pub struct DefaultHasher {
    pub seed: u64,

    pub static fn init(): DefaultHasher {
        return DefaultHasher { seed: 0 };
    }

    pub static fn withSeed(seed: u64): DefaultHasher {
        return DefaultHasher { seed: seed };
    }

    pub fn hash(bytes: []const u8): u64 {
        return hashString(bytes) ^ _.seed;
    }
}

/// Data structure to intern and resolve strings with O(1) deduplication.
///
/// Generic over any backend `B` (`StringBackend`, `BufferBackend`, `BucketBackend`).
/// Stores symbols in an open-addressing hash table keyed by string content hash,
/// resolving collisions directly against `backend.resolveUnchecked(sym)`.
pub fn StringInterner(comptime B: type): type {
    return struct {
        const Self = @This();
        pub const Backend = B;
        pub const Symbol = B.Symbol;
        pub const Iter = B.Iter;

        const Slot = struct {
            occupied: bool,
            hash: u64,
            symbol: Symbol,
        };

        slots: []Slot,
        count: usize,
        hasher: DefaultHasher,
        backend: B,

        /// Create a new empty `StringInterner`.
        pub static fn init(): Self {
            return Self {
                slots: &.{},
                count: 0,
                hasher: DefaultHasher.init(),
                backend: B.init(),
            };
        }

        /// Create a new empty `StringInterner` with a custom hash seed.
        pub static fn withHasher(hasher: DefaultHasher): Self {
            return Self {
                slots: &.{},
                count: 0,
                hasher: hasher,
                backend: B.init(),
            };
        }

        /// Create a new `StringInterner` preallocated for `cap` strings.
        pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize) -> InternerError!Self {
            return Self.withCapacityAndHasher(alloc, cap, DefaultHasher.init());
        }

        /// Create a new `StringInterner` with initial capacity and custom hasher.
        pub static fn withCapacityAndHasher(
            alloc: std.mem.Allocator,
            cap: usize,
            hasher: DefaultHasher,
        ) -> InternerError!Self {
            let backend = try B.withCapacity(alloc, cap);
            errdefer backend.deinit(alloc);
            let slots: []Slot = &.{};
            if (cap > 0) {
                const table_cap = tableCapacityFor(cap);
                slots = try allocEmptySlots(alloc, table_cap);
            }
            return Self {
                slots: slots,
                count: 0,
                hasher: hasher,
                backend: backend,
            };
        }

        /// Release all memory owned by this interner.
        pub fn deinit(*_, alloc: std.mem.Allocator) {
            if (_.slots.len > 0) {
                unsafe { alloc.free(_.slots); }
                _.slots = &.{};
            }
            _.count = 0;
            _.backend.deinit(alloc);
        }

        /// Deep-clone this interner using `alloc`.
        pub fn clone(alloc: std.mem.Allocator) -> InternerError!Self {
            let backend_clone = try _.backend.clone(alloc);
            errdefer backend_clone.deinit(alloc);
            let slots_clone: []Slot = &.{};
            if (_.slots.len > 0) {
                slots_clone = unsafe { alloc.dupe(Slot, _.slots) } catch return InternerError.OutOfMemory;
            }
            return Self {
                slots: slots_clone,
                count: _.count,
                hasher: _.hasher,
                backend: backend_clone,
            };
        }

        /// Return the number of unique strings interned.
        pub fn len(): usize {
            return _.count;
        }

        /// Return `true` if no strings are interned.
        pub fn isEmpty(): bool {
            return _.count == 0;
        }

        /// Look up the symbol for `str_val` without interning it.
        pub fn get(str_val: []const u8): Symbol? {
            if (_.count == 0 or _.slots.len == 0) return null;
            const h = _.hasher.hash(str_val);
            const mask = _.slots.len - 1;
            let idx = @as(usize, @truncate(h)) & mask;
            while (true) {
                const slot = _.slots[idx];
                if (!slot.occupied) return null;
                if (slot.hash == h) {
                    const existing = _.backend.resolveUnchecked(slot.symbol);
                    if (std.mem.eql(u8, existing, str_val)) {
                        return slot.symbol;
                    }
                }
                idx = (idx + 1) & mask;
            }
        }

        /// Intern `str_val` or return its existing symbol if already present.
        pub fn getOrIntern(*_, alloc: std.mem.Allocator, str_val: []const u8) -> InternerError!Symbol {
            return _.getOrInternInternal(alloc, str_val, false);
        }

        /// Intern a static string slice (zero-copy on `BucketBackend`) or return its existing symbol.
        pub fn getOrInternStatic(*_, alloc: std.mem.Allocator, str_val: []const u8) -> InternerError!Symbol {
            return _.getOrInternInternal(alloc, str_val, true);
        }

        fn getOrInternInternal(
            *_,
            alloc: std.mem.Allocator,
            str_val: []const u8,
            is_static: bool,
        ) -> InternerError!Symbol {
            try _.ensureCapacity(alloc);
            const h = _.hasher.hash(str_val);
            const mask = _.slots.len - 1;
            let idx = @as(usize, @truncate(h)) & mask;
            while (true) {
                const slot = _.slots[idx];
                if (!slot.occupied) {
                    const sym = if (is_static)
                        try _.backend.internStatic(alloc, str_val)
                    else
                        try _.backend.intern(alloc, str_val);
                    _.slots[idx] = Slot {
                        occupied: true,
                        hash: h,
                        symbol: sym,
                    };
                    _.count += 1;
                    return sym;
                }
                if (slot.hash == h) {
                    const existing = _.backend.resolveUnchecked(slot.symbol);
                    if (std.mem.eql(u8, existing, str_val)) {
                        return slot.symbol;
                    }
                }
                idx = (idx + 1) & mask;
            }
        }

        fn ensureCapacity(*_, alloc: std.mem.Allocator) -> InternerError!void {
            // Keep load factor <= 70% (count * 10 >= slots.len * 7)
            if (_.slots.len == 0) {
                _.slots = try allocEmptySlots(alloc, 16);
                return;
            }
            if ((_.count + 1) * 10 > _.slots.len * 7) {
                try _.rehash(alloc, _.slots.len * 2);
            }
        }

        fn rehash(*_, alloc: std.mem.Allocator, new_cap: usize) -> InternerError!void {
            let new_slots = try allocEmptySlots(alloc, new_cap);
            const mask = new_cap - 1;
            for (i of 0.._.slots.len) {
                const slot = _.slots[i];
                if (!slot.occupied) continue;
                let idx = @as(usize, @truncate(slot.hash)) & mask;
                while (new_slots[idx].occupied) {
                    idx = (idx + 1) & mask;
                }
                new_slots[idx] = slot;
            }
            if (_.slots.len > 0) {
                unsafe { alloc.free(_.slots); }
            }
            _.slots = new_slots;
        }

        /// Resolve `symbol` to its interned string slice, or `null` if invalid.
        pub fn resolve(symbol: Symbol): ([]const u8)? {
            return _.backend.resolve(symbol);
        }

        /// Unchecked resolution; caller guarantees `symbol` came from this interner.
        pub fn resolveUnchecked(symbol: Symbol): []const u8 {
            return _.backend.resolveUnchecked(symbol);
        }

        /// Shrink backend memory capacity to fit the currently interned strings.
        pub fn shrinkToFit(*_, alloc: std.mem.Allocator) {
            _.backend.shrinkToFit(alloc);
        }

        /// Return an iterator over all `(symbol, string)` entries.
        pub fn iter(): Iter {
            return _.backend.iter();
        }

        /// Intern all strings from `items`.
        pub fn extend(*_, alloc: std.mem.Allocator, items: []const []const u8) -> InternerError!void {
            for (i of 0..items.len) {
                * = try _.getOrIntern(alloc, items[i]);
            }
        }

        /// Build a `StringInterner` from a slice of strings (`FromIterator` equivalent).
        pub static fn fromSlice(alloc: std.mem.Allocator, items: []const []const u8) -> InternerError!Self {
            let interner = try Self.withCapacity(alloc, items.len);
            errdefer interner.deinit(alloc);
            try interner.extend(alloc, items);
            return interner;
        }

        /// Return `true` if `str_val` has already been interned.
        pub fn contains(str_val: []const u8): bool {
            return _.get(str_val) != null;
        }

        /// Return the current hash table slot capacity.
        pub fn tableCapacity(): usize {
            return _.slots.len;
        }

        /// Pre-reserve dedup table slots for at least `additional` more strings.
        pub fn reserve(*_, alloc: std.mem.Allocator, additional: usize) -> InternerError!void {
            const target = _.count + additional;
            const needed = tableCapacityFor(target);
            if (needed > _.slots.len) {
                try _.rehash(alloc, needed);
            }
        }

        /// Clear all interned strings and reset the dedup table while keeping the interner usable.
        pub fn clear(*_, alloc: std.mem.Allocator) {
            if (_.slots.len > 0) {
                for (i of 0.._.slots.len) {
                    _.slots[i].occupied = false;
                    _.slots[i].hash = 0;
                }
            }
            _.count = 0;
            _.backend.deinit(alloc);
            _.backend = B.init();
        }

        /// Collect all currently interned strings into a freshly allocated slice of slices.
        pub fn toStrings(alloc: std.mem.Allocator) -> InternerError![][]const u8 {
            let out = unsafe { alloc.alloc([]const u8, _.count) } catch return InternerError.OutOfMemory;
            let it = _.iter();
            let i: usize = 0;
            while (entry := it.next()) {
                if (i < out.len) {
                    out[i] = entry.str;
                    i += 1;
                }
            }
            return out;
        }

        /// Compare two `StringInterner` instances for equality.
        pub fn eql(other: *const Self): bool {
            return _.count == other.count and _.backend.eql(&other.backend);
        }

        static fn allocEmptySlots(alloc: std.mem.Allocator, cap: usize) -> InternerError![]Slot {
            let buf = unsafe { alloc.alloc(Slot, cap) } catch return InternerError.OutOfMemory;
            for (i of 0..cap) {
                buf[i] = Slot {
                    occupied: false,
                    hash: 0,
                    symbol: std.mem.zeroes(Symbol),
                };
            }
            return buf;
        }
    };
}

fn tableCapacityFor(items: usize): usize {
    const needed = (items * 10) / 7 + 1;
    let cap: usize = 16;
    while (cap < needed) {
        cap *= 2;
    }
    return cap;
}

/// Convenience alias for `StringInterner(DefaultBackend)`.
pub const DefaultStringInterner = StringInterner(DefaultBackend);
