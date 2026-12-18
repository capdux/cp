// Forest of ordered B+-tree maps (`MapForest`, `Map`, `MapCursor`, `MapCursorMut`,
// `MapIter`, `MapIntoIter`, `MapRange`).
// Ported 1:1 from `cranelift-bforest@0.138.1/src/map.rs`.

const std = @import("std");
import {
    Bound,
    BoundKind,
    KeyValue,
    MAP_LEAF_SIZE,
    Node,
    PackedNode,
} from "./common.cp";
import { NodeData } from "./node.cp";
import { NodePool } from "./pool.cp";
import { Path } from "./path.cp";

/// Direction state for double-ended `MapRange` iteration.
pub enum RangeDirection: u8 {
    None = 0,
    Next = 1,
    NextBack = 2,
}

/// Memory pool for a forest of `Map(K, V)` instances.
/// Mirrors Rust `cranelift_bforest::MapForest<K, V>`.
pub fn MapForest(comptime K: type, comptime V: type): type {
    return struct {
        const Self = @This();
        pub const Pool = NodePool(K, V, MAP_LEAF_SIZE);

        pub nodes: Pool,

        /// Create a new empty `MapForest` using `std.heap.page_allocator`.
        pub static fn new(): Self {
            return Self { nodes: Pool.new() };
        }

        /// Create a new empty `MapForest` backed by `allocator`.
        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self { nodes: Pool.init(allocator) };
        }

        /// Release all memory held by this forest.
        pub fn deinit(*_) {
            _.nodes.deinit();
        }

        /// Clear all maps in the forest in O(1), invalidating all existing `Map` handles.
        pub fn clear(*_) {
            _.nodes.clear();
        }
    };
}

/// Internal shared cursor logic used by both `MapCursor` and `MapCursorMut`.
pub fn MapCursorRaw(comptime K: type, comptime V: type): type {
    return struct {
        const Self = @This();
        pub const MapPath = Path(K, V, MAP_LEAF_SIZE);
        pub const Pool = NodePool(K, V, MAP_LEAF_SIZE);
        pub const Data = NodeData(K, V, MAP_LEAF_SIZE);
        pub const Entry = KeyValue(K, V);

        pub path: MapPath,

        pub static fn new(): Self {
            return Self { path: MapPath.defaultValue() };
        }

        pub fn isEmpty(root: *const PackedNode): bool {
            return root.isNone();
        }

        pub fn next(*_, pool: *const Pool): Entry? {
            return _.path.next(pool);
        }

        pub fn prev(*_, root: *const PackedNode, pool: *const Pool): Entry? {
            if (r := root.expand()) {
                return _.path.prev(r, pool);
            }
            return null;
        }

        pub fn key(pool: *const Pool): K? {
            if (lp := _.path.leafPos()) {
                const view = NodeData(K, V, MAP_LEAF_SIZE).unwrapLeafRef(pool.atRef(lp.node));
                if (lp.entry < view.keys.len) {
                    return view.keys[lp.entry];
                }
            }
            return null;
        }

        pub fn value(pool: *const Pool): V? {
            if (lp := _.path.leafPos()) {
                const view = NodeData(K, V, MAP_LEAF_SIZE).unwrapLeafRef(pool.atRef(lp.node));
                if (lp.entry < view.vals.len) {
                    return view.vals[lp.entry];
                }
            }
            return null;
        }

        pub fn valueMut(pool: *Pool): (*V)? {
            if (lp := _.path.leafPos()) {
                const view = pool.atMut(lp.node).unwrapLeafMut();
                if (lp.entry < view.vals.len) {
                    return &view.vals[lp.entry];
                }
            }
            return null;
        }

        pub fn goto(
            *_,
            comptime C: type,
            root: *const PackedNode,
            pool: *const Pool,
            elem: K,
            comp: *const C,
        ): V? {
            if (r := root.expand()) {
                const v = _.path.find(C, elem, r, pool, comp);
                if (v == null) {
                    _.path.normalize(pool);
                }
                return v;
            }
            return null;
        }

        pub fn gotoFirst(*_, root: *const PackedNode, pool: *const Pool): V? {
            if (r := root.expand()) {
                return _.path.first(r, pool).value;
            }
            return null;
        }

        pub fn gotoEnd(*_) {
            _.path = MapPath.defaultValue();
        }

        pub fn tryInsert(
            *_,
            comptime C: type,
            root: *PackedNode,
            pool: *Pool,
            k: K,
            v: V,
            comp: *const C,
        ): !V? {
            if (r := root.expand()) {
                const old = _.path.find(C, k, r, pool, comp);
                if (old != null) {
                    _.path.valueMut(pool).* = v;
                } else {
                    const new_root = try _.path.insert(k, v, pool);
                    root.* = PackedNode.some(new_root);
                }
                return old;
            }
            const node = try pool.allocNode(Data.leaf(k, v));
            root.* = PackedNode.some(node);
            _.path.setRootNode(node);
            return null;
        }

        pub fn remove(*_, root: *PackedNode, pool: *Pool): V? {
            const val = _.value(pool);
            if (val != null) {
                root.* = PackedNode.fromOption(_.path.remove(pool));
            }
            return val;
        }
    };
}

