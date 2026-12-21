// Mnemonist 0.40.8 — CritbitTreeMap & FixedCritbitTreeMap
// Migrated from critbit-tree-map.js and fixed-critbit-tree-map.js.
// Binary radix (Patricia / Crit-bit) tree for byte-string keys with O(|key|)
// lookup, lexicographical ordering, and fast prefix queries.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { strEq } from "cap:ascii";

// ============================================================================
// 1. Crit-bit Low-Level Helpers
// ============================================================================

const CB_NONE: usize = std.math.maxInt(usize);

/// Compute the byte index and inverted bit mask of the first differing bit
/// between `a` and `b`. Returns `null` if `a` and `b` are byte-identical.
pub struct CritBitDiff {
    byte_index: usize,
    other_bits: u8, // inverted mask: all 1s except 0 at the critical bit
    direction: u1,  // 0 if `a` has 0 at critical bit, 1 if `a` has 1
}

/// Find the critical bit where `a` and `b` first diverge (MSB-first within each byte).
pub fn findCriticalBit(a: []const u8, b: []const u8): CritBitDiff? {
    const min_len = if (a.len < b.len) a.len else b.len;
    let byte_idx: usize = 0;
    while (byte_idx < min_len) : (byte_idx += 1) {
        if (a[byte_idx] != b[byte_idx]) break;
    }
    if (byte_idx == min_len) {
        if (a.len == b.len) return null;
    }
    const ca: u8 = if (byte_idx < a.len) a[byte_idx] else 0;
    const cb: u8 = if (byte_idx < b.len) b[byte_idx] else 0;
    let diff: u8 = ca ^ cb;
    // Find highest differing bit and construct inverted mask `other_bits`
    diff |= diff >> 1;
    diff |= diff >> 2;
    diff |= diff >> 4;
    const crit_bit: u8 = (diff & ~(diff >> 1));
    const other_bits: u8 = ~crit_bit;
    const dir: u1 = if ((ca & crit_bit) != 0) 1 else 0;
    return CritBitDiff{
        byte_index: byte_idx,
        other_bits: other_bits,
        direction: dir,
    };
}

/// Evaluate branching direction (`0` = left, `1` = right) for `key` at `(byte_index, other_bits)`.
pub fn evalCritBitDirection(key: []const u8, byte_index: usize, other_bits: u8): usize {
    const c: u8 = if (byte_index < key.len) key[byte_index] else 0;
    const masked: u16 = (@as(u16, 1) + @as(u16, other_bits | c)) >> 8;
    // Direct bit test equivalent: ((c & ~other_bits) != 0)
    * = masked;
    return if ((c & ~other_bits) != 0) 1 else 0;
}

/// Check if `key` starts with `prefix`.
fn hasPrefixBytes(key: []const u8, prefix: []const u8): bool {
    if (prefix.len > key.len) return false;
    return strEq(key[0..prefix.len], prefix);
}

// ============================================================================
// 2. CritbitTreeMap<V> (critbit-tree-map.js) — Dynamic Arena-Backed Crit-bit Map
// ============================================================================

/// Entry returned by `CritbitTreeMap` queries and iterators.
pub struct CritbitEntry<V> {
    key: []const u8,
    value: V,
}

/// Internal or leaf node in `CritbitTreeMap<V>`.
pub struct CritbitNode<V> {
    is_leaf: bool = true,
    // Internal node fields:
    byte_index: usize = 0,
    other_bits: u8 = 0,
    left: usize = CB_NONE,
    right: usize = CB_NONE,
    // Leaf node fields:
    key: []const u8 = "",
    value: V = undefined,
}

/// Dynamic Crit-bit (binary radix) Tree Map mapping byte-string keys to values
/// of type `V`. Maintains keys in exact unsigned byte lexicographical order.
pub struct CritbitTreeMap<V> {
    nodes: std.ArrayListUnmanaged(CritbitNode<V>) = .empty,
    free_list: std.ArrayListUnmanaged(usize) = .empty,
    root: usize = CB_NONE,
    count: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty CritbitTreeMap.
    pub static fn init(allocator: std.mem.Allocator): CritbitTreeMap<V> {
        return CritbitTreeMap<V>{
            nodes: .empty,
            free_list: .empty,
            root: CB_NONE,
            count: 0,
            allocator: allocator,
        };
    }

