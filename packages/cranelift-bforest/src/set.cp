// Forest of ordered B+-tree sets (`SetForest`, `Set`, `SetCursor`, `SetIter`).
// Ported 1:1 from `cranelift-bforest@0.138.1/src/set.rs`.

const std = @import("std");
import {
    Node,
    PackedNode,
    SET_LEAF_SIZE,
    SetValue,
} from "./common.cp";
import { NodeData } from "./node.cp";
import { NodePool } from "./pool.cp";
import { Path } from "./path.cp";

/// Memory pool for a forest of `Set(K)` instances.
/// Mirrors Rust `cranelift_bforest::SetForest<K>`.
pub fn SetForest(comptime K: type): type {
    return struct {
        const Self = @This();
        pub const Pool = NodePool(K, SetValue, SET_LEAF_SIZE);

        pub nodes: Pool,

        /// Create a new empty `SetForest` using `std.heap.page_allocator`.
        pub static fn new(): Self {
            return Self { nodes: Pool.new() };
        }

        /// Create a new empty `SetForest` backed by `allocator`.
        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self { nodes: Pool.init(allocator) };
        }

        /// Release all memory held by this forest.
        pub fn deinit(*_) {
            _.nodes.deinit();
        }

        /// Clear all sets in the forest in O(1), invalidating all existing `Set` handles.
        pub fn clear(*_) {
            _.nodes.clear();
        }
    };
}

/// Cursor for navigating and modifying an ordered `Set(K)`.
/// Mirrors Rust `cranelift_bforest::SetCursor<'a, K, C>`.
pub fn SetCursor(comptime K: type, comptime C: type): type {
    return struct {
        const Self = @This();
        pub const Forest = SetForest(K);
        pub const Pool = NodePool(K, SetValue, SET_LEAF_SIZE);
        pub const Data = NodeData(K, SetValue, SET_LEAF_SIZE);
        pub const SetPath = Path(K, SetValue, SET_LEAF_SIZE);

        root: *PackedNode,
        pool: *Pool,
        comp: *const C,
        path: SetPath,

        /// Construct a cursor positioned off-the-end.
        pub static fn init(root_ptr: *PackedNode, forest: *Forest, comp: *const C): Self {
            return Self {
                root: root_ptr,
                pool: &forest.nodes,
                comp: comp,
                path: SetPath.defaultValue(),
            };
        }

        /// Is this cursor pointing to an empty set?
        pub fn isEmpty(): bool {
            return _.root.isNone();
        }

        /// Move cursor to the next element and return it, or `null` at end.
        pub fn next(*_): K? {
            if (entry := _.path.next(_.pool)) {
                return entry.key;
            }
            return null;
        }

        /// Move cursor to the previous element and return it, or `null` if at first element.
        pub fn prev(*_): K? {
            if (r := _.root.expand()) {
                if (entry := _.path.prev(r, _.pool)) {
                    return entry.key;
                }
            }
            return null;
        }

        /// Get the current element, or `null` if off-the-end.
        pub fn elem(): K? {
            if (lp := _.path.leafPos()) {
                const view = NodeData(K, SetValue, SET_LEAF_SIZE).unwrapLeafRef(_.pool.atRef(lp.node));
                if (lp.entry < view.keys.len) {
                    return view.keys[lp.entry];
                }
            }
            return null;
        }

        /// Move this cursor to `target`.
        /// Returns `true` if `target` is in the set; otherwise positions at the next larger element and returns `false`.
        pub fn goto(*_, target: K): bool {
            if (r := _.root.expand()) {
                if (_.path.find(C, target, r, _.pool, _.comp) != null) {
                    return true;
                }
                _.path.normalize(_.pool);
                return false;
            }
            return false;
        }

        /// Move this cursor to the first element in the set and return it.
        pub fn gotoFirst(*_): K? {
            if (r := _.root.expand()) {
                return _.path.first(r, _.pool).key;
            }
            return null;
        }

        /// Move this cursor to the off-the-end position.
        pub fn gotoEnd(*_) {
            _.path = SetPath.defaultValue();
        }

        /// Insert `target` into the set and leave the cursor at it.
        /// Returns `true` if newly inserted, `false` if already present.
        pub fn insert(*_, target: K): !bool {
            return _.tryInsert(target);
        }

        /// Fallible alias of `insert`.
        pub fn tryInsert(*_, target: K): !bool {
            if (r := _.root.expand()) {
                if (_.path.find(C, target, r, _.pool, _.comp) == null) {
                    const new_root = try _.path.insert(target, SetValue.new(), _.pool);
                    _.root.* = PackedNode.some(new_root);
                    return true;
                }
                return false;
            }
            const new_root = try _.pool.allocNode(Data.leaf(target, SetValue.new()));
            _.root.* = PackedNode.some(new_root);
            _.path.setRootNode(new_root);
            return true;
        }

        /// Remove the current element (if any), advance to the next element, and return it.
        pub fn remove(*_): K? {
            const cur = _.elem();
            if (cur != null) {
                _.root.* = PackedNode.fromOption(_.path.remove(_.pool));
            }
            return cur;
        }
    };
}