/// Immutable cursor for navigating an ordered `Map(K, V)`.
/// Mirrors Rust `cranelift_bforest::MapCursor<'a, K, V, C>`.
pub fn MapCursor(comptime K: type, comptime V: type, comptime C: type): type {
    return struct {
        const Self = @This();
        pub const Forest = MapForest(K, V);
        pub const Raw = MapCursorRaw(K, V);
        pub const Entry = KeyValue(K, V);

        root: *const PackedNode,
        pool: *const NodePool(K, V, MAP_LEAF_SIZE),
        comp: *const C,
        raw: Raw,

        /// Construct an immutable cursor initially positioned off-the-end.
        pub static fn init(root_ptr: *const PackedNode, forest: *const Forest, comp: *const C): Self {
            return Self {
                root: root_ptr,
                pool: &forest.nodes,
                comp: comp,
                raw: Raw.new(),
            };
        }

        /// Is this cursor pointing to an empty map?
        pub fn isEmpty(): bool {
            return _.raw.isEmpty(_.root);
        }

        /// Advance to the next `(key, value)` pair, or `null` if at end.
        pub fn next(*_): Entry? {
            return _.raw.next(_.pool);
        }

        /// Move to the previous `(key, value)` pair, or `null` if already at first entry.
        pub fn prev(*_): Entry? {
            return _.raw.prev(_.root, _.pool);
        }

        /// Get the current key, or `null` if off-the-end.
        pub fn key(): K? {
            return _.raw.key(_.pool);
        }

        /// Get the current value, or `null` if off-the-end.
        pub fn value(): V? {
            return _.raw.value(_.pool);
        }

        /// Move this cursor to `elem` (or the next larger key if absent).
        pub fn goto(*_, elem: K): V? {
            return _.raw.goto(C, _.root, _.pool, elem, _.comp);
        }

        /// Move this cursor to the first entry in the map.
        pub fn gotoFirst(*_): V? {
            return _.raw.gotoFirst(_.root, _.pool);
        }

        /// Move this cursor to the off-the-end position.
        pub fn gotoEnd(*_) {
            _.raw.gotoEnd();
        }
    };
}

