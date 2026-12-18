// nonempty/src/core.cp — Core NonEmpty<T>, Iter<T>, IterMut<T>, NonZeroUsize, Ordering, and SerializeError.
// Ported 1:1 from crates.io/nonempty@0.12.0 (src/lib.rs).

const std = @import("std");

/// Ordering result for comparison callbacks (`core::cmp::Ordering`).
export enum Ordering {
    Less,
    Equal,
    Greater,

    /// Reverse this ordering (`Less <-> Greater`, `Equal -> Equal`).
    pub fn reverse(): Ordering {
        return switch (_) {
            Ordering.Less => Ordering.Greater,
            Ordering.Equal => Ordering.Equal,
            Ordering.Greater => Ordering.Less,
        };
    }
}

/// Compare two primitive/orderable values, returning `Ordering`.
export fn compareValues(comptime T: type, a: T, b: T): Ordering {
    if (a < b) {
        return Ordering.Less;
    }
    if (a > b) {
        return Ordering.Greater;
    }
    return Ordering.Equal;
}

/// A `usize` statically guaranteed to be non-zero (`core::num::NonZeroUsize`).
export struct NonZeroUsize {
    pub value: usize,

    /// Minimum valid `NonZeroUsize` (`1`).
    pub static fn minVal(): NonZeroUsize {
        return NonZeroUsize { value: 1 };
    }

    /// Construct a `NonZeroUsize` if `n > 0`, otherwise `null`.
    pub static fn new(n: usize): NonZeroUsize? {
        if (n == 0) {
            return null;
        }
        return NonZeroUsize { value: n };
    }

    /// Construct a `NonZeroUsize` assuming `n > 0` (asserts in debug/checked mode).
    pub static fn newUnchecked(n: usize): NonZeroUsize {
        std.debug.assert(n > 0);
        return NonZeroUsize { value: n };
    }

    /// Return the underlying `usize` value (`>= 1`).
    pub fn get(): usize {
        return _.value;
    }

    /// Saturating addition with a `usize`.
    pub fn saturatingAdd(other: usize): NonZeroUsize {
        const max_u = std.math.maxInt(usize);
        if (other > max_u - _.value) {
            return NonZeroUsize { value: max_u };
        }
        return NonZeroUsize { value: _.value + other };
    }

    /// Equality check.
    pub fn eql(other: NonZeroUsize): bool {
        return _.value == other.value;
    }

    /// Ordering comparison.
    pub fn cmp(other: NonZeroUsize): Ordering {
        return compareValues(usize, _.value, other.value);
    }
}

/// Result of a binary search (`Result<usize, usize>`).
/// If `found` is true, `index` is the position of a matching element (`Ok(index)`).
/// If `found` is false, `index` is the insertion index preserving sort order (`Err(index)`).
export struct BinarySearchResult {
    pub found: bool,
    pub index: usize,

    /// Construct a found result (`Ok(idx)`).
    pub static fn ok(idx: usize): BinarySearchResult {
        return BinarySearchResult { found: true, index: idx };
    }

    /// Construct a not-found result (`Err(idx)`).
    pub static fn err(idx: usize): BinarySearchResult {
        return BinarySearchResult { found: false, index: idx };
    }

    /// Returns true if the element was found.
    pub fn isOk(): bool {
        return _.found;
    }

    /// Returns true if the element was not found.
    pub fn isErr(): bool {
        return !_.found;
    }

    /// Return the index whether found or insertion point (`unwrap_or_else(|x| x)`).
    pub fn indexOrInsert(): usize {
        return _.index;
    }

    /// Equality check.
    pub fn eql(other: BinarySearchResult): bool {
        return _.found == other.found && _.index == other.index;
    }
}

/// Result of `NonEmpty.splitFirst()`: guaranteed head pointer and tail slice.
export struct SplitFirstResult<T> {
    pub head: *const T,
    pub tail: []const T,
}

/// Result of `NonEmpty.split()`: guaranteed first pointer, middle slice, and optional last pointer.
export struct SplitResult<T> {
    pub first: *const T,
    pub middle: []const T,
    pub last: (*const T)?,
}

