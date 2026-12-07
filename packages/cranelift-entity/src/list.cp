// Small lists of entity references allocated from a shared memory pool.
// Ported 1:1 from `cranelift-entity@0.138.1/src/list.rs`.

const std = @import("std");

/// Lists are allocated in sizes that are powers of two, starting from 4.
/// Each power of two is assigned a size class number so the block size is `4 << sclass`.
pub const SizeClass = u8;

/// Get the total block size (in elements) of a given size class.
/// Includes the 1-element length header, so the max list length is `sclassSize(sc) - 1`.
pub fn sclassSize(sclass: SizeClass): usize {
    const shift: u6 = @as(u6, @intCast(sclass));
    return @as(usize, 4) << shift;
}

/// Get the size class to use for a given list length.
/// Always leaves room for the length header element in addition to the list elements.
pub fn sclassForLength(count: usize): SizeClass {
    const v: u32 = @as(u32, @intCast(count)) | 3;
    const lz: u8 = @as(u8, @intCast(@clz(v)));
    return 30 - lz;
}

/// Return `true` if `count` is the minimum length in its size class (`count > 3` and power of two).
pub fn isSclassMinLength(count: usize): bool {
    return count > 3 and (count & (count - 1)) == 0;
}

/// A memory pool for storing compact `EntityList(T)` instances.
///
/// All lists live in a single contiguous `ArrayList(T)` backed by per-size-class free lists.
/// Mirrors Rust `cranelift_entity::ListPool<T>`.
pub fn ListPool(comptime T: type): type {
    return struct {
        const Self = @This();

        /// The main array containing all allocated list blocks.
        data: std.ArrayListUnmanaged(T),
        /// Heads of the free lists, one for each size class (0 = empty free list).
        free_heads: std.ArrayListUnmanaged(usize),
        /// Backing allocator.
        allocator: std.mem.Allocator,

        /// Create a new empty `ListPool` using `std.heap.page_allocator`.
        pub static fn new(): Self {
            return Self.init(std.heap.page_allocator);
        }

        /// Create a new empty `ListPool` backed by `allocator`.
        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self {
                data: std.ArrayListUnmanaged(T).empty,
                free_heads: std.ArrayListUnmanaged(usize).empty,
                allocator: allocator,
            };
        }

        /// Create a new `ListPool` with `cap` pre-allocated elements for `data`.
        pub static fn withCapacity(cap: usize, allocator: std.mem.Allocator): !Self {
            let pool = Self.init(allocator);
            try pool.data.ensureTotalCapacity(allocator, cap);
            return pool;
        }

        /// Release all memory held by this pool.
        pub fn deinit(*_) {
            _.data.deinit(_.allocator);
            _.free_heads.deinit(_.allocator);
        }

        /// Clone this pool (both `data` and `free_heads`) using the same allocator.
        pub fn clone(): !Self {
            let copy = Self.init(_.allocator);
            try copy.data.appendSlice(_.allocator, _.data.items);
            try copy.free_heads.appendSlice(_.allocator, _.free_heads.items);
            return copy;
        }

        /// Get the allocated capacity of the pool's main data buffer.
        pub fn capacity(): usize {
            return _.data.capacity;
        }

        /// Clear the pool, invalidating all previously allocated `EntityList` handles.
        /// Retains allocated memory for fast reuse.
        pub fn clear(*_) {
            _.data.clearRetainingCapacity();
            _.free_heads.clearRetainingCapacity();
        }

        /// Compare two pools for equality (ignoring free-list state, matching upstream).
        pub fn eql(other: *const Self): bool {
            if (_.data.items.len != other.data.items.len) {
                return false;
            }
            let i: usize = 0;
            while (i < _.data.items.len) {
                if (!_.data.items[i].eql(other.data.items[i])) {
                    return false;
                }
                i += 1;
            }
            return true;
        }

        /// Read the length of a list handle, or `null` if empty or invalidated.
        pub fn lenOf(list_index: u32): usize? {
            if (list_index == 0) {
                return null;
            }
            const hdr_idx = @as(usize, @intCast(list_index)) - 1;
            if (hdr_idx < _.data.items.len) {
                return _.data.items[hdr_idx].index();
            }
            return null;
        }

        /// Allocate a storage block of size `sclassSize(sclass)` filled with `T.reservedValue()`.
        pub fn allocBlock(*_, sclass: SizeClass): !usize {
            const sc_idx = @as(usize, @intCast(sclass));
            if (sc_idx < _.free_heads.items.len) {
                const head = _.free_heads.items[sc_idx];
                if (head > 0) {
                    _.free_heads.items[sc_idx] = _.data.items[head].index();
                    return head - 1;
                }
            }
            const offset = _.data.items.len;
            const blk_sz = sclassSize(sclass);
            try _.data.ensureUnusedCapacity(_.allocator, blk_sz);
            let i: usize = 0;
            while (i < blk_sz) {
                _.data.appendAssumeCapacity(T.reservedValue());
                i += 1;
            }
            return offset;
        }

        /// Free a previously allocated block of size class `sclass` back onto its free list.
        pub fn freeBlock(*_, block: usize, sclass: SizeClass): !void {
            const sc_idx = @as(usize, @intCast(sclass));
            if (_.free_heads.items.len <= sc_idx) {
                const needed = sc_idx + 1;
                try _.free_heads.ensureTotalCapacity(_.allocator, needed);
                while (_.free_heads.items.len < needed) {
                    _.free_heads.appendAssumeCapacity(0);
                }
            }
            // Clear length header and link onto singly-linked free list.
            _.data.items[block] = T.new(0);
            _.data.items[block + 1] = T.new(_.free_heads.items[sc_idx]);
            _.free_heads.items[sc_idx] = block + 1;
        }

        /// Reallocate a block from `from_sclass` to `to_sclass`, copying `elems_to_copy` elements.
        pub fn reallocBlock(
            *_,
            block: usize,
            from_sclass: SizeClass,
            to_sclass: SizeClass,
            elems_to_copy: usize,
        ): !usize {
            std.debug.assert(elems_to_copy <= sclassSize(from_sclass));
            std.debug.assert(elems_to_copy <= sclassSize(to_sclass));
            const new_block = try _.allocBlock(to_sclass);
            let i: usize = 0;
            while (i < elems_to_copy) {
                _.data.items[new_block + i] = _.data.items[block + i];
                i += 1;
            }
            try _.freeBlock(block, from_sclass);
            return new_block;
        }
    };
}