/// Mutable cursor for navigating and modifying an ordered `Map(K, V)`.
/// Mirrors Rust `cranelift_bforest::MapCursorMut<'a, K, V, C>`.
pub fn MapCursorMut(comptime K: type, comptime V: type, comptime C: type): type {
    return struct {
        const Self = @This();
        pub const Forest = MapForest(K, V);
        pub const Raw = MapCursorRaw(K, V);
        pub const Entry = KeyValue(K, V);

        root: *PackedNode,
        pool: *NodePool(K, V, MAP_LEAF_SIZE),
        comp: *const C,
        raw: Raw,

        /// Construct a mutable cursor initially positioned off-the-end.
        pub static fn init(root_ptr: *PackedNode, forest: *Forest, comp: *const C): Self {
            return Self {
                root: root_ptr,
                pool: &forest.nodes,
                comp: comp,
                raw: Raw.new(),
            };
        }

        /// Is this cursor pointing to an empty map?
        pub fn isEmpty(): bool {
            return _.raw.isEmpty(_.root);
        }

        /// Advance to the next `(key, value)` pair, or `null` if at end.
        pub fn next(*_): Entry? {
            return _.raw.next(_.pool);
        }

        /// Move to the previous `(key, value)` pair, or `null` if already at first entry.
        pub fn prev(*_): Entry? {
            return _.raw.prev(_.root, _.pool);
        }

        /// Get the current key, or `null` if off-the-end.
        pub fn key(): K? {
            return _.raw.key(_.pool);
        }

        /// Get the current value, or `null` if off-the-end.
        pub fn value(): V? {
            return _.raw.value(_.pool);
        }

        /// Get a mutable pointer to the current value, or `null` if off-the-end.
        pub fn valueMut(*_): (*V)? {
            return _.raw.valueMut(_.pool);
        }

        /// Move this cursor to `elem` (or the next larger key if absent).
        pub fn goto(*_, elem: K): V? {
            return _.raw.goto(C, _.root, _.pool, elem, _.comp);
        }

        /// Move this cursor to the first entry in the map.
        pub fn gotoFirst(*_): V? {
            return _.raw.gotoFirst(_.root, _.pool);
        }

        /// Move this cursor to the off-the-end position.
        pub fn gotoEnd(*_) {
            _.raw.gotoEnd();
        }

        /// Insert `(k, v)` into the map and leave the cursor at the inserted entry.
        /// Returns the previous value if `k` was already present, or `null`.
        pub fn insert(*_, k: K, v: V): !V? {
            return _.raw.tryInsert(C, _.root, _.pool, k, v, _.comp);
        }

        /// Fallible alias of `insert`.
        pub fn tryInsert(*_, k: K, v: V): !V? {
            return _.raw.tryInsert(C, _.root, _.pool, k, v, _.comp);
        }

        /// Remove the current entry (if any), advance to the next entry, and return the removed value.
        pub fn remove(*_): V? {
            return _.raw.remove(_.root, _.pool);
        }
    };
}

/// Borrowed forward iterator visiting all `(K, V)` pairs of a `Map`.
/// Mirrors Rust `cranelift_bforest::MapIter<'a, K, V>`.
pub fn MapIter(comptime K: type, comptime V: type): type {
    return struct {
        const Self = @This();
        pub const Entry = KeyValue(K, V);
        pub const MapPath = Path(K, V, MAP_LEAF_SIZE);
        pub const Pool = NodePool(K, V, MAP_LEAF_SIZE);

        root: PackedNode,
        pool: *const Pool,
        path: MapPath,

        /// Construct a `MapIter` over `root` inside `pool`.
        pub static fn init(root: PackedNode, pool: *const Pool): Self {
            return Self {
                root: root,
                pool: pool,
                path: MapPath.defaultValue(),
            };
        }

        /// Advance and return the next `(key, value)` pair, or `null` if exhausted.
        pub fn next(*_): Entry? {
            if (r := _.root.take()) {
                return _.path.first(r, _.pool);
            }
            return _.path.next(_.pool);
        }
    };
}

/// Consuming forward iterator owning both a `Map`'s root and its `NodePool`.
/// Mirrors Rust `cranelift_bforest::MapIntoIter<K, V>`.
pub fn MapIntoIter(comptime K: type, comptime V: type): type {
    return struct {
        const Self = @This();
        pub const Entry = KeyValue(K, V);
        pub const MapPath = Path(K, V, MAP_LEAF_SIZE);
        pub const Pool = NodePool(K, V, MAP_LEAF_SIZE);

        root: PackedNode,
        pool: Pool,
        path: MapPath,

        /// Construct a `MapIntoIter` taking ownership of `pool`.
        pub static fn init(root: PackedNode, pool: Pool): Self {
            return Self {
                root: root,
                pool: pool,
                path: MapPath.defaultValue(),
            };
        }

        /// Release the owned `NodePool`.
        pub fn deinit(*_) {
            _.pool.deinit();
        }

        /// Advance and return the next `(key, value)` pair, or `null` if exhausted.
        pub fn next(*_): Entry? {
            if (r := _.root.take()) {
                return _.path.first(r, &_.pool);
            }
            return _.path.next(&_.pool);
        }
    };
}