/// Result of `NonEmpty.intoPair()`: owned head element and owned tail `ArrayList`.
export struct PairResult<T> {
    pub head: T,
    pub tail: std.ArrayList(T),
}

/// Deserialization / conversion error for empty vectors (`nonempty::serialize::Error`).
export enum SerializeError {
    Empty,

    /// Human-readable error message (`fmt::Display`).
    pub fn display(): []const u8 {
        return switch (_) {
            SerializeError.Empty => "the vector provided was empty, NonEmpty needs at least one element",
        };
    }
}

/// Double-ended, exact-size, fused immutable iterator over `NonEmpty<T>` (`nonempty::Iter`).
export struct Iter<T> {
    pub head: (*const T)?,
    pub tail: []const T,

    /// Advance the iterator from the front and return the next element pointer (`Iterator::next`).
    pub fn next(*_): (*const T)? {
        if (_.head != null) {
            const val = _.head.?;
            _.head = null;
            return val;
        }
        if (_.tail.len > 0) {
            const first_ptr: *const T = &_.tail[0];
            _.tail = _.tail[1..];
            return first_ptr;
        }
        return null;
    }

    /// Advance the iterator from the back and return the next element pointer (`DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): (*const T)? {
        if (_.tail.len > 0) {
            const last_idx = _.tail.len - 1;
            const last_ptr: *const T = &_.tail[last_idx];
            _.tail = _.tail[0..last_idx];
            return last_ptr;
        }
        if (_.head != null) {
            const val = _.head.?;
            _.head = null;
            return val;
        }
        return null;
    }

    /// Return the exact remaining length of the iterator (`ExactSizeIterator::len`).
    pub fn len(): usize {
        const head_len: usize = if (_.head != null) 1 else 0;
        return _.tail.len + head_len;
    }

    /// Return true if no elements remain.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// Double-ended mutable iterator over `NonEmpty<T>` (`NonEmpty::iter_mut`).
export struct IterMut<T> {
    pub head: (*T)?,
    pub tail: []T,

    /// Advance the mutable iterator from the front.
    pub fn next(*_): (*T)? {
        if (_.head != null) {
            const val = _.head.?;
            _.head = null;
            return val;
        }
        if (_.tail.len > 0) {
            const first_ptr: *T = &_.tail[0];
            _.tail = _.tail[1..];
            return first_ptr;
        }
        return null;
    }

    /// Advance the mutable iterator from the back.
    pub fn nextBack(*_): (*T)? {
        if (_.tail.len > 0) {
            const last_idx = _.tail.len - 1;
            const last_ptr: *T = &_.tail[last_idx];
            _.tail = _.tail[0..last_idx];
            return last_ptr;
        }
        if (_.head != null) {
            const val = _.head.?;
            _.head = null;
            return val;
        }
        return null;
    }

    /// Return the exact remaining length of the mutable iterator.
    pub fn len(): usize {
        const head_len: usize = if (_.head != null) 1 else 0;
        return _.tail.len + head_len;
    }
}

/// Non-empty growable vector (`NonEmpty<T>`).
///
/// Guarantees at least one element (`head`) is always present, followed by
/// zero or more elements in `tail`.
export struct NonEmpty<T> {
    pub head: T,
    pub tail: std.ArrayList(T),
    pub alloc: std.mem.Allocator,

    /// Alias for `NonEmpty.singleton` (`NonEmpty::new`).
    pub static fn new(alloc: std.mem.Allocator, e: T): NonEmpty<T> {
        return NonEmpty<T>.singleton(alloc, e);
    }

    /// Create a new non-empty list with a single initial element (`NonEmpty::singleton`).
    pub static fn singleton(alloc: std.mem.Allocator, head_val: T): NonEmpty<T> {
        let empty_tail: std.ArrayList(T) = .empty;
        return NonEmpty<T> {
            head: head_val,
            tail: empty_tail,
            alloc: alloc,
        };
    }

