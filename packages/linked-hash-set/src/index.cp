// Source: crates.io/linked_hash_set@0.1.6 (https://github.com/alexheretic/linked-hash-set, Apache-2.0) | Upstream LOC: 1503 -> CP LOC: 1279 (85.1%)

//! # linked-hash-set
//!
//! Pure CP 1:1 port of `crates.io/linked_hash_set@0.1.6` — a hash set that
//! maintains insertion order with O(1) lookup, insertion, removal, refresh
//! (move-to-back), front/back pop, double-ended iteration, lazy set-algebra
//! iterators (`intersection`, `difference`, `symmetricDifference`, `union`),
//! and JSON sequence serialization/deserialization.

const std = @import("std");
import {
    SizeHint,
    StringContext,
    AutoContext,
    NodeType,
    IterType,
    IntoIterType,
    DrainType,
    IntersectionType,
    DifferenceType,
    SymmetricDifferenceType,
    UnionType,
} from "./iter.cp";
import {
    LinkedHashSetVisitor,
    serializeJson,
    deserializeJsonI64,
    deserializeJsonStringsOwned,
} from "./serde.cp";

export {
    SizeHint,
    StringContext,
    AutoContext,
    NodeType,
    IterType,
    IntoIterType,
    DrainType,
    IntersectionType,
    DifferenceType,
    SymmetricDifferenceType,
    UnionType,
} from "./iter.cp";

export {
    LinkedHashSetVisitor,
    serializeJson,
    deserializeJsonI64,
    deserializeJsonStringsOwned,
} from "./serde.cp";