/// Double-ended iterator over a bounded range of entries in a `Map`.
/// Mirrors Rust `cranelift_bforest::MapRange<'a, K, V, C>`.
pub fn MapRange(comptime K: type, comptime V: type, comptime C: type): type {
    return struct {
        const Self = @This();
        pub const Entry = KeyValue(K, V);
        pub const Cursor = MapCursor(K, V, C);
        pub const KeyBound = Bound(K);

        cursor: Cursor,
        start: KeyBound,
        end: KeyBound,
        direction: RangeDirection,

        /// Construct a `MapRange` over `[start, end]`.
        pub static fn init(cursor: Cursor, start: KeyBound, end: KeyBound): Self {
            return Self {
                cursor: cursor,
                start: start,
                end: end,
                direction: RangeDirection.None,
            };
        }

        fn isInStartBound(k: K): bool {
            if (_.start.kind == BoundKind.Unbounded) {
                return true;
            }
            const ord = _.cursor.comp.cmp(k, _.start.key);
            if (_.start.kind == BoundKind.Included) {
                return ord != std.math.Order.lt;
            }
            return ord == std.math.Order.gt;
        }

        fn isInEndBound(k: K): bool {
            if (_.end.kind == BoundKind.Unbounded) {
                return true;
            }
            const ord = _.cursor.comp.cmp(_.end.key, k);
            if (_.end.kind == BoundKind.Included) {
                return ord != std.math.Order.lt;
            }
            return ord == std.math.Order.gt;
        }

        fn isInBounds(k: K): bool {
            return _.isInStartBound(k) and _.isInEndBound(k);
        }

        /// Advance from the front of the range and return the next `(key, value)` pair.
        pub fn next(*_): Entry? {
            const old_dir = _.direction;
            _.direction = RangeDirection.Next;

            let kv: Entry? = null;
            if (old_dir == RangeDirection.Next) {
                kv = _.cursor.next();
            } else if (_.start.kind == BoundKind.Included) {
                * = _.cursor.goto(_.start.key);
                if (ck := _.cursor.key()) {
                    if (cv := _.cursor.value()) {
                        kv = Entry { key: ck, value: cv };
                    }
                }
            } else if (_.start.kind == BoundKind.Excluded) {
                * = _.cursor.goto(_.start.key);
                if (ck := _.cursor.key()) {
                    if (_.cursor.comp.cmp(_.start.key, ck) == std.math.Order.eq) {
                        kv = _.cursor.next();
                    } else if (cv := _.cursor.value()) {
                        kv = Entry { key: ck, value: cv };
                    }
                }
            } else {
                if (val := _.cursor.gotoFirst()) {
                    if (ck := _.cursor.key()) {
                        kv = Entry { key: ck, value: val };
                    }
                }
            }

            if (item := kv) {
                if (_.isInBounds(item.key)) {
                    _.start = KeyBound.excluded(item.key);
                    return item;
                }
            }
            _.cursor.gotoEnd();
            return null;
        }

        /// Advance from the back of the range and return the previous `(key, value)` pair.
        pub fn nextBack(*_): Entry? {
            const old_dir = _.direction;
            _.direction = RangeDirection.NextBack;

            let kv: Entry? = null;
            if (old_dir == RangeDirection.NextBack) {
                kv = _.cursor.prev();
            } else if (_.end.kind == BoundKind.Included) {
                if (_.cursor.goto(_.end.key) != null) {
                    if (ck := _.cursor.key()) {
                        if (cv := _.cursor.value()) {
                            kv = Entry { key: ck, value: cv };
                        }
                    }
                } else {
                    kv = _.cursor.prev();
                }
            } else if (_.end.kind == BoundKind.Excluded) {
                * = _.cursor.goto(_.end.key);
                if (ck := _.cursor.key()) {
                    if (_.cursor.comp.cmp(_.end.key, ck) == std.math.Order.eq) {
                        kv = _.cursor.prev();
                    } else if (cv := _.cursor.value()) {
                        kv = Entry { key: ck, value: cv };
                    }
                } else {
                    kv = _.cursor.prev();
                }
            } else {
                _.cursor.gotoEnd();
                kv = _.cursor.prev();
            }

            if (item := kv) {
                if (_.isInBounds(item.key)) {
                    _.end = KeyBound.excluded(item.key);
                    return item;
                }
            }
            _.cursor.gotoEnd();
            return null;
        }
    };
}