    /// Create a `NonEmpty` from a `(head, tail)` pair (`From<(T, Vec<T>)>`).
    pub static fn fromPair(alloc: std.mem.Allocator, head_val: T, tail_list: std.ArrayList(T)): NonEmpty<T> {
        return NonEmpty<T> {
            head: head_val,
            tail: tail_list,
            alloc: alloc,
        };
    }

    /// Create a `NonEmpty` from a head element and a slice of tail elements.
    pub static fn fromHeadAndSlice(alloc: std.mem.Allocator, head_val: T, tail_items: []const T): NonEmpty<T> {
        let tail_list: std.ArrayList(T) = .empty;
        if (tail_items.len > 0) {
            tail_list.appendSlice(alloc, tail_items) catch unreachable;
        }
        return NonEmpty<T> {
            head: head_val,
            tail: tail_list,
            alloc: alloc,
        };
    }

    /// Attempt to construct a `NonEmpty` from a slice (`NonEmpty::from_slice`).
    /// Returns `null` if `slice` is empty.
    pub static fn fromSlice(alloc: std.mem.Allocator, slice: []const T): NonEmpty<T>? {
        if (slice.len == 0) {
            return null;
        }
        return NonEmpty<T>.fromHeadAndSlice(alloc, slice[0], slice[1..]);
    }

    /// Attempt to construct a `NonEmpty` by consuming a `std.ArrayList(T)` (`NonEmpty::from_vec`).
    /// Returns `null` if `vec` is empty.
    pub static fn fromVec(alloc: std.mem.Allocator, vec: *std.ArrayList(T)): NonEmpty<T>? {
        if (vec.items.len == 0) {
            return null;
        }
        const head_val = vec.orderedRemove(0);
        const moved_tail = vec.*;
        let fresh: std.ArrayList(T) = .empty;
        vec.* = fresh;
        return NonEmpty<T> {
            head: head_val,
            tail: moved_tail,
            alloc: alloc,
        };
    }

    /// Fallible conversion from `std.ArrayList(T)` (`TryFrom<Vec<T>> for NonEmpty<T>`).
    /// Returns `error.Empty` if `vec` is empty.
    pub static fn tryFromVec(alloc: std.mem.Allocator, vec: *std.ArrayList(T)): NonEmpty<T>! {
        const res = NonEmpty<T>.fromVec(alloc, vec);
        if (res == null) {
            return error.Empty;
        }
        return res.?;
    }

    /// Attempt to collect a slice into a `NonEmpty` (`NonEmpty::collect`).
    /// Returns `null` if `items` is empty.
    pub static fn collect(alloc: std.mem.Allocator, items: []const T): NonEmpty<T>? {
        return NonEmpty<T>.fromSlice(alloc, items);
    }

    /// Release memory owned by the tail buffer.
    pub fn deinit(*_) {
        _.tail.deinit(_.alloc);
    }

    /// Converts from `&NonEmpty<T>` to `NonEmpty<*const T>` (`NonEmpty::as_ref`).
    pub fn asRef(*_, alloc: std.mem.Allocator): NonEmpty<*const T> {
        let ref_tail: std.ArrayList(*const T) = .empty;
        let i: usize = 0;
        while (i < _.tail.items.len) {
            ref_tail.append(alloc, &_.tail.items[i]) catch unreachable;
            i += 1;
        }
        return NonEmpty<*const T> {
            head: &_.head,
            tail: ref_tail,
            alloc: alloc,
        };
    }

    /// Always returns `false` (`NonEmpty::is_empty`).
    pub fn isEmpty(): bool {
        return false;
    }

    /// Get a pointer to the first element. Never fails (`NonEmpty::first`).
    pub fn first(*_): *const T {
        return &_.head;
    }

    /// Get a mutable pointer to the first element. Never fails (`NonEmpty::first_mut`).
    pub fn firstMut(*_): *T {
        return &_.head;
    }

    /// Get the possibly-empty tail slice of the list (`NonEmpty::tail`).
    pub fn tailSlice(): []const T {
        return _.tail.items;
    }