    /// Free all arena storage.
    pub fn deinit(*_) {
        _.nodes.deinit(_.allocator);
        _.free_list.deinit(_.allocator);
        _.root = CB_NONE;
        _.count = 0;
    }

    /// Number of stored key-value pairs.
    pub fn size(): usize {
        return _.count;
    }

    /// Returns true if the map is empty.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    fn allocNode(*_, node: CritbitNode<V>): usize! {
        if (_.free_list.items.len > 0) {
            const idx = _.free_list.pop().?;
            _.nodes.items[idx] = node;
            return idx;
        }
        const idx = _.nodes.items.len;
        try _.nodes.append(_.allocator, node);
        return idx;
    }

    /// Traverse from root to the best-matching leaf index for `key`.
    fn findBestLeaf(key: []const u8): usize {
        let cur = _.root;
        while (cur != CB_NONE && !_.nodes.items[cur].is_leaf) {
            const n = _.nodes.items[cur];
            const dir = evalCritBitDirection(key, n.byte_index, n.other_bits);
            cur = if (dir == 0) n.left else n.right;
        }
        return cur;
    }

    /// Look up `key` in O(|key|). Returns value or null.
    pub fn get(key: []const u8): V? {
        if (_.root == CB_NONE) return null;
        const leaf = _.findBestLeaf(key);
        if (leaf == CB_NONE) return null;
        if (strEq(_.nodes.items[leaf].key, key)) {
            return _.nodes.items[leaf].value;
        }
        return null;
    }

    /// Returns true if `key` exists in the tree.
    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    /// Insert or update `(key, value)` in the crit-bit tree.
    pub fn set(*_, key: []const u8, value: V)! {
        if (_.root == CB_NONE) {
            _.root = try _.allocNode(CritbitNode<V>{
                is_leaf: true,
                key: key,
                value: value,
            });
            _.count = 1;
            return;
        }

        // 1. Walk to best-matching leaf
        const best_idx = _.findBestLeaf(key);
        const best_key = _.nodes.items[best_idx].key;

        // 2. If keys match exactly, update value in place
        const diff_opt = findCriticalBit(key, best_key);
        if (diff_opt == null) {
            _.nodes.items[best_idx].value = value;
            return;
        }
        const diff = diff_opt.?;

        // 3. Allocate new leaf and new internal branching node
        const new_leaf = try _.allocNode(CritbitNode<V>{
            is_leaf: true,
            key: key,
            value: value,
        });
        const new_internal = try _.allocNode(CritbitNode<V>{
            is_leaf: false,
            byte_index: diff.byte_index,
            other_bits: diff.other_bits,
            left: CB_NONE,
            right: CB_NONE,
        });

        // 4. Find insertion point along the path from root where critical bit orders
        let parent: usize = CB_NONE;
        let parent_dir: usize = 0;
        let cur = _.root;
        while (!_.nodes.items[cur].is_leaf) {
            const n = _.nodes.items[cur];
            if (n.byte_index > diff.byte_index) break;
            if (n.byte_index == diff.byte_index && n.other_bits > diff.other_bits) break;
            const dir = evalCritBitDirection(key, n.byte_index, n.other_bits);
            parent = cur;
            parent_dir = dir;
            cur = if (dir == 0) n.left else n.right;
        }

        // 5. Wire new_internal children: `new_leaf` goes to `diff.direction`, existing `cur` to opposite
        if (diff.direction == 0) {
            _.nodes.items[new_internal].left = new_leaf;
            _.nodes.items[new_internal].right = cur;
        } else {
            _.nodes.items[new_internal].left = cur;
            _.nodes.items[new_internal].right = new_leaf;
        }

        // 6. Attach `new_internal` into parent (or as new root)
        if (parent == CB_NONE) {
            _.root = new_internal;
        } else if (parent_dir == 0) {
            _.nodes.items[parent].left = new_internal;
        } else {
            _.nodes.items[parent].right = new_internal;
        }
        _.count += 1;
    }

    /// Delete `key` from the crit-bit tree. Returns true if key was found and removed.
    pub fn delete(*_, key: []const u8): bool {
        if (_.root == CB_NONE) return false;

        let grandparent: usize = CB_NONE;
        let grandparent_dir: usize = 0;
        let parent: usize = CB_NONE;
        let parent_dir: usize = 0;
        let cur = _.root;

        while (!_.nodes.items[cur].is_leaf) {
            const n = _.nodes.items[cur];
            const dir = evalCritBitDirection(key, n.byte_index, n.other_bits);
            grandparent = parent;
            grandparent_dir = parent_dir;
            parent = cur;
            parent_dir = dir;
            cur = if (dir == 0) n.left else n.right;
        }

        if (!strEq(_.nodes.items[cur].key, key)) return false;

        _.free_list.append(_.allocator, cur) catch {};
        _.count -= 1;

        if (parent == CB_NONE) {
            _.root = CB_NONE;
            return true;
        }

        const sibling = if (parent_dir == 0) _.nodes.items[parent].right else _.nodes.items[parent].left;
        _.free_list.append(_.allocator, parent) catch {};

        if (grandparent == CB_NONE) {
            _.root = sibling;
        } else if (grandparent_dir == 0) {
            _.nodes.items[grandparent].left = sibling;
        } else {
            _.nodes.items[grandparent].right = sibling;
        }
        return true;
    }

    /// Return the lexicographically smallest key, or null if empty.
    pub fn minKey(): ([]const u8)? {
        if (_.root == CB_NONE) return null;
        let cur = _.root;
        while (!_.nodes.items[cur].is_leaf) {
            cur = _.nodes.items[cur].left;
        }
        return _.nodes.items[cur].key;
    }

    /// Return the lexicographically largest key, or null if empty.
    pub fn maxKey(): ([]const u8)? {
        if (_.root == CB_NONE) return null;
        let cur = _.root;
        while (!_.nodes.items[cur].is_leaf) {
            cur = _.nodes.items[cur].right;
        }
        return _.nodes.items[cur].key;
    }

    /// Collect all leaves in subtree `node_idx` in lexicographical order.
    fn collectSubtree(
        allocator: std.mem.Allocator,
        node_idx: usize,
        out: *std.ArrayListUnmanaged(CritbitEntry<V>),
    )! {
        if (node_idx == CB_NONE) return;
        const n = _.nodes.items[node_idx];
        if (n.is_leaf) {
            try out.append(allocator, CritbitEntry<V>{
                key: n.key,
                value: n.value,
            });
            return;
        }
        try _.collectSubtree(allocator, n.left, out);
        try _.collectSubtree(allocator, n.right, out);
    }

    /// Return all `(key, value)` entries whose keys begin with `prefix`, sorted lexicographically.
    pub fn findPrefix(allocator: std.mem.Allocator, prefix: []const u8): ([]CritbitEntry<V>)! {
        let out: std.ArrayListUnmanaged(CritbitEntry<V>) = .empty;
        if (_.root == CB_NONE) return try out.toOwnedSlice(allocator);

        let top = _.root;
        let cur = _.root;
        while (!_.nodes.items[cur].is_leaf) {
            const n = _.nodes.items[cur];
            const dir = evalCritBitDirection(prefix, n.byte_index, n.other_bits);
            const nxt = if (dir == 0) n.left else n.right;
            if (n.byte_index < prefix.len) {
                top = nxt;
            }
            cur = nxt;
        }

        if (!hasPrefixBytes(_.nodes.items[cur].key, prefix)) {
            return try out.toOwnedSlice(allocator);
        }

        // Collect all leaves under `top` and double-check prefix match
        let raw = ManagedVec<CritbitEntry<V>>.init(allocator);
        try _.collectSubtree(allocator, top, *raw);
        let i: usize = 0;
        while (i < raw.items.len) : (i += 1) {
            if (hasPrefixBytes(raw.items[i].key, prefix)) {
                try out.append(allocator, raw.items[i]);
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Return all `(key, value)` entries sorted in ascending lexicographical order.
    pub fn entries(allocator: std.mem.Allocator): ([]CritbitEntry<V>)! {
        let out: std.ArrayListUnmanaged(CritbitEntry<V>) = .empty;
        if (_.root != CB_NONE) {
            try _.collectSubtree(allocator, _.root, *out);
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Return all keys sorted in ascending lexicographical order.
    pub fn keys(allocator: std.mem.Allocator): ([][]const u8)! {
        const all = try _.entries(allocator);
        defer { unsafe { allocator.free(all); } }
        let out = try unsafe { allocator.alloc([]const u8, all.len) };
        let i: usize = 0;
        while (i < all.len) : (i += 1) {
            out[i] = all[i].key;
        }
        return out;
    }

    /// Clear all entries retaining arena memory.
    pub fn clear(*_) {
        _.nodes.clearRetainingCapacity();
        _.free_list.clearRetainingCapacity();
        _.root = CB_NONE;
        _.count = 0;
    }
}

// ============================================================================
// 3. FixedCritbitTreeMap<V> (fixed-critbit-tree-map.js) — Bounded Pre-Allocated
// ============================================================================

/// Fixed-capacity pre-allocated Crit-bit Tree Map (zero allocations after `init`).
/// A crit-bit tree with `capacity` leaves needs at most `2 * capacity - 1` nodes.
pub struct FixedCritbitTreeMap<V> {
    nodes: []CritbitNode<V>,
    free_slots: []usize,
    free_top: usize = 0,
    allocated: usize = 0,
    root: usize = CB_NONE,
    capacity: usize,
    count: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Allocate a FixedCritbitTreeMap supporting up to `capacity` distinct keys.
    pub static fn init(allocator: std.mem.Allocator, capacity: usize): FixedCritbitTreeMap<V>! {
        const cap = if (capacity == 0) 1 else capacity;
        const max_nodes = cap * 2;
        let nodes = try unsafe { allocator.alloc(CritbitNode(V), max_nodes) };
        let free_slots = try unsafe { allocator.alloc(usize, max_nodes) };
        @memset(free_slots, 0);
        return FixedCritbitTreeMap<V>{
            nodes: nodes,
            free_slots: free_slots,
            free_top: 0,
            allocated: 0,
            root: CB_NONE,
            capacity: cap,
            count: 0,
            allocator: allocator,
        };
    }

    /// Free pre-allocated node buffers.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.nodes); }
        unsafe { _.allocator.free(_.free_slots); }
        _.nodes = [];
        _.free_slots = [];
        _.capacity = 0;
        _.count = 0;
        _.root = CB_NONE;
    }

    /// Number of stored keys.
    pub fn size(): usize {
        return _.count;
    }

    /// Maximum key capacity.
    pub fn maxCapacity(): usize {
        return _.capacity;
    }

    /// Returns true if empty.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    fn allocSlot(*_, node: CritbitNode<V>): usize? {
        if (_.free_top > 0) {
            _.free_top -= 1;
            const idx = _.free_slots[_.free_top];
            _.nodes[idx] = node;
            return idx;
        }
        if (_.allocated >= _.nodes.len) return null;
        const idx = _.allocated;
        _.allocated += 1;
        _.nodes[idx] = node;
        return idx;
    }

    fn findBestLeaf(key: []const u8): usize {
        let cur = _.root;
        while (cur != CB_NONE && !_.nodes[cur].is_leaf) {
            const n = _.nodes[cur];
            const dir = evalCritBitDirection(key, n.byte_index, n.other_bits);
            cur = if (dir == 0) n.left else n.right;
        }
        return cur;
    }

    /// Look up `key` in O(|key|).
    pub fn get(key: []const u8): V? {
        if (_.root == CB_NONE) return null;
        const leaf = _.findBestLeaf(key);
        if (leaf == CB_NONE) return null;
        if (strEq(_.nodes[leaf].key, key)) return _.nodes[leaf].value;
        return null;
    }

    /// Returns true if `key` exists.
    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    /// Insert or update `(key, value)`. Returns `error.Overflow` if full and inserting a new key.
    pub fn set(*_, key: []const u8, value: V)! {
        if (_.root == CB_NONE) {
            const slot = _.allocSlot(CritbitNode<V>{
                is_leaf: true,
                key: key,
                value: value,
            }) ?? return error.Overflow;
            _.root = slot;
            _.count = 1;
            return;
        }

        const best_idx = _.findBestLeaf(key);
        const best_key = _.nodes[best_idx].key;
        const diff_opt = findCriticalBit(key, best_key);
        if (diff_opt == null) {
            _.nodes[best_idx].value = value;
            return;
        }
        if (_.count >= _.capacity) return error.Overflow;
        const diff = diff_opt.?;

        const new_leaf = _.allocSlot(CritbitNode<V>{
            is_leaf: true,
            key: key,
            value: value,
        }) ?? return error.Overflow;
        const new_internal = _.allocSlot(CritbitNode<V>{
            is_leaf: false,
            byte_index: diff.byte_index,
            other_bits: diff.other_bits,
            left: CB_NONE,
            right: CB_NONE,
        }) ?? return error.Overflow;

        let parent: usize = CB_NONE;
        let parent_dir: usize = 0;
        let cur = _.root;
        while (!_.nodes[cur].is_leaf) {
            const n = _.nodes[cur];
            if (n.byte_index > diff.byte_index) break;
            if (n.byte_index == diff.byte_index && n.other_bits > diff.other_bits) break;
            const dir = evalCritBitDirection(key, n.byte_index, n.other_bits);
            parent = cur;
            parent_dir = dir;
            cur = if (dir == 0) n.left else n.right;
        }

        if (diff.direction == 0) {
            _.nodes[new_internal].left = new_leaf;
            _.nodes[new_internal].right = cur;
        } else {
            _.nodes[new_internal].left = cur;
            _.nodes[new_internal].right = new_leaf;
        }

        if (parent == CB_NONE) {
            _.root = new_internal;
        } else if (parent_dir == 0) {
            _.nodes[parent].left = new_internal;
        } else {
            _.nodes[parent].right = new_internal;
        }
        _.count += 1;
    }

    /// Delete `key` in O(|key|), recycling both leaf and internal node slots.
    pub fn delete(*_, key: []const u8): bool {
        if (_.root == CB_NONE) return false;
        let grandparent: usize = CB_NONE;
        let grandparent_dir: usize = 0;
        let parent: usize = CB_NONE;
        let parent_dir: usize = 0;
        let cur = _.root;

        while (!_.nodes[cur].is_leaf) {
            const n = _.nodes[cur];
            const dir = evalCritBitDirection(key, n.byte_index, n.other_bits);
            grandparent = parent;
            grandparent_dir = parent_dir;
            parent = cur;
            parent_dir = dir;
            cur = if (dir == 0) n.left else n.right;
        }
        if (!strEq(_.nodes[cur].key, key)) return false;

        _.free_slots[_.free_top] = cur;
        _.free_top += 1;
        _.count -= 1;

        if (parent == CB_NONE) {
            _.root = CB_NONE;
            return true;
        }

        const sibling = if (parent_dir == 0) _.nodes[parent].right else _.nodes[parent].left;
        _.free_slots[_.free_top] = parent;
        _.free_top += 1;

        if (grandparent == CB_NONE) {
            _.root = sibling;
        } else if (grandparent_dir == 0) {
            _.nodes[grandparent].left = sibling;
        } else {
            _.nodes[grandparent].right = sibling;
        }
        return true;
    }

    /// Clear all entries in O(1).
    pub fn clear(*_) {
        _.root = CB_NONE;
        _.count = 0;
        _.allocated = 0;
        _.free_top = 0;
    }
}