/// Ordered B+-tree mapping `K -> V` whose nodes live in a shared `MapForest(K, V)`.
/// Empty maps have a compact 4-byte footprint.
/// Mirrors Rust `cranelift_bforest::Map<K, V>`.
pub fn Map(comptime K: type, comptime V: type): type {
    return struct {
        const Self = @This();
        pub const Forest = MapForest(K, V);
        pub const MapPath = Path(K, V, MAP_LEAF_SIZE);
        pub const Entry = KeyValue(K, V);

        pub root: PackedNode,

        /// Create a new empty `Map`.
        pub static fn new(): Self {
            return Self { root: PackedNode.none() };
        }

        /// Alias of `new()` matching `Default::default()`.
        pub static fn defaultValue(): Self {
            return Self.new();
        }

        /// Return `true` if this map contains no entries.
        pub fn isEmpty(): bool {
            return _.root.isNone();
        }

        /// Look up the value stored for `k`, or `null` if absent.
        pub fn get(comptime C: type, k: K, forest: *const Forest, comp: *const C): V? {
            if (r := _.root.expand()) {
                let p = MapPath.defaultValue();
                return p.find(C, k, r, &forest.nodes, comp);
            }
            return null;
        }

        /// Look up `(k, v)` if `k` exists, or the largest stored `(k2, v2)` with `k2 <= k`.
        /// Returns `null` if no stored key is `<= k`.
        pub fn getOrLess(comptime C: type, k: K, forest: *const Forest, comp: *const C): Entry? {
            if (r := _.root.expand()) {
                let p = MapPath.defaultValue();
                if (v := p.find(C, k, r, &forest.nodes, comp)) {
                    return Entry { key: k, value: v };
                }
                return p.prev(r, &forest.nodes);
            }
            return null;
        }

        /// Insert `(k, v)` into the map and return the previous value if `k` existed.
        pub fn insert(*_, comptime C: type, k: K, v: V, forest: *Forest, comp: *const C): !V? {
            let cur = _.cursorMut(C, forest, comp);
            return cur.insert(k, v);
        }

        /// Fallible alias of `insert`.
        pub fn tryInsert(*_, comptime C: type, k: K, v: V, forest: *Forest, comp: *const C): !V? {
            let cur = _.cursorMut(C, forest, comp);
            return cur.tryInsert(k, v);
        }

        /// Remove `k` from the map and return its previous value if present.
        pub fn remove(*_, comptime C: type, k: K, forest: *Forest, comp: *const C): V? {
            let cur = _.cursorMut(C, forest, comp);
            if (cur.goto(k) != null) {
                return cur.remove();
            }
            return null;
        }

        /// Remove all entries from this map and return its nodes to `forest`.
        pub fn clear(*_, forest: *Forest) {
            if (r := _.root.take()) {
                forest.nodes.freeTree(r);
            }
        }

        /// Retain only entries for which `predicate(key, *val)` returns `true`.
        /// The predicate may mutate values in place.
        pub fn retain(*_, forest: *Forest, predicate: *const fn (K, *V) bool) {
            let p = MapPath.defaultValue();
            if (r := _.root.expand()) {
                * = p.first(r, &forest.nodes);
            }
            while (lp := p.leafPos()) {
                const view = forest.nodes.atMut(lp.node).unwrapLeafMut();
                const keep = predicate(view.keys[lp.entry], &view.vals[lp.entry]);
                if (keep) {
                    * = p.next(&forest.nodes);
                } else {
                    _.root = PackedNode.fromOption(p.remove(&forest.nodes));
                }
            }
        }

        /// Create an immutable cursor positioned off-the-end.
        pub fn cursor(*_, comptime C: type, forest: *const Forest, comp: *const C): MapCursor(K, V, C) {
            return MapCursor(K, V, C).init(&_.root, forest, comp);
        }

        /// Create a mutable cursor positioned off-the-end.
        pub fn cursorMut(*_, comptime C: type, forest: *Forest, comp: *const C): MapCursorMut(K, V, C) {
            return MapCursorMut(K, V, C).init(&_.root, forest, comp);
        }

        /// Create a forward iterator yielding `(K, V)` pairs in ascending key order.
        pub fn iter(forest: *const Forest): MapIter(K, V) {
            return MapIter(K, V).init(_.root, &forest.nodes);
        }

        /// Consume this map and `forest` into an owning `MapIntoIter(K, V)`.
        pub fn intoIter(forest: Forest): MapIntoIter(K, V) {
            return MapIntoIter(K, V).init(_.root, forest.nodes);
        }

        /// Create a double-ended range iterator over `[start, end]`.
        pub fn range(
            *_,
            comptime C: type,
            start: Bound(K),
            end: Bound(K),
            forest: *const Forest,
            comp: *const C,
        ): MapRange(K, V, C) {
            return MapRange(K, V, C).init(_.cursor(C, forest, comp), start, end);
        }
    };
}
