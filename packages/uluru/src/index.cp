// Source: crates.io/uluru@3.1.0 (https://github.com/servo/uluru, MPL-2.0) | Upstream LOC: 310 -> CP LOC: 353 (113.9%)
//
// A simple, fast, least-recently-used (LRU) cache using a statically-sized
// inline array for storage. Provides O(1) insertion and O(n) lookup with zero
// heap allocation or indirection. A doubly-linked list of u16 indices records
// recency order so items themselves never move in memory when order changes.

const std = @import("std");

/// Construct a fixed-capacity inline LRU cache type storing up to `N` values
/// of type `T`.
///
/// `N` must be strictly less than `std.math.maxInt(u16)` (65535) because `N`
/// is used as the sentinel index for iterator termination.
pub fn LRUCache(comptime T: type, comptime N: usize): type {
    return struct {
        const Self = @This();
        const MAX_CAP: usize = std.math.maxInt(u16);

        /// An entry stored inline in the cache array with intrusive doubly-linked
        /// list indices.
        pub const Entry = struct {
            val: T,
            /// Index of the previous (more-recently-used) entry. Ignored if head.
            prev: u16,
            /// Index of the next (less-recently-used) entry. Ignored if tail.
            next: u16,
        };

        /// Mutable iterator over `(index, *T)` from most-recently-used to
        /// least-recently-used.
        pub const IterMut = struct {
            cache: *Self,
            pos: u16,

            pub const Item = struct {
                index: u16,
                val: *T,
            };

            pub fn next(*_): Item? {
                const idx = _.pos;
                if (@as(usize, idx) >= _.cache.count) {
                    return null;
                }
                const entry_ptr = &_.cache.entries[@as(usize, idx)];
                if (idx == _.cache.tail) {
                    _.pos = @intCast(N);
                } else {
                    _.pos = entry_ptr.next;
                }
                return Item {
                    index: idx,
                    val: &entry_ptr.val,
                };
            }
        };

        /// Immutable iterator over `*const T` from most-recently-used to
        /// least-recently-used.
        pub const Iter = struct {
            cache: *const Self,
            pos: u16,

            pub fn next(*_): (*const T)? {
                const idx = _.pos;
                if (@as(usize, idx) >= _.cache.count) {
                    return null;
                }
                const entry_ptr = &_.cache.entries[@as(usize, idx)];
                if (idx == _.cache.tail) {
                    _.pos = @intCast(N);
                } else {
                    _.pos = entry_ptr.next;
                }
                return &entry_ptr.val;
            }
        };

        /// Backing inline storage array. Only indices `0..count` are initialized.
        entries: [N]Entry,
        /// Number of active entries currently stored in the cache.
        count: usize,
        /// Index of the most-recently-used entry. Ignored when `count == 0`.
        head: u16,
        /// Index of the least-recently-used entry. Ignored when `count == 0`.
        tail: u16,

        /// Create an empty `LRUCache`.
        pub static fn init(): Self {
            comptime {
                if (N >= MAX_CAP) {
                    @compileError("LRUCache capacity overflow: N must be < 65535");
                }
            }
            return Self {
                entries: undefined,
                count: 0,
                head: 0,
                tail: 0,
            };
        }

        /// Alias for `init()` matching upstream `LRUCache::new()`.
        pub static fn new(): Self {
            return Self.init();
        }

        /// Alias for `init()` matching upstream `Default::default()`.
        pub static fn default(): Self {
            return Self.init();
        }

        /// Returns the fixed maximum capacity `N` of the cache.
        pub fn capacity(): usize {
            return N;
        }

        /// Returns the number of elements currently in the cache.
        pub fn len(): usize {
            return _.count;
        }

        /// Returns `true` if the cache contains no elements.
        pub fn isEmpty(): bool {
            return _.count == 0;
        }

        /// Returns `true` if the cache has reached its fixed capacity `N`.
        pub fn isFull(): bool {
            return _.count == N;
        }

        /// Evict all elements from the cache.
        pub fn clear(*_) {
            _.count = 0;
            _.head = 0;
            _.tail = 0;
        }

        /// Insert `val` into the cache as the most-recently-used item.
        ///
        /// If the cache is full, the least-recently-used item is evicted and
        /// returned; otherwise returns `null`.
        /// If `N == 0`, returns `val` immediately without storing it.
        pub fn insert(*_, val: T): T? {
            if (N == 0) {
                return val;
            }
            const new_entry = Entry {
                val: val,
                prev: 0,
                next: 0,
            };

            if (_.isFull()) {
                const i = _.popBack();
                let slot = _.entryPtr(i);
                const old_val = slot.val;
                slot.* = new_entry;
                _.pushFront(i);
                return old_val;
            } else {
                const i: u16 = @intCast(_.count);
                _.entries[_.count] = new_entry;
                _.count += 1;
                _.pushFront(i);
                return null;
            }
        }

        /// Returns the front (most-recently-used) item, or `null` if empty.
        pub fn front(): (*const T)? {
            if (_.count == 0) {
                return null;
            }
            return &_.entries[@as(usize, _.head)].val;
        }

        /// Returns a mutable pointer to the front (most-recently-used) item,
        /// or `null` if empty.
        pub fn frontMut(*_): (*T)? {
            if (_.count == 0) {
                return null;
            }
            return &_.entries[@as(usize, _.head)].val;
        }

        /// Returns the back (least-recently-used) item, or `null` if empty.
        pub fn back(): (*const T)? {
            if (_.count == 0) {
                return null;
            }
            return &_.entries[@as(usize, _.tail)].val;
        }

        /// Returns the `index`-th entry in recency order (0 = most-recently-used).
        pub fn get(index: usize): (*const T)? {
            let it = _.iter();
            let pos: usize = 0;
            while (item := it.next()) {
                if (pos == index) {
                    return item;
                }
                pos += 1;
            }
            return null;
        }

        /// Find the first item matching `pred(ctx, item)`. On hit, touches the
        /// item (moving it to the front) and returns a mutable pointer to it.
        pub fn find(*_, ctx: anytype, comptime pred: fn(@TypeOf(ctx), *const T) bool): (*T)? {
            if (_.touch(ctx, pred)) {
                return _.frontMut();
            }
            return null;
        }

        /// Perform a lookup with a transforming predicate `pred(ctx, *T) -> R?`.
        /// Touches the matching entry on a hit and returns its mapped result.
        pub fn lookup(*_, comptime R: type, ctx: anytype, comptime pred: fn(@TypeOf(ctx), *T) R?): R? {
            let it = _.iterMut();
            while (item := it.next()) {
                if (res := pred(ctx, item.val)) {
                    _.touchIndex(item.index);
                    return res;
                }
            }
            return null;
        }

        /// Touch the first item matching `pred(ctx, item)`, making it the
        /// most-recently-used item. Returns `true` on hit, `false` on miss.
        pub fn touch(*_, ctx: anytype, comptime pred: fn(@TypeOf(ctx), *const T) bool): bool {
            let it = _.iterMut();
            while (item := it.next()) {
                if (pred(ctx, item.val)) {
                    _.touchIndex(item.index);
                    return true;
                }
            }
            return false;
        }

        /// Remove the first item matching `pred(ctx, item)` from the cache and
        /// return its value, or `null` if no entry matched.
        ///
        /// Compacts the backing slot via swap-remove while preserving the exact
        /// doubly-linked list order of all remaining entries.
        pub fn remove(*_, ctx: anytype, comptime pred: fn(@TypeOf(ctx), *const T) bool): T? {
            let it = _.iterMut();
            while (item := it.next()) {
                if (pred(ctx, item.val)) {
                    return _.removeIndex(item.index);
                }
            }
            return null;
        }

        /// Remove entry at backing slot index `i`, updating links and compacting.
        fn removeIndex(*_, i: u16): T {
            const removed_val = _.entries[@as(usize, i)].val;
            _.unlink(i);
            const last_idx: u16 = @intCast(_.count - 1);
            _.count -= 1;
            if (_.count == 0) {
                _.head = 0;
                _.tail = 0;
                return removed_val;
            }
            if (i != last_idx) {
                const moved = _.entries[@as(usize, last_idx)];
                _.entries[@as(usize, i)] = moved;
                if (_.head == last_idx) {
                    _.head = i;
                } else {
                    _.entries[@as(usize, moved.prev)].next = i;
                }
                if (_.tail == last_idx) {
                    _.tail = i;
                } else {
                    _.entries[@as(usize, moved.next)].prev = i;
                }
            }
            return removed_val;
        }

        /// Iterate over values from most-recently-used to least-recently-used.
        pub fn iter(): Iter {
            return Iter {
                cache: _,
                pos: if (_.count == 0) @intCast(N) else _.head,
            };
        }

        /// Mutable iterator over `(index, *T)` from MRU to LRU.
        pub fn iterMut(*_): IterMut {
            return IterMut {
                cache: _,
                pos: if (_.count == 0) @intCast(N) else _.head,
            };
        }

        /// Move entry `i` to the head of the doubly-linked list.
        fn touchIndex(*_, i: u16) {
            if (i != _.head) {
                _.unlink(i);
                _.pushFront(i);
            }
        }

        fn entryPtr(*_, i: u16): *Entry {
            return &_.entries[@as(usize, i)];
        }

        /// Unlink entry `i` from the doubly-linked list without changing `count`.
        fn unlink(*_, i: u16) {
            const prev = _.entries[@as(usize, i)].prev;
            const next = _.entries[@as(usize, i)].next;

            if (i == _.head) {
                _.head = next;
            } else {
                _.entries[@as(usize, prev)].next = next;
            }

            if (i == _.tail) {
                _.tail = prev;
            } else {
                _.entries[@as(usize, next)].prev = prev;
            }
        }

        /// Push entry `i` to the head of the doubly-linked list.
        fn pushFront(*_, i: u16) {
            if (_.count == 1) {
                _.tail = i;
            } else {
                _.entries[@as(usize, i)].next = _.head;
                _.entries[@as(usize, _.head)].prev = i;
            }
            _.head = i;
        }

        /// Pop the tail entry from the linked list and return its slot index.
        fn popBack(*_): u16 {
            const old_tail = _.tail;
            const new_tail = _.entries[@as(usize, old_tail)].prev;
            _.tail = new_tail;
            return old_tail;
        }
    };
}