    /// Get the mutable tail slice of the list.
    pub fn tailSliceMut(*_): []T {
        return _.tail.items;
    }

    /// Push an element to the end of the list (`NonEmpty::push`).
    pub fn push(*_, e: T) {
        _.tail.append(_.alloc, e) catch unreachable;
    }

    /// Pop an element from the end of the list (`NonEmpty::pop`).
    /// Returns `null` if only the head element remains.
    pub fn pop(*_): T? {
        return _.tail.pop();
    }

    /// Inserts an element at position `index` within the vector, shifting all elements
    /// after it to the right (`NonEmpty::insert`).
    /// Asserts `index <= len`.
    pub fn insert(*_, index: usize, element: T) {
        const cur_len = _.len();
        std.debug.assert(index <= cur_len);
        if (index == 0) {
            const old_head = _.head;
            _.head = element;
            _.tail.insert(_.alloc, 0, old_head) catch unreachable;
        } else {
            _.tail.insert(_.alloc, index - 1, element) catch unreachable;
        }
    }

    /// Get the length of the list (`NonEmpty::len`, always `>= 1`).
    pub fn len(): usize {
        return _.tail.items.len + 1;
    }

    /// Gets the length of the list as a `NonZeroUsize` (`NonEmpty::len_nonzero`).
    pub fn lenNonzero(): NonZeroUsize {
        const max_u = std.math.maxInt(usize);
        const tail_len = _.tail.items.len;
        const total = if (tail_len == max_u) max_u else tail_len + 1;
        return NonZeroUsize.newUnchecked(total);
    }

    /// Get the capacity of the list as a `NonZeroUsize` (`NonEmpty::capacity`).
    pub fn capacity(): NonZeroUsize {
        return NonZeroUsize.minVal().saturatingAdd(_.tail.capacity);
    }

    /// Get a pointer to the last element. Never fails (`NonEmpty::last`).
    pub fn last(*_): *const T {
        if (_.tail.items.len == 0) {
            return &_.head;
        }
        return &_.tail.items[_.tail.items.len - 1];
    }

    /// Get a mutable pointer to the last element. Never fails (`NonEmpty::last_mut`).
    pub fn lastMut(*_): *T {
        if (_.tail.items.len == 0) {
            return &_.head;
        }
        return &_.tail.items[_.tail.items.len - 1];
    }

