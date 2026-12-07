// Max-heap priority queue ordered by key `K` (e.g. commit timestamp or generation).
// Ported 1:1 from `gix-revwalk/src/queue.rs`.

const std = @import("std");

/// Generic key-value entry stored in `PriorityQueue`.
export fn QueueItem(comptime K: type, comptime T: type): type {
    return struct {
        pub key: K,
        pub value: T,
    };
}

/// A binary max-heap priority queue ordering values `T` by comparable key `K` (largest key first).
/// Mirrors `gix_revwalk::PriorityQueue<K, T>`.
export fn PriorityQueue(comptime K: type, comptime T: type): type {
    return struct {
        pub const Entry = QueueItem(K, T);
        pub items: std.ArrayList(Entry),

        /// Create a new empty priority queue.
        pub static fn new(): @This() {
            const Self = @This();
            return Self { items: .empty };
        }

        /// Release backing storage.
        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.items.deinit(alloc);
        }

        /// Insert `value` ordered by `key`.
        pub fn insert(*_, alloc: std.mem.Allocator, key: K, value: T): !void {
            try _.items.append(alloc, Entry { key: key, value: value });
            _.siftUp(_.items.items.len - 1);
        }

        /// Pop the highest-priority `(key, value)` pair, or `null` if empty.
        pub fn pop(*_): Entry? {
            if (_.items.items.len == 0) return null;
            const top = _.items.items[0];
            const last = _.items.pop().?;
            if (_.items.items.len > 0) {
                _.items.items[0] = last;
                _.siftDown(0);
            }
            return top;
        }

        /// Pop only the highest-priority value, or `null` if empty.
        pub fn popValue(*_): T? {
            const top = _.pop() orelse return null;
            return top.value;
        }

        /// Peek at the highest-priority entry without removing it.
        pub fn peek(): Entry? {
            if (_.items.items.len == 0) return null;
            return _.items.items[0];
        }

        /// Return `true` if the queue contains no items.
        pub fn isEmpty(): bool {
            return _.items.items.len == 0;
        }

        /// Return the number of items currently in the queue.
        pub fn len(): usize {
            return _.items.items.len;
        }

        /// Remove all items while retaining allocated capacity.
        pub fn clear(*_) {
            _.items.clearRetainingCapacity();
        }

        /// Access underlying slice of entries in arbitrary heap order.
        pub fn sliceUnordered(): []const Entry {
            return _.items.items;
        }

        /// Clone this queue into a newly allocated copy.
        pub fn clone(alloc: std.mem.Allocator): !@This() {
            const Self = @This();
            let copy: std.ArrayList(Entry) = .empty;
            try copy.appendSlice(alloc, _.items.items);
            return Self { items: copy };
        }

        fn siftUp(*_, start_idx: usize) {
            let idx = start_idx;
            while (idx > 0) {
                const parent = (idx - 1) / 2;
                if (_.items.items[idx].key > _.items.items[parent].key) {
                    const tmp = _.items.items[idx];
                    _.items.items[idx] = _.items.items[parent];
                    _.items.items[parent] = tmp;
                    idx = parent;
                } else {
                    break;
                }
            }
        }

        fn siftDown(*_, start_idx: usize) {
            const n = _.items.items.len;
            let idx = start_idx;
            while (true) {
                const left = (idx * 2) + 1;
                const right = left + 1;
                let largest = idx;
                if (left < n && _.items.items[left].key > _.items.items[largest].key) {
                    largest = left;
                }
                if (right < n && _.items.items[right].key > _.items.items[largest].key) {
                    largest = right;
                }
                if (largest == idx) break;
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[largest];
                _.items.items[largest] = tmp;
                idx = largest;
            }
        }
    };
}