/// Generic insertion-ordered hash set parameterized by element type `T` and hash `Context`.
///
/// Mirrors Rust's `linked_hash_set::LinkedHashSet<T, S>`.
///
/// Internal representation:
/// - Arena-backed doubly-linked list (`nodes` + `free_list` + `head`/`tail`) for O(1)
///   insertion-order traversal, unlink, move-to-back (`refresh`), and front/back pops.
/// - `std.HashMapUnmanaged(T, usize, Context, ...)` mapping each element to its arena slot
///   for O(1) average-case membership queries and removals.
pub fn LinkedHashSetWithContext(comptime T: type, comptime Context: type): type {
    const Node = NodeType(T);
    const Map = std.HashMapUnmanaged(T, usize, Context, std.hash_map.default_max_load_percentage);

    return struct {
        const Self = @This();

        pub const Value = T;
        pub const HashContext = Context;
        pub const Iter = IterType(T);
        pub const IntoIter = IntoIterType(T);
        pub const Drain = DrainType(Self, T);
        pub const Intersection = IntersectionType(Self, T);
        pub const Difference = DifferenceType(Self, T);
        pub const SymmetricDifference = SymmetricDifferenceType(Self, T);
        pub const Union = UnionType(Self, T);

        allocator: std.mem.Allocator,
        context: Context,
        map: Map,
        nodes: std.ArrayList(Node),
        free_list: std.ArrayList(usize),
        head: usize?,
        tail: usize?,
        count: usize,

        /// Creates an empty `LinkedHashSet` with default context.
        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self.withHasher(allocator, Context {});
        }

        /// Alias for `init` mirroring Rust `LinkedHashSet::new()`.
        pub static fn new(allocator: std.mem.Allocator): Self {
            return Self.init(allocator);
        }

        /// Creates an empty `LinkedHashSet` with at least the specified capacity.
        pub static fn withCapacity(allocator: std.mem.Allocator, cap: usize): !Self {
            return try Self.withCapacityAndHasher(allocator, cap, Context {});
        }

        /// Creates an empty `LinkedHashSet` using the provided hash `context`.
        pub static fn withHasher(allocator: std.mem.Allocator, context: Context): Self {
            return Self {
                allocator: allocator,
                context: context,
                map: .{},
                nodes: .empty,
                free_list: .empty,
                head: null,
                tail: null,
                count: 0,
            };
        }

        /// Creates an empty `LinkedHashSet` with the specified capacity and hash `context`.
        pub static fn withCapacityAndHasher(allocator: std.mem.Allocator, cap: usize, context: Context): !Self {
            let set = Self.withHasher(allocator, context);
            errdefer set.deinit();
            if (cap > 0) {
                try set.reserve(cap);
            }
            return set;
        }

        /// Constructs a `LinkedHashSet` from a slice of elements in order.
        pub static fn fromSlice(allocator: std.mem.Allocator, items: []const T): !Self {
            let set = try Self.withCapacity(allocator, items.len);
            errdefer set.deinit();
            for (i of 0..items.len) {
                * = try set.insert(items[i]);
            }
            return set;
        }

        /// Releases all allocated memory owned by this set.
        pub fn deinit(*_) {
            _.map.deinit(_.allocator);
            _.nodes.deinit(_.allocator);
            _.free_list.deinit(_.allocator);
            _.head = null;
            _.tail = null;
            _.count = 0;
        }

        /// Returns a reference to the set's hash context.
        pub fn hasher(): *const Context {
            return &_.context;
        }

        /// Returns the number of elements the set can hold without reallocating.
        pub fn capacity(): usize {
            return _.map.capacity() as usize;
        }

        /// Reserves capacity for at least `additional` more elements to be inserted.
        pub fn reserve(*_, additional: usize): !void {
            const target_u32: u32 = std.math.cast(u32, _.count +| additional) ?? std.math.maxInt(u32);
            try _.map.ensureTotalCapacityContext(_.allocator, target_u32, _.context);
            try _.nodes.ensureTotalCapacity(_.allocator, _.count +| additional);
        }

        /// Shrinks the capacity of the set as much as possible.
        pub fn shrinkToFit(*_) {
            _.nodes.shrinkAndFree(_.allocator, _.nodes.items.len);
            _.free_list.shrinkAndFree(_.allocator, _.free_list.items.len);
        }

        /// Returns the number of elements in the set.
        pub fn len(): usize {
            return _.count;
        }

        /// Returns `true` if the set contains no elements.
        pub fn isEmpty(): bool {
            return _.count == 0;
        }

        /// Clears the set, removing all values while retaining allocated capacity.
        pub fn clear(*_) {
            _.map.clearRetainingCapacity();
            _.nodes.clearRetainingCapacity();
            _.free_list.clearRetainingCapacity();
            _.head = null;
            _.tail = null;
            _.count = 0;
        }

        /// Returns `true` if the set contains a value equal to `value`.
        pub fn contains(value: T): bool {
            return _.map.containsContext(value, _.context);
        }

        /// Returns the stored value equal to `value` if present, or `null`.
        pub fn get(value: T): T? {
            if (idx := _.map.getContext(value, _.context)) {
                return _.nodes.items[idx].value;
            }
            return null;
        }

        /// Internal helper: unlinks node `idx` from the doubly-linked list.
        fn unlinkNode(*_, idx: usize) {
            const node = _.nodes.items[idx];
            if (p := node.prev) {
                _.nodes.items[p].next = node.next;
            } else {
                _.head = node.next;
            }
            if (n := node.next) {
                _.nodes.items[n].prev = node.prev;
            } else {
                _.tail = node.prev;
            }
            _.nodes.items[idx].prev = null;
            _.nodes.items[idx].next = null;
        }

        /// Internal helper: appends node `idx` to the back (tail) of the doubly-linked list.
        fn linkBack(*_, idx: usize) {
            _.nodes.items[idx].prev = _.tail;
            _.nodes.items[idx].next = null;
            if (t := _.tail) {
                _.nodes.items[t].next = idx;
            } else {
                _.head = idx;
            }
            _.tail = idx;
        }

        /// Internal helper: prepends node `idx` to the front (head) of the doubly-linked list.
        fn linkFront(*_, idx: usize) {
            _.nodes.items[idx].prev = null;
            _.nodes.items[idx].next = _.head;
            if (h := _.head) {
                _.nodes.items[h].prev = idx;
            } else {
                _.tail = idx;
            }
            _.head = idx;
        }

        /// Internal helper: allocates a node slot (reusing `free_list` if non-empty).
        fn allocNode(*_, value: T): !usize {
            if (_.free_list.items.len > 0) {
                const idx = _.free_list.items[_.free_list.items.len - 1];
                _.free_list.items.len -= 1;
                _.nodes.items[idx] = Node {
                    value: value,
                    prev: null,
                    next: null,
                    alive: true,
                };
                return idx;
            }
            const idx = _.nodes.items.len;
            try _.nodes.append(_.allocator, Node {
                value: value,
                prev: null,
                next: null,
                alive: true,
            });
            return idx;
        }

        /// Marks the entry matching `value` as most recently inserted (moves it to the back).
        ///
        /// Returns `true` if the value was present, `false` otherwise.
        pub fn refresh(*_, value: T): bool {
            if (idx := _.map.getContext(value, _.context)) {
                if (t := _.tail) {
                    if (t == idx) return true;
                }
                _.unlinkNode(idx);
                _.linkBack(idx);
                return true;
            }
            return false;
        }

        /// Moves the entry matching `value` to the front (oldest position) if present.
        ///
        /// Returns `true` if the value was present, `false` otherwise.
        pub fn moveToFront(*_, value: T): bool {
            if (idx := _.map.getContext(value, _.context)) {
                if (h := _.head) {
                    if (h == idx) return true;
                }
                _.unlinkNode(idx);
                _.linkFront(idx);
                return true;
            }
            return false;
        }

        /// Adds a value to the set, replacing the existing value if already present
        /// and returning the previous value (moving the entry to the back).
        pub fn replace(*_, value: T): !T? {
            if (idx := _.map.getContext(value, _.context)) {
                const old = _.nodes.items[idx].value;
                _.nodes.items[idx].value = value;
                if (t := _.tail) {
                    if (t != idx) {
                        _.unlinkNode(idx);
                        _.linkBack(idx);
                    }
                }
                return old;
            }
            * = try _.insert(value);
            return null;
        }

        /// Returns the existing value matching `value`, or inserts `value` and returns it.
        pub fn getOrInsert(*_, value: T): !T {
            if (existing := _.get(value)) {
                return existing;
            }
            * = try _.insert(value);
            return value;
        }

        /// Retains only the elements specified by the predicate `pred`, preserving insertion order.
        pub fn retain(*_, pred: fn (T) bool) {
            let cur = _.head;
            while (idx := cur) {
                const next_idx = _.nodes.items[idx].next;
                const val = _.nodes.items[idx].value;
                if (!pred(val)) {
                    * = _.map.removeContext(val, _.context);
                    _.unlinkNode(idx);
                    _.nodes.items[idx].alive = false;
                    _.free_list.append(_.allocator, idx) catch {};
                    _.count -= 1;
                }
                cur = next_idx;
            }
        }

        /// Extends this set with all elements from an arbitrary iterator with `.next() -> T?`.
        pub fn extendIter(*_, iter_src: anytype): !void {
            while (item := iter_src.next()) {
                * = try _.insert(item);
            }
        }

        /// Constructs a `LinkedHashSet` from any iterator with `.next() -> T?`.
        pub static fn fromIter(allocator: std.mem.Allocator, iter_src: anytype): !Self {
            let set = Self.init(allocator);
            errdefer set.deinit();
            try set.extendIter(iter_src);
            return set;
        }

        /// Adds a value to the set.
        ///
        /// If the set did not have this value present, `true` is returned.
        /// If the set did have this value present, `false` is returned, the value is
        /// replaced, and the entry is moved to the back (most recent position).
        pub fn insert(*_, value: T): !bool {
            if (idx := _.map.getContext(value, _.context)) {
                _.nodes.items[idx].value = value;
                if (t := _.tail) {
                    if (t != idx) {
                        _.unlinkNode(idx);
                        _.linkBack(idx);
                    }
                }
                return false;
            }
            const idx = try _.allocNode(value);
            errdefer {
                _.nodes.items[idx].alive = false;
                _.free_list.append(_.allocator, idx) catch {};
            }
            try _.map.putContext(_.allocator, value, idx, _.context);
            _.linkBack(idx);
            _.count += 1;
            return true;
        }

        /// Adds a value to the set if it is not already present, without changing
        /// the order of an existing entry.
        ///
        /// Returns `true` if the value was newly inserted, `false` if already present.
        pub fn insertIfAbsent(*_, value: T): !bool {
            if (_.map.containsContext(value, _.context)) {
                return false;
            }
            return try _.insert(value);
        }

        /// Removes a value from the set. Returns `true` if the value was present.
        pub fn remove(*_, value: T): bool {
            if (kv := _.map.fetchRemoveContext(value, _.context)) {
                const idx = kv.value;
                _.unlinkNode(idx);
                _.nodes.items[idx].alive = false;
                _.free_list.append(_.allocator, idx) catch {};
                _.count -= 1;
                return true;
            }
            return false;
        }

        /// Removes and returns the stored value matching `value`, or `null` if absent.
        pub fn take(*_, value: T): T? {
            if (kv := _.map.fetchRemoveContext(value, _.context)) {
                const idx = kv.value;
                const val = _.nodes.items[idx].value;
                _.unlinkNode(idx);
                _.nodes.items[idx].alive = false;
                _.free_list.append(_.allocator, idx) catch {};
                _.count -= 1;
                return val;
            }
            return null;
        }

        /// Returns the first (oldest) element in the set, or `null` if empty.
        pub fn front(): T? {
            if (idx := _.head) return _.nodes.items[idx].value;
            return null;
        }

        /// Removes and returns the first (oldest) element in the set, or `null` if empty.
        pub fn popFront(*_): T? {
            if (idx := _.head) {
                const val = _.nodes.items[idx].value;
                * = _.map.removeContext(val, _.context);
                _.unlinkNode(idx);
                _.nodes.items[idx].alive = false;
                _.free_list.append(_.allocator, idx) catch {};
                _.count -= 1;
                return val;
            }
            return null;
        }

        /// Returns the last (newest) element in the set, or `null` if empty.
        pub fn back(): T? {
            if (idx := _.tail) return _.nodes.items[idx].value;
            return null;
        }

        /// Removes and returns the last (newest) element in the set, or `null` if empty.
        pub fn popBack(*_): T? {
            if (idx := _.tail) {
                const val = _.nodes.items[idx].value;
                * = _.map.removeContext(val, _.context);
                _.unlinkNode(idx);
                _.nodes.items[idx].alive = false;
                _.free_list.append(_.allocator, idx) catch {};
                _.count -= 1;
                return val;
            }
            return null;
        }

        /// Returns an immutable double-ended iterator over elements in insertion order.
        pub fn iter(): Iter {
            return Iter.init(_.nodes.items, _.head, _.tail, _.count);
        }

        /// Consumes the set into an owning double-ended iterator (`IntoIter`).
        pub fn intoIter(*_): IntoIter {
            const it = IntoIter.init(_.allocator, _.nodes, _.head, _.tail, _.count);
            _.map.deinit(_.allocator);
            _.free_list.deinit(_.allocator);
            _.map = .{};
            _.nodes = .empty;
            _.free_list = .empty;
            _.head = null;
            _.tail = null;
            _.count = 0;
            return it;
        }

        /// Returns a draining iterator that removes elements in insertion order.
        pub fn drain(*_): Drain {
            return Drain.init(_);
        }

        /// Visits the values representing the difference (`self \ other`), in `self`'s order.
        pub fn difference(other: *const Self): Difference {
            return Difference.init(_.iter(), other);
        }

        /// Visits the values representing the symmetric difference (`self ^ other`).
        pub fn symmetricDifference(*_, other: *const Self): SymmetricDifference {
            return SymmetricDifference.init(_.difference(other), other.difference(_));
        }

        /// Visits the values representing the intersection (`self & other`), in `self`'s order.
        pub fn intersection(other: *const Self): Intersection {
            return Intersection.init(_.iter(), other);
        }

        /// Visits the values representing the union (`self | other`).
        pub fn unionIter(*_, other: *const Self): Union {
            return Union.init(_.iter(), other.difference(_));
        }

        /// Returns `true` if `self` has no elements in common with `other`.
        pub fn isDisjoint(other: *const Self): bool {
            let it = _.iter();
            while (v := it.next()) {
                if (other.contains(v)) return false;
            }
            return true;
        }

        /// Returns `true` if all elements in `self` are also in `other`.
        pub fn isSubset(other: *const Self): bool {
            if (_.len() > other.len()) return false;
            let it = _.iter();
            while (v := it.next()) {
                if (!other.contains(v)) return false;
            }
            return true;
        }

        /// Returns `true` if `self` contains all elements in `other`.
        pub fn isSuperset(other: *const Self): bool {
            return other.isSubset(&_);
        }

        /// Extends this set with all elements from `items`.
        pub fn extendSlice(*_, items: []const T): !void {
            try _.reserve(items.len);
            for (i of 0..items.len) {
                * = try _.insert(items[i]);
            }
        }

        /// Deep-clones this set preserving insertion order.
        pub fn clone(): !Self {
            let copy = try Self.withCapacityAndHasher(_.allocator, _.count, _.context);
            errdefer copy.deinit();
            let it = _.iter();
            while (v := it.next()) {
                * = try copy.insert(v);
            }
            return copy;
        }

        /// Returns `true` if `self` and `other` contain the same elements (order-independent,
        /// matching Rust `PartialEq for LinkedHashSet` where set equality ignores order).
        pub fn eql(other: *const Self): bool {
            if (_.count != other.count) return false;
            let it = _.iter();
            while (v := it.next()) {
                if (!other.contains(v)) return false;
            }
            return true;
        }

        /// Returns `true` if `self` and `other` have identical elements in the exact same order.
        pub fn eqlOrdered(other: *const Self): bool {
            if (_.count != other.count) return false;
            let it1 = _.iter();
            let it2 = other.iter();
            while (a := it1.next()) {
                const b = it2.next() ?? return false;
                if (!_.context.eql(a, b)) return false;
            }
            return true;
        }

        /// Computes an order-sensitive hash over the elements in insertion order
        /// (matching Rust `Hash for LinkedHashSet`).
        pub fn hashValue(): u64 {
            let h = std.hash.Wyhash.init(0);
            let it = _.iter();
            while (v := it.next()) {
                const elem_h = _.context.hash(v);
                h.update(std.mem.asBytes(&elem_h));
            }
            return h.final();
        }

        /// Returns a new `LinkedHashSet` representing the union `self | other` (mirrors `BitOr`).
        pub fn bitOr(*_, other: *const Self): !Self {
            let out = try Self.withCapacityAndHasher(_.allocator, _.count + other.count, _.context);
            errdefer out.deinit();
            let it = _.unionIter(other);
            while (v := it.next()) {
                * = try out.insert(v);
            }
            return out;
        }

        /// Returns a new `LinkedHashSet` representing the intersection `self & other` (mirrors `BitAnd`).
        pub fn bitAnd(other: *const Self): !Self {
            const min_cap = if (_.count < other.count) _.count else other.count;
            let out = try Self.withCapacityAndHasher(_.allocator, min_cap, _.context);
            errdefer out.deinit();
            let it = _.intersection(other);
            while (v := it.next()) {
                * = try out.insert(v);
            }
            return out;
        }

        /// Returns a new `LinkedHashSet` representing the symmetric difference `self ^ other` (mirrors `BitXor`).
        pub fn bitXor(*_, other: *const Self): !Self {
            let out = try Self.withCapacityAndHasher(_.allocator, _.count + other.count, _.context);
            errdefer out.deinit();
            let it = _.symmetricDifference(other);
            while (v := it.next()) {
                * = try out.insert(v);
            }
            return out;
        }

        /// Returns a new `LinkedHashSet` representing the difference `self - other` (mirrors `Sub`).
        pub fn sub(other: *const Self): !Self {
            let out = try Self.withCapacityAndHasher(_.allocator, _.count, _.context);
            errdefer out.deinit();
            let it = _.difference(other);
            while (v := it.next()) {
                * = try out.insert(v);
            }
            return out;
        }

        /// Collects all elements in insertion order into a newly allocated slice.
        pub fn toSlice(allocator: std.mem.Allocator): ![]T {
            let it = _.iter();
            return try it.collect(allocator);
        }

        /// Formats the set in Rust `Debug` style `{a, b, c}` into a newly allocated string.
        pub fn debugString(allocator: std.mem.Allocator): ![]u8 {
            let out: std.ArrayList(u8) = .empty;
            errdefer out.deinit(allocator);
            try out.append(allocator, '{');
            let it = _.iter();
            let first = true;
            while (v := it.next()) {
                if (!first) try out.appendSlice(allocator, ", ");
                first = false;
                if (T == []const u8) {
                    try out.append(allocator, '"');
                    try out.appendSlice(allocator, v);
                    try out.append(allocator, '"');
                } else {
                    const s = try std.fmt.allocPrint(allocator, "{any}", .{v});
                    defer { unsafe { allocator.free(s); } }
                    try out.appendSlice(allocator, s);
                }
            }
            try out.append(allocator, '}');
            return try out.toOwnedSlice(allocator);
        }
    };
}

/// Default `LinkedHashSet(T)` using `AutoContext(T)` (supports integers, enums, pointers, and `[]const u8`).
pub fn LinkedHashSet(comptime T: type): type {
    return LinkedHashSetWithContext(T, AutoContext(T));
}

/// Convenient concrete alias for a string-keyed `LinkedHashSet`.
pub type StringLinkedHashSet = LinkedHashSet([]const u8);

/// Convenient concrete alias for an `i64`-keyed `LinkedHashSet`.
pub type I64LinkedHashSet = LinkedHashSet(i64);

/// Convenient concrete alias for a `usize`-keyed `LinkedHashSet`.
pub type UsizeLinkedHashSet = LinkedHashSet(usize);