    /// Check whether an element is contained in the list (`NonEmpty::contains`).
    pub fn contains(x: T): bool {
        if (_.head == x) {
            return true;
        }
        let i: usize = 0;
        while (i < _.tail.items.len) {
            if (_.tail.items[i] == x) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Check whether an element is contained in the list using a custom equality predicate.
    pub fn containsBy(x: T, eq_fn: fn(T, T): bool): bool {
        if (eq_fn(_.head, x)) {
            return true;
        }
        let i: usize = 0;
        while (i < _.tail.items.len) {
            if (eq_fn(_.tail.items[i], x)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Get an element pointer by index (`NonEmpty::get`).
    pub fn get(*_, index: usize): (*const T)? {
        if (index == 0) {
            return &_.head;
        }
        const tail_idx = index - 1;
        if (tail_idx < _.tail.items.len) {
            return &_.tail.items[tail_idx];
        }
        return null;
    }

    /// Get a mutable element pointer by index (`NonEmpty::get_mut`).
    pub fn getMut(*_, index: usize): (*T)? {
        if (index == 0) {
            return &_.head;
        }
        const tail_idx = index - 1;
        if (tail_idx < _.tail.items.len) {
            return &_.tail.items[tail_idx];
        }
        return null;
    }

    /// Unchecked index access (`Index<usize>`). Asserts `index < len`.
    pub fn at(*_, index: usize): *const T {
        if (index == 0) {
            return &_.head;
        }
        return &_.tail.items[index - 1];
    }

    /// Unchecked mutable index access (`IndexMut<usize>`). Asserts `index < len`.
    pub fn atMut(*_, index: usize): *T {
        if (index == 0) {
            return &_.head;
        }
        return &_.tail.items[index - 1];
    }

    /// Truncate the list to `new_len`. Asserts `new_len >= 1` (`NonEmpty::truncate`).
    pub fn truncate(*_, new_len: usize) {
        std.debug.assert(new_len >= 1);
        const new_tail_len = new_len - 1;
        if (new_tail_len < _.tail.items.len) {
            _.tail.shrinkRetainingCapacity(new_tail_len);
        }
    }

    /// Return a double-ended, exact-size immutable iterator (`NonEmpty::iter`).
    pub fn iter(*_): Iter<T> {
        return Iter<T> {
            head: &_.head,
            tail: _.tail.items,
        };
    }

    /// Return a double-ended mutable iterator (`NonEmpty::iter_mut`).
    pub fn iterMut(*_): IterMut<T> {
        return IterMut<T> {
            head: &_.head,
            tail: _.tail.items,
        };
    }

    /// Deconstruct a `NonEmpty` into its head pointer and tail slice (`NonEmpty::split_first`).
    pub fn splitFirst(*_): SplitFirstResult<T> {
        return SplitFirstResult<T> {
            head: &_.head,
            tail: _.tail.items,
        };
    }

    /// Deconstruct a `NonEmpty` into its first, middle slice, and optional last element (`NonEmpty::split`).
    /// If there is only one element then `last` is `null`.
    pub fn split(*_): SplitResult<T> {
        if (_.tail.items.len == 0) {
            return SplitResult<T> {
                first: &_.head,
                middle: _.tail.items[0..0],
                last: null,
            };
        }
        const last_idx = _.tail.items.len - 1;
        return SplitResult<T> {
            first: &_.head,
            middle: _.tail.items[0..last_idx],
            last: &_.tail.items[last_idx],
        };
    }

    /// Append all elements from `other` into the tail and clear `other` (`NonEmpty::append`).
    pub fn append(*_, other: *std.ArrayList(T)) {
        if (other.items.len > 0) {
            _.tail.appendSlice(_.alloc, other.items) catch unreachable;
            other.clearRetainingCapacity();
        }
    }

    /// Extend the tail with elements copied from a slice (`Extend<T>`).
    pub fn extendSlice(*_, items: []const T) {
        if (items.len > 0) {
            _.tail.appendSlice(_.alloc, items) catch unreachable;
        }
    }

    /// A structure-preserving `map` (`NonEmpty::map`).
    pub fn map(comptime U: type, f: fn(T): U): NonEmpty<U> {
        let mapped_tail: std.ArrayList(U) = .empty;
        let i: usize = 0;
        while (i < _.tail.items.len) {
            mapped_tail.append(_.alloc, f(_.tail.items[i])) catch unreachable;
            i += 1;
        }
        return NonEmpty<U> {
            head: f(_.head),
            tail: mapped_tail,
            alloc: _.alloc,
        };
    }

    /// A structure-preserving, fallible mapping function (`NonEmpty::try_map`).
    pub fn tryMap(comptime U: type, f: fn(T): U!): NonEmpty<U>! {
        const mapped_head = try f(_.head);
        let mapped_tail: std.ArrayList(U) = .empty;
        errdefer mapped_tail.deinit(_.alloc);
        let i: usize = 0;
        while (i < _.tail.items.len) {
            const mapped_item = try f(_.tail.items[i]);
            mapped_tail.append(_.alloc, mapped_item) catch unreachable;
            i += 1;
        }
        return NonEmpty<U> {
            head: mapped_head,
            tail: mapped_tail,
            alloc: _.alloc,
        };
    }

    /// Structure-preserving `flat_map` (`NonEmpty::flat_map`).
    pub fn flatMap(comptime U: type, f: fn(std.mem.Allocator, T): NonEmpty<U>): NonEmpty<U> {
        let heads = f(_.alloc, _.head);
        let i: usize = 0;
        while (i < _.tail.items.len) {
            let sub = f(_.alloc, _.tail.items[i]);
            heads.push(sub.head);
            heads.extendSlice(sub.tail.items);
            sub.deinit();
            i += 1;
        }
        return heads;
    }

    /// Binary searches this sorted non-empty vector with a comparator function (`NonEmpty::binary_search_by`).
    pub fn binarySearchBy(cmp_fn: fn(*const T): Ordering): BinarySearchResult {
        const head_ord = cmp_fn(&_.head);
        if (head_ord == Ordering.Equal) {
            return BinarySearchResult.ok(0);
        }
        if (head_ord == Ordering.Greater) {
            return BinarySearchResult.err(0);
        }
        // Binary search in tail
        let low: usize = 0;
        let high: usize = _.tail.items.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const ord = cmp_fn(&_.tail.items[mid]);
            if (ord == Ordering.Equal) {
                return BinarySearchResult.ok(mid + 1);
            } else if (ord == Ordering.Less) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        return BinarySearchResult.err(low + 1);
    }

    /// Binary searches this sorted non-empty vector with a context-carrying comparator.
    pub fn binarySearchByCtx(comptime Ctx: type, ctx: Ctx, cmp_fn: fn(Ctx, *const T): Ordering): BinarySearchResult {
        const head_ord = cmp_fn(ctx, &_.head);
        if (head_ord == Ordering.Equal) {
            return BinarySearchResult.ok(0);
        }
        if (head_ord == Ordering.Greater) {
            return BinarySearchResult.err(0);
        }
        let low: usize = 0;
        let high: usize = _.tail.items.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const ord = cmp_fn(ctx, &_.tail.items[mid]);
            if (ord == Ordering.Equal) {
                return BinarySearchResult.ok(mid + 1);
            } else if (ord == Ordering.Less) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        return BinarySearchResult.err(low + 1);
    }

    /// Binary searches this sorted non-empty vector for `x` (`NonEmpty::binary_search`).
    pub fn binarySearch(x: T): BinarySearchResult {
        const head_ord = compareValues(T, _.head, x);
        if (head_ord == Ordering.Equal) {
            return BinarySearchResult.ok(0);
        }
        if (head_ord == Ordering.Greater) {
            return BinarySearchResult.err(0);
        }
        let low: usize = 0;
        let high: usize = _.tail.items.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const ord = compareValues(T, _.tail.items[mid], x);
            if (ord == Ordering.Equal) {
                return BinarySearchResult.ok(mid + 1);
            } else if (ord == Ordering.Less) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        return BinarySearchResult.err(low + 1);
    }

    /// Binary searches this sorted non-empty vector with a key extraction function (`NonEmpty::binary_search_by_key`).
    pub fn binarySearchByKey(comptime B: type, target: B, key_fn: fn(*const T): B): BinarySearchResult {
        const head_ord = compareValues(B, key_fn(&_.head), target);
        if (head_ord == Ordering.Equal) {
            return BinarySearchResult.ok(0);
        }
        if (head_ord == Ordering.Greater) {
            return BinarySearchResult.err(0);
        }
        let low: usize = 0;
        let high: usize = _.tail.items.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const ord = compareValues(B, key_fn(&_.tail.items[mid]), target);
            if (ord == Ordering.Equal) {
                return BinarySearchResult.ok(mid + 1);
            } else if (ord == Ordering.Less) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        return BinarySearchResult.err(low + 1);
    }

    /// Returns the element that gives the maximum value with respect to `cmp_fn` (`NonEmpty::maximum_by`).
    pub fn maximumBy(*_, cmp_fn: fn(*const T, *const T): Ordering): *const T {
        let max_ptr: *const T = &_.head;
        let i: usize = 0;
        while (i < _.tail.items.len) {
            const item_ptr: *const T = &_.tail.items[i];
            if (cmp_fn(max_ptr, item_ptr) == Ordering.Less) {
                max_ptr = item_ptr;
            }
            i += 1;
        }
        return max_ptr;
    }

    /// Returns the element that gives the minimum value with respect to `cmp_fn` (`NonEmpty::minimum_by`).
    pub fn minimumBy(*_, cmp_fn: fn(*const T, *const T): Ordering): *const T {
        let min_ptr: *const T = &_.head;
        let i: usize = 0;
        while (i < _.tail.items.len) {
            const item_ptr: *const T = &_.tail.items[i];
            if (cmp_fn(min_ptr, item_ptr) == Ordering.Greater) {
                min_ptr = item_ptr;
            }
            i += 1;
        }
        return min_ptr;
    }

    /// Returns the maximum element in the non-empty vector (`NonEmpty::maximum`).
    pub fn maximum(*_): *const T {
        let max_ptr: *const T = &_.head;
        let i: usize = 0;
        while (i < _.tail.items.len) {
            if (max_ptr.* < _.tail.items[i]) {
                max_ptr = &_.tail.items[i];
            }
            i += 1;
        }
        return max_ptr;
    }

    /// Returns the minimum element in the non-empty vector (`NonEmpty::minimum`).
    pub fn minimum(*_): *const T {
        let min_ptr: *const T = &_.head;
        let i: usize = 0;
        while (i < _.tail.items.len) {
            if (min_ptr.* > _.tail.items[i]) {
                min_ptr = &_.tail.items[i];
            }
            i += 1;
        }
        return min_ptr;
    }

    /// Returns the element that gives the maximum value with respect to `key_fn` (`NonEmpty::maximum_by_key`).
    pub fn maximumByKey(*_, comptime U: type, key_fn: fn(*const T): U): *const T {
        let max_ptr: *const T = &_.head;
        let max_key = key_fn(max_ptr);
        let i: usize = 0;
        while (i < _.tail.items.len) {
            const item_ptr: *const T = &_.tail.items[i];
            const item_key = key_fn(item_ptr);
            if (max_key < item_key) {
                max_ptr = item_ptr;
                max_key = item_key;
            }
            i += 1;
        }
        return max_ptr;
    }

    /// Returns the element that gives the minimum value with respect to `key_fn` (`NonEmpty::minimum_by_key`).
    pub fn minimumByKey(*_, comptime U: type, key_fn: fn(*const T): U): *const T {
        let min_ptr: *const T = &_.head;
        let min_key = key_fn(min_ptr);
        let i: usize = 0;
        while (i < _.tail.items.len) {
            const item_ptr: *const T = &_.tail.items[i];
            const item_key = key_fn(item_ptr);
            if (min_key > item_key) {
                min_ptr = item_ptr;
                min_key = item_key;
            }
            i += 1;
        }
        return min_ptr;
    }

    /// Sorts the non-empty vector in ascending order (`NonEmpty::sort`).
    ///
    /// Sorts the tail first and then places `head` at its sorted position.
    pub fn sort(*_) {
        // Stable insertion sort on tail
        let i: usize = 1;
        while (i < _.tail.items.len) {
            const key = _.tail.items[i];
            let j: usize = i;
            while (j > 0 && _.tail.items[j - 1] > key) {
                _.tail.items[j] = _.tail.items[j - 1];
                j -= 1;
            }
            _.tail.items[j] = key;
            i += 1;
        }
        // Binary search where head belongs in tail
        let low: usize = 0;
        let high: usize = _.tail.items.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            if (_.tail.items[mid] < _.head) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        if (low != 0) {
            const new_head = _.tail.orderedRemove(0);
            const old_head = _.head;
            _.head = new_head;
            _.tail.insert(_.alloc, low - 1, old_head) catch unreachable;
        }
    }

    /// Sorts the non-empty vector using a custom comparator (`Ordering`).
    pub fn sortBy(*_, cmp_fn: fn(T, T): Ordering) {
        let i: usize = 1;
        while (i < _.tail.items.len) {
            const key = _.tail.items[i];
            let j: usize = i;
            while (j > 0 && cmp_fn(_.tail.items[j - 1], key) == Ordering.Greater) {
                _.tail.items[j] = _.tail.items[j - 1];
                j -= 1;
            }
            _.tail.items[j] = key;
            i += 1;
        }
        let low: usize = 0;
        let high: usize = _.tail.items.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            if (cmp_fn(_.tail.items[mid], _.head) == Ordering.Less) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        if (low != 0) {
            const new_head = _.tail.orderedRemove(0);
            const old_head = _.head;
            _.head = new_head;
            _.tail.insert(_.alloc, low - 1, old_head) catch unreachable;
        }
    }

    /// Turns a non-empty list into a `std.ArrayList(T)` (`From<NonEmpty<T>> for Vec<T>`).
    pub fn intoVec(*_): std.ArrayList(T) {
        let out: std.ArrayList(T) = .empty;
        out.ensureTotalCapacity(_.alloc, _.tail.items.len + 1) catch unreachable;
        out.append(_.alloc, _.head) catch unreachable;
        if (_.tail.items.len > 0) {
            out.appendSlice(_.alloc, _.tail.items) catch unreachable;
        }
        _.tail.deinit(_.alloc);
        let empty_tail: std.ArrayList(T) = .empty;
        _.tail = empty_tail;
        return out;
    }

    /// Turns a non-empty list into a `(head, tail)` pair (`From<NonEmpty<T>> for (T, Vec<T>)`).
    pub fn intoPair(*_): PairResult<T> {
        const moved_tail = _.tail;
        let empty_tail: std.ArrayList(T) = .empty;
        _.tail = empty_tail;
        return PairResult<T> {
            head: _.head,
            tail: moved_tail,
        };
    }

    /// Clone this `NonEmpty<T>` into a new allocation (`Clone`).
    pub fn clone(): NonEmpty<T> {
        let new_tail: std.ArrayList(T) = .empty;
        if (_.tail.items.len > 0) {
            new_tail.appendSlice(_.alloc, _.tail.items) catch unreachable;
        }
        return NonEmpty<T> {
            head: _.head,
            tail: new_tail,
            alloc: _.alloc,
        };
    }

    /// Element-wise equality comparison (`PartialEq` / `Eq`).
    pub fn eql(other: NonEmpty<T>): bool {
        if (_.head != other.head) {
            return false;
        }
        if (_.tail.items.len != other.tail.items.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.tail.items.len) {
            if (_.tail.items[i] != other.tail.items[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Lexicographical ordering comparison (`PartialOrd` / `Ord`).
    pub fn cmp(other: NonEmpty<T>): Ordering {
        const head_ord = compareValues(T, _.head, other.head);
        if (head_ord != Ordering.Equal) {
            return head_ord;
        }
        const min_len = if (_.tail.items.len < other.tail.items.len) _.tail.items.len else other.tail.items.len;
        let i: usize = 0;
        while (i < min_len) {
            const item_ord = compareValues(T, _.tail.items[i], other.tail.items[i]);
            if (item_ord != Ordering.Equal) {
                return item_ord;
            }
            i += 1;
        }
        return compareValues(usize, _.tail.items.len, other.tail.items.len);
    }

    /// Default constructor given a default element value (`Default`).
    pub static fn defaultVal(alloc: std.mem.Allocator, default_item: T): NonEmpty<T> {
        return NonEmpty<T>.new(alloc, default_item);
    }
}

/// Flatten a nested `NonEmpty<NonEmpty<T>>` into a single `NonEmpty<T>` (`NonEmpty::flatten`).
/// Consumes and deinitializes the outer and inner `NonEmpty` wrappers.
export fn flattenNonEmpty(comptime T: type, alloc: std.mem.Allocator, full: *NonEmpty<NonEmpty<T> >): NonEmpty<T> {
    let out = NonEmpty<T>.fromHeadAndSlice(alloc, full.head.head, full.head.tail.items);
    full.head.deinit();
    let i: usize = 0;
    while (i < full.tail.items.len) {
        out.push(full.tail.items[i].head);
        out.extendSlice(full.tail.items[i].tail.items);
        full.tail.items[i].deinit();
        i += 1;
    }
    full.tail.deinit(full.alloc);
    return out;
}