/// A compact 4-byte list handle of entity references allocated from a `ListPool(T)`.
///
/// Mirrors Rust `cranelift_entity::EntityList<T>`.
pub fn EntityList(comptime T: type): type {
    return struct {
        const Self = @This();
        pub const Pool = ListPool(T);

        /// 1-based index into `pool.data` pointing at the first element (0 = empty list).
        pub raw_index: u32,

        /// Create a new empty `EntityList`.
        pub static fn new(): Self {
            return Self { raw_index: 0 };
        }

        /// Create a new empty `EntityList` (alias matching `Default::default()`).
        pub static fn defaultValue(): Self {
            return Self.new();
        }

        /// Create a new `EntityList` initialized from `slice` inside `pool`.
        pub static fn fromSlice(slice: []const T, pool: *Pool): !Self {
            const count = slice.len;
            if (count == 0) {
                return Self.new();
            }
            const block = try pool.allocBlock(sclassForLength(count));
            pool.data.items[block] = T.new(count);
            let i: usize = 0;
            while (i < count) {
                pool.data.items[block + 1 + i] = slice[i];
                i += 1;
            }
            return Self { raw_index: @as(u32, @intCast(block + 1)) };
        }

        /// Return `true` if the list has length 0.
        pub fn isEmpty(): bool {
            return _.raw_index == 0;
        }

        /// Return the number of elements in the list.
        pub fn len(pool: *const Pool): usize {
            if (n := pool.lenOf(_.raw_index)) {
                return n;
            }
            return 0;
        }

        /// Return `true` if this list handle is valid in `pool` (empty lists are always valid).
        pub fn isValid(pool: *const Pool): bool {
            return _.isEmpty() or pool.lenOf(_.raw_index) != null;
        }

        /// Return the list elements as a read-only slice.
        pub fn asSlice(pool: *const Pool): []const T {
            if (n := pool.lenOf(_.raw_index)) {
                const idx = @as(usize, @intCast(_.raw_index));
                return pool.data.items[idx .. idx + n];
            }
            return [];
        }

        /// Get a single element at `pos`, or `null` if out of bounds.
        pub fn get(pos: usize, pool: *const Pool): T? {
            const s = _.asSlice(pool);
            if (pos < s.len) {
                return s[pos];
            }
            return null;
        }

        /// Get the first element in the list, or `null` if empty.
        pub fn first(pool: *const Pool): T? {
            if (_.isEmpty()) {
                return null;
            }
            return pool.data.items[@as(usize, @intCast(_.raw_index))];
        }

        /// Return the list elements as a mutable slice.
        pub fn asMutSlice(*_, pool: *Pool): []T {
            if (n := pool.lenOf(_.raw_index)) {
                const idx = @as(usize, @intCast(_.raw_index));
                return pool.data.items[idx .. idx + n];
            }
            return [];
        }

        /// Get a mutable pointer to the element at `pos`, or `null` if out of bounds.
        pub fn getMut(*_, pos: usize, pool: *Pool): (*T)? {
            const s = _.asMutSlice(pool);
            if (pos < s.len) {
                return &s[pos];
            }
            return null;
        }

        /// Create a deep clone of this list inside `pool` that does not alias the original list.
        pub fn deepClone(pool: *Pool): !Self {
            if (n := pool.lenOf(_.raw_index)) {
                const src = @as(usize, @intCast(_.raw_index));
                const block = try pool.allocBlock(sclassForLength(n));
                pool.data.items[block] = T.new(n);
                let i: usize = 0;
                while (i < n) {
                    pool.data.items[block + 1 + i] = pool.data.items[src + i];
                    i += 1;
                }
                return Self { raw_index: @as(u32, @intCast(block + 1)) };
            }
            return Self.new();
        }

        /// Remove all elements from the list and return its storage block to `pool`.
        pub fn clear(*_, pool: *Pool): !void {
            const idx = @as(usize, @intCast(_.raw_index));
            if (n := pool.lenOf(_.raw_index)) {
                try pool.freeBlock(idx - 1, sclassForLength(n));
            } else {
                std.debug.assert(idx == 0);
            }
            _.raw_index = 0;
        }

        /// Take ownership of all elements from this list, leaving this list empty.
        pub fn take(*_): Self {
            const prev = Self { raw_index: _.raw_index };
            _.raw_index = 0;
            return prev;
        }

        /// Append `element` to the back of the list and return its inserted index.
        pub fn push(*_, element: T, pool: *Pool): !usize {
            const idx = @as(usize, @intCast(_.raw_index));
            if (n := pool.lenOf(_.raw_index)) {
                const new_len = n + 1;
                let block: usize = idx - 1;
                if (isSclassMinLength(new_len)) {
                    const sc = sclassForLength(n);
                    block = try pool.reallocBlock(idx - 1, sc, sc + 1, n + 1);
                    _.raw_index = @as(u32, @intCast(block + 1));
                }
                pool.data.items[block + new_len] = element;
                pool.data.items[block] = T.new(new_len);
                return n;
            }
            std.debug.assert(idx == 0);
            const block = try pool.allocBlock(sclassForLength(1));
            pool.data.items[block] = T.new(1);
            pool.data.items[block + 1] = element;
            _.raw_index = @as(u32, @intCast(block + 1));
            return 0;
        }

        /// Grow the list by `count` uninitialized/reserved elements at the end and return the full mutable slice.
        fn grow(*_, count: usize, pool: *Pool): ![]T {
            const idx = @as(usize, @intCast(_.raw_index));
            let new_len: usize = 0;
            let block: usize = 0;
            if (n := pool.lenOf(_.raw_index)) {
                const sc = sclassForLength(n);
                new_len = n + count;
                const new_sc = sclassForLength(new_len);
                if (new_sc != sc) {
                    block = try pool.reallocBlock(idx - 1, sc, new_sc, n + 1);
                    _.raw_index = @as(u32, @intCast(block + 1));
                } else {
                    block = idx - 1;
                }
            } else {
                std.debug.assert(idx == 0);
                if (count == 0) {
                    return [];
                }
                new_len = count;
                block = try pool.allocBlock(sclassForLength(new_len));
                _.raw_index = @as(u32, @intCast(block + 1));
            }
            pool.data.items[block] = T.new(new_len);
            return pool.data.items[block + 1 .. block + 1 + new_len];
        }

        /// Append all elements from `elements` to the back of the list.
        pub fn extendSlice(*_, elements: []const T, pool: *Pool): !void {
            if (elements.len == 0) {
                return;
            }
            let dst = try _.grow(elements.len, pool);
            const offset = dst.len - elements.len;
            let i: usize = 0;
            while (i < elements.len) {
                dst[offset + i] = elements[i];
                i += 1;
            }
        }

        /// Copy elements `[src_start..src_end)` from `other` (in the same `pool`) into this list at `dst_pos`.
        /// Panics if `self` and `other` alias the same list handle or bounds are invalid.
        pub fn copyFrom(
            *_,
            other: Self,
            src_start: usize,
            src_end: usize,
            dst_pos: usize,
            pool: *Pool,
        ): !void {
            std.debug.assert(dst_pos <= _.len(pool));
            std.debug.assert(_.raw_index != other.raw_index);
            const other_len = other.len(pool);
            std.debug.assert(src_start <= src_end and src_end <= other_len);
            const count = src_end - src_start;
            if (count == 0) {
                return;
            }
            const other_base = @as(usize, @intCast(other.raw_index)) + src_start;
            try _.growAt(dst_pos, count, pool);
            const dst_base = @as(usize, @intCast(_.raw_index)) + dst_pos;
            let i: usize = 0;
            while (i < count) {
                pool.data.items[dst_base + i] = pool.data.items[other_base + i];
                i += 1;
            }
        }

        /// Insert `element` at position `pos`, shifting trailing elements to the right.
        pub fn insert(*_, pos: usize, element: T, pool: *Pool): !void {
            * = try _.push(element, pool);
            let seq = _.asMutSlice(pool);
            if (pos < seq.len) {
                let i: usize = seq.len - 1;
                while (i > pos) {
                    seq[i] = seq[i - 1];
                    i -= 1;
                }
                seq[pos] = element;
            } else {
                std.debug.assert(pos == seq.len);
            }
        }

        /// Remove the last element from a list of known length `cur_len`.
        fn removeLast(*_, cur_len: usize, pool: *Pool): !void {
            if (cur_len == 1) {
                try _.clear(pool);
                return;
            }
            let block = @as(usize, @intCast(_.raw_index)) - 1;
            if (isSclassMinLength(cur_len)) {
                const sc = sclassForLength(cur_len);
                block = try pool.reallocBlock(block, sc, sc - 1, cur_len);
                _.raw_index = @as(u32, @intCast(block + 1));
            }
            pool.data.items[block] = T.new(cur_len - 1);
        }

        /// Remove the element at `pos`, shifting subsequent elements left (O(n)).
        pub fn remove(*_, pos: usize, pool: *Pool): !void {
            let seq = _.asMutSlice(pool);
            const n = seq.len;
            std.debug.assert(pos < n);
            let i: usize = pos;
            while (i + 1 < n) {
                seq[i] = seq[i + 1];
                i += 1;
            }
            try _.removeLast(n, pool);
        }

        /// Remove the element at `pos` in O(1) by swapping it with the last element.
        pub fn swapRemove(*_, pos: usize, pool: *Pool): !void {
            let seq = _.asMutSlice(pool);
            const n = seq.len;
            std.debug.assert(pos < n);
            if (pos != n - 1) {
                const tmp = seq[pos];
                seq[pos] = seq[n - 1];
                seq[n - 1] = tmp;
            }
            try _.removeLast(n, pool);
        }

        /// Shorten the list down to `new_len` elements (no-op if already `<= new_len`).
        pub fn truncate(*_, new_len: usize, pool: *Pool): !void {
            if (new_len == 0) {
                try _.clear(pool);
                return;
            }
            if (n := pool.lenOf(_.raw_index)) {
                if (n <= new_len) {
                    return;
                }
                const idx = @as(usize, @intCast(_.raw_index));
                const sc = sclassForLength(n);
                const new_sc = sclassForLength(new_len);
                let block: usize = idx - 1;
                if (sc != new_sc) {
                    block = try pool.reallocBlock(idx - 1, sc, new_sc, new_len + 1);
                    _.raw_index = @as(u32, @intCast(block + 1));
                }
                pool.data.items[block] = T.new(new_len);
            }
        }

        /// Grow the list by inserting `count` uninitialized slots at `pos`.
        pub fn growAt(*_, pos: usize, count: usize, pool: *Pool): !void {
            let seq = try _.grow(count, pool);
            if (count == 0) {
                return;
            }
            let i: usize = seq.len;
            while (i > pos + count) {
                i -= 1;
                seq[i] = seq[i - count];
            }
        }
    };
}