/// Forward iterator visiting all elements of a `Set(K)` in ascending order.
/// Mirrors Rust `cranelift_bforest::SetIter<'a, K>`.
pub fn SetIter(comptime K: type): type {
    return struct {
        const Self = @This();
        pub const Pool = NodePool(K, SetValue, SET_LEAF_SIZE);
        pub const SetPath = Path(K, SetValue, SET_LEAF_SIZE);

        root: PackedNode,
        pool: *const Pool,
        path: SetPath,

        /// Construct a `SetIter` over `root` inside `pool`.
        pub static fn init(root: PackedNode, pool: *const Pool): Self {
            return Self {
                root: root,
                pool: pool,
                path: SetPath.defaultValue(),
            };
        }

        /// Advance and return the next element, or `null` if exhausted.
        pub fn next(*_): K? {
            if (r := _.root.take()) {
                return _.path.first(r, _.pool).key;
            }
            if (entry := _.path.next(_.pool)) {
                return entry.key;
            }
            return null;
        }
    };
}

/// Ordered B+-tree set of `K` whose nodes live in a shared `SetForest(K)`.
/// Empty sets have a compact 4-byte footprint.
/// Mirrors Rust `cranelift_bforest::Set<K>`.
pub fn Set(comptime K: type): type {
    return struct {
        const Self = @This();
        pub const Forest = SetForest(K);
        pub const SetPath = Path(K, SetValue, SET_LEAF_SIZE);

        pub root: PackedNode,

        /// Create a new empty `Set`.
        pub static fn new(): Self {
            return Self { root: PackedNode.none() };
        }

        /// Alias of `new()` matching `Default::default()`.
        pub static fn defaultValue(): Self {
            return Self.new();
        }

        /// Return `true` if this set is empty.
        pub fn isEmpty(): bool {
            return _.root.isNone();
        }

        /// Return `true` if `k` is contained in this set.
        pub fn contains(comptime C: type, k: K, forest: *const Forest, comp: *const C): bool {
            if (r := _.root.expand()) {
                let p = SetPath.defaultValue();
                return p.find(C, k, r, &forest.nodes, comp) != null;
            }
            return false;
        }

        /// Insert `k` into the set. Returns `true` if newly inserted, `false` if already present.
        pub fn insert(*_, comptime C: type, k: K, forest: *Forest, comp: *const C): !bool {
            let cur = _.cursor(C, forest, comp);
            return cur.insert(k);
        }

        /// Fallible alias of `insert`.
        pub fn tryInsert(*_, comptime C: type, k: K, forest: *Forest, comp: *const C): !bool {
            let cur = _.cursor(C, forest, comp);
            return cur.tryInsert(k);
        }

        /// Remove `k` from the set. Returns `true` if `k` was present and removed.
        pub fn remove(*_, comptime C: type, k: K, forest: *Forest, comp: *const C): bool {
            let cur = _.cursor(C, forest, comp);
            if (cur.goto(k)) {
                * = cur.remove();
                return true;
            }
            return false;
        }

        /// Remove all entries from this set and return its nodes to `forest`.
        pub fn clear(*_, forest: *Forest) {
            if (r := _.root.take()) {
                forest.nodes.freeTree(r);
            }
        }

        /// Retain only elements for which `predicate(k)` returns `true`.
        pub fn retain(*_, forest: *Forest, predicate: *const fn (K) bool) {
            let p = SetPath.defaultValue();
            if (r := _.root.expand()) {
                * = p.first(r, &forest.nodes);
            }
            while (lp := p.leafPos()) {
                const k = NodeData(K, SetValue, SET_LEAF_SIZE).unwrapLeafRef(forest.nodes.atRef(lp.node)).keys[lp.entry];
                if (predicate(k)) {
                    * = p.next(&forest.nodes);
                } else {
                    _.root = PackedNode.fromOption(p.remove(&forest.nodes));
                }
            }
        }

        /// Create a cursor positioned off-the-end.
        pub fn cursor(*_, comptime C: type, forest: *Forest, comp: *const C): SetCursor(K, C) {
            return SetCursor(K, C).init(&_.root, forest, comp);
        }

        /// Create a forward iterator visiting all elements in ascending order.
        pub fn iter(forest: *const Forest): SetIter(K) {
            return SetIter(K).init(_.root, &forest.nodes);
        }
    };
}
