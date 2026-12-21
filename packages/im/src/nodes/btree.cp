// packages/im/src/nodes/btree.cp
// Persistent B-Tree node implementation for `im::OrdMap` and `im::OrdSet`.
// Uses `Chunk` from `sized-chunks` and copy-on-write `RefBox` for O(1) structural sharing.
// Ported from `im/src/nodes/btree.rs`.
const std = @import("std");
import { Chunk, Ordering, SizeHint } from "sized-chunks";
import {
    ORD_CHUNK_SIZE,
    ORD_MEDIAN,
    ORD_MAX_CHILDREN,
    BTREE_MAX_DEPTH,
    ImError,
} from "../config.cp";
import { RefBox, KeyOps, KeyValue, KeyRange, SearchResult } from "../util.cp";

/// Outcome tag of inserting into a B-Tree node.
pub enum BTreeInsertStatus {
    /// Key was newly inserted without overflowing this node.
    Added,
    /// Existing key was updated; `replaced` holds the previous `KeyValue<K, V>`.
    Replaced,
    /// Node overflowed and split into `(left, median, right)`.
    Split,
}

/// Return value from `BTreeNode.insert`.
pub struct BTreeInsertResult<K, V> {
    pub status: BTreeInsertStatus,
    pub replaced: KeyValue<K, V>?,
    pub median: KeyValue<K, V>?,
    pub right: RefBox<BTreeNode<K, V> >?,
}

/// Outcome of splitting a B-Tree at a pivot key.
pub struct BTreeSplitResult<K, V> {
    pub left: RefBox<BTreeNode<K, V> >?,
    pub left_len: usize,
    pub middle: KeyValue<K, V>?,
    pub right: RefBox<BTreeNode<K, V> >?,
    pub right_len: usize,
}

/// Persistent B-Tree node with branching factor `ORD_CHUNK_SIZE` (64) and
/// median split point `ORD_MEDIAN` (32).
///
/// Invariants:
/// - `keys` holds up to `ORD_CHUNK_SIZE` sorted `KeyValue<K, V>` entries.
/// - For leaf nodes, `children.len() == 0`.
/// - For internal nodes, `children.len() == keys.len() + 1`, and for every `i`,
///   all keys in `children[i]` are `< keys[i]` and all keys in `children[i + 1]` are `> keys[i]`.
/// - Copy-on-write via `RefBox<BTreeNode<K, V> >` guarantees O(1) persistent clones.
///
/// Mirrors `im::nodes::btree::Node<A>`.
pub struct BTreeNode<K, V> {
    pub keys: Chunk<KeyValue<K, V> >,
    pub children: Chunk<RefBox<BTreeNode<K, V> > >,

    /// Construct a new empty leaf `BTreeNode<K, V>`.
    pub static fn empty(): !BTreeNode<K, V> {
        const k = Chunk<KeyValue<K, V> >.withCapacity(ORD_CHUNK_SIZE) catch return ImError.CapacityExceeded;
        const c = Chunk<RefBox<BTreeNode<K, V> > >.withCapacity(ORD_MAX_CHILDREN) catch return ImError.CapacityExceeded;
        return BTreeNode<K, V> {
            keys: k,
            children: c,
        };
    }

    /// Allocate a new empty leaf `RefBox<BTreeNode<K, V> >`.
    pub static fn newEmpty(allocator: std.mem.Allocator): !RefBox<BTreeNode<K, V> > {
        const node = try BTreeNode<K, V>.empty();
        return RefBox<BTreeNode<K, V> >.new(allocator, node);
    }

    /// Allocate a new leaf node containing a single `KeyValue<K, V>`.
    pub static fn newUnit(allocator: std.mem.Allocator, kv: KeyValue<K, V>): !RefBox<BTreeNode<K, V> > {
        let node = try BTreeNode<K, V>.empty();
        node.keys.pushBack(kv) catch return ImError.CapacityExceeded;
        return RefBox<BTreeNode<K, V> >.new(allocator, node);
    }

    /// Allocate an internal parent node holding a single `median` separator and two children.
    pub static fn newFromSplit(
        allocator: std.mem.Allocator,
        left: RefBox<BTreeNode<K, V> >,
        median: KeyValue<K, V>,
        right: RefBox<BTreeNode<K, V> >,
    ): !RefBox<BTreeNode<K, V> > {
        let node = try BTreeNode<K, V>.empty();
        node.keys.pushBack(median) catch return ImError.CapacityExceeded;
        node.children.pushBack(left) catch return ImError.CapacityExceeded;
        node.children.pushBack(right) catch return ImError.CapacityExceeded;
        return RefBox<BTreeNode<K, V> >.new(allocator, node);
    }

    /// Shallow-clone this B-Tree node, incrementing refcounts of all direct child handles.
    pub fn cloneShallow(): !BTreeNode<K, V> {
        let out = try BTreeNode<K, V>.empty();
        const ksl = _.keys.asSlice();
        let i: usize = 0;
        while (i < ksl.len) {
            out.keys.pushBack(ksl[i]) catch return ImError.CapacityExceeded;
            i += 1;
        }
        const csl = _.children.asSlice();
        let j: usize = 0;
        while (j < csl.len) {
            out.children.pushBack(csl[j].cloneRef()) catch return ImError.CapacityExceeded;
            j += 1;
        }
        return out;
    }

    /// Copy-on-write helper for a `RefBox<BTreeNode<K, V> >`.
    pub static fn makeNodeMut(node_ref: *RefBox<BTreeNode<K, V> >, allocator: std.mem.Allocator): !*BTreeNode<K, V> {
        if (node_ref.refCount() > 1) {
            const cloned = try node_ref.get().cloneShallow();
            const fresh = try RefBox<BTreeNode<K, V> >.new(allocator, cloned);
            BTreeNode<K, V>.releaseNode(node_ref, allocator);
            node_ref.* = fresh;
        }
        return &node_ref.inner.value;
    }

    /// Recursively release this B-Tree node when its strong refcount reaches 0.
    pub static fn releaseNode(node_ref: *RefBox<BTreeNode<K, V> >, allocator: std.mem.Allocator) {
        if (node_ref.refCount() > 1) {
            node_ref.inner.strong -= 1;
            return;
        }
        const node = &node_ref.inner.value;
        let csl = node.children.asMutSlice();
        let i: usize = 0;
        while (i < csl.len) {
            BTreeNode<K, V>.releaseNode(&csl[i], allocator);
            i += 1;
        }
        unsafe { allocator.destroy(node_ref.inner); }
    }

    /// Return true if this node is a leaf (has no children).
    pub fn isLeaf(): bool {
        return _.children.isEmpty();
    }

    /// Return true if this node has space for at least one more key.
    pub fn hasRoom(): bool {
        return _.keys.len() < ORD_CHUNK_SIZE;
    }

    /// Return true if this node has fewer than `ORD_MEDIAN - 1` keys (underfull).
    pub fn tooSmall(): bool {
        return _.keys.len() < (ORD_MEDIAN - 1);
    }

    /// Return true if this node has strictly more than `ORD_MEDIAN - 1` keys (can lend one).
    pub fn canLend(): bool {
        return _.keys.len() > (ORD_MEDIAN - 1);
    }

    /// Binary search `_.keys` for `key` using `KeyOps<K>.cmp`.
    pub fn searchKey(key: K): SearchResult {
        const sl = _.keys.asSlice();
        let lo: usize = 0;
        let hi: usize = sl.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            switch (KeyOps<K>.cmp(sl[mid].key, key)) {
                .Less => lo = mid + 1,
                .Greater => hi = mid,
                .Equal => return SearchResult.ok(mid),
            }
        }
        return SearchResult.err(lo);
    }

    /// Return the minimum (leftmost) entry in the subtree rooted at `root`.
    pub static fn minAt(root: *const BTreeNode<K, V>): (*const KeyValue<K, V>)? {
        let cur = root;
        while (!cur.isLeaf()) {
            cur = cur.children.asSlice()[0].get();
        }
        const sl = cur.keys.asSlice();
        if (sl.len == 0) return null;
        return &sl[0];
    }

    /// Return the maximum (rightmost) entry in the subtree rooted at `root`.
    pub static fn maxAt(root: *const BTreeNode<K, V>): (*const KeyValue<K, V>)? {
        let cur = root;
        while (!cur.isLeaf()) {
            const csl = cur.children.asSlice();
            cur = csl[csl.len - 1].get();
        }
        const sl = cur.keys.asSlice();
        if (sl.len == 0) return null;
        return &sl[sl.len - 1];
    }

    /// Return a mutable pointer to the minimum entry in the subtree (copy-on-write).
    pub static fn minMutAt(
        node_ref: *RefBox<BTreeNode<K, V> >,
        allocator: std.mem.Allocator,
    ): !(*KeyValue<K, V>)? {
        let cur_ref = node_ref;
        while (!cur_ref.get().isLeaf()) {
            const node = try BTreeNode<K, V>.makeNodeMut(cur_ref, allocator);
            let csl = node.children.asMutSlice();
            cur_ref = &csl[0];
        }
        const leaf = try BTreeNode<K, V>.makeNodeMut(cur_ref, allocator);
        let ksl = leaf.keys.asMutSlice();
        if (ksl.len == 0) return null;
        return &ksl[0];
    }

    /// Return a mutable pointer to the maximum entry in the subtree (copy-on-write).
    pub static fn maxMutAt(
        node_ref: *RefBox<BTreeNode<K, V> >,
        allocator: std.mem.Allocator,
    ): !(*KeyValue<K, V>)? {
        let cur_ref = node_ref;
        while (!cur_ref.get().isLeaf()) {
            const node = try BTreeNode<K, V>.makeNodeMut(cur_ref, allocator);
            let csl = node.children.asMutSlice();
            cur_ref = &csl[csl.len - 1];
        }
        const leaf = try BTreeNode<K, V>.makeNodeMut(cur_ref, allocator);
        let ksl = leaf.keys.asMutSlice();
        if (ksl.len == 0) return null;
        return &ksl[ksl.len - 1];
    }

    /// Look up `key` in the subtree rooted at `root` (read-only).
    pub static fn lookupAt(root: *const BTreeNode<K, V>, key: K): (*const KeyValue<K, V>)? {
        let cur = root;
        while (true) {
            const res = cur.searchKey(key);
            if (res.found) {
                const sl = cur.keys.asSlice();
                return &sl[res.index];
            }
            if (cur.isLeaf()) return null;
            cur = cur.children.asSlice()[res.index].get();
        }
    }

    /// Look up `key` with copy-on-write mutable access.
    pub static fn lookupMutAt(
        node_ref: *RefBox<BTreeNode<K, V> >,
        allocator: std.mem.Allocator,
        key: K,
    ): !(*KeyValue<K, V>)? {
        if (BTreeNode<K, V>.lookupAt(node_ref.get(), key) == null) return null;
        let cur_ref = node_ref;
        while (true) {
            const node = try BTreeNode<K, V>.makeNodeMut(cur_ref, allocator);
            const res = node.searchKey(key);
            if (res.found) {
                let ksl = node.keys.asMutSlice();
                return &ksl[res.index];
            }
            if (node.isLeaf()) return null;
            let csl = node.children.asMutSlice();
            cur_ref = &csl[res.index];
        }
    }

    /// Look up the entry with the greatest key `<= key` (`OrdMap::get_prev`).
    pub static fn lookupPrevAt(root: *const BTreeNode<K, V>, key: K): (*const KeyValue<K, V>)? {
        let cur = root;
        let best: (*const KeyValue<K, V>)? = null;
        while (true) {
            const res = cur.searchKey(key);
            const ksl = cur.keys.asSlice();
            if (res.found) {
                return &ksl[res.index];
            }
            if (res.index > 0) {
                best = &ksl[res.index - 1];
            }
            if (cur.isLeaf()) return best;
            cur = cur.children.asSlice()[res.index].get();
        }
    }

    /// Look up the entry with the smallest key `>= key` (`OrdMap::get_next`).
    pub static fn lookupNextAt(root: *const BTreeNode<K, V>, key: K): (*const KeyValue<K, V>)? {
        let cur = root;
        let best: (*const KeyValue<K, V>)? = null;
        while (true) {
            const res = cur.searchKey(key);
            const ksl = cur.keys.asSlice();
            if (res.found) {
                return &ksl[res.index];
            }
            if (res.index < ksl.len) {
                best = &ksl[res.index];
            }
            if (cur.isLeaf()) return best;
            cur = cur.children.asSlice()[res.index].get();
        }
    }

    /// Insert `kv` into a leaf or internal node, splitting into `(left, median, right)` if full.
    pub static fn insertAt(
        node_ref: *RefBox<BTreeNode<K, V> >,
        allocator: std.mem.Allocator,
        kv: KeyValue<K, V>,
    ): !BTreeInsertResult<K, V> {
        const node = try BTreeNode<K, V>.makeNodeMut(node_ref, allocator);
        const res = node.searchKey(kv.key);

        if (res.found) {
            let ksl = node.keys.asMutSlice();
            const prev = ksl[res.index];
            ksl[res.index] = kv;
            return BTreeInsertResult<K, V> {
                status: BTreeInsertStatus.Replaced,
                replaced: prev,
                median: null,
                right: null,
            };
        }

        if (node.isLeaf()) {
            if (node.hasRoom()) {
                node.keys.insert(res.index, kv) catch return ImError.CapacityExceeded;
                return BTreeInsertResult<K, V> {
                    status: BTreeInsertStatus.Added,
                    replaced: null,
                    median: null,
                    right: null,
                };
            }
            // Leaf is full (ORD_CHUNK_SIZE keys): split around ORD_MEDIAN
            return BTreeNode<K, V>.splitFullLeaf(node, allocator, res.index, kv);
        }

        // Internal node: recurse into child `res.index`
        let csl = node.children.asMutSlice();
        const child_res = try BTreeNode<K, V>.insertAt(&csl[res.index], allocator, kv);
        if (child_res.status != BTreeInsertStatus.Split) {
            return child_res;
        }

        const promoted_median = child_res.median ?? return ImError.InvalidTreeState;
        const new_right_child = child_res.right ?? return ImError.InvalidTreeState;

        if (node.hasRoom()) {
            node.keys.insert(res.index, promoted_median) catch return ImError.CapacityExceeded;
            node.children.insert(res.index + 1, new_right_child) catch return ImError.CapacityExceeded;
            return BTreeInsertResult<K, V> {
                status: BTreeInsertStatus.Added,
                replaced: null,
                median: null,
                right: null,
            };
        }

        return BTreeNode<K, V>.splitFullInternal(node, allocator, res.index, promoted_median, new_right_child);
    }

    /// Split a full leaf node (`ORD_CHUNK_SIZE` keys) when inserting `kv` at `insert_idx`.
    static fn splitFullLeaf(
        node: *BTreeNode<K, V>,
        allocator: std.mem.Allocator,
        insert_idx: usize,
        kv: KeyValue<K, V>,
    ): !BTreeInsertResult<K, V> {
        // Split existing 64 keys at ORD_MEDIAN (32) -> left has 32, right has 32
        let right_keys = node.keys.splitOff(ORD_MEDIAN) catch return ImError.IndexOutOfBounds;
        let median: KeyValue<K, V> = undefined;

        if (insert_idx < ORD_MEDIAN) {
            node.keys.insert(insert_idx, kv) catch return ImError.CapacityExceeded;
            median = node.keys.popBack() ?? return ImError.InvalidTreeState;
        } else if (insert_idx == ORD_MEDIAN) {
            median = kv;
        } else {
            right_keys.insert(insert_idx - ORD_MEDIAN, kv) catch return ImError.CapacityExceeded;
            median = right_keys.popFront() ?? return ImError.InvalidTreeState;
        }

        const empty_ch = Chunk<RefBox<BTreeNode<K, V> > >.withCapacity(ORD_MAX_CHILDREN) catch return ImError.CapacityExceeded;
        const right_node = try RefBox<BTreeNode<K, V> >.new(allocator, BTreeNode<K, V> {
            keys: right_keys,
            children: empty_ch,
        });

        return BTreeInsertResult<K, V> {
            status: BTreeInsertStatus.Split,
            replaced: null,
            median: median,
            right: right_node,
        };
    }

    /// Split a full internal node (`ORD_CHUNK_SIZE` keys, `ORD_MAX_CHILDREN` children)
    /// when inserting `(promoted_key, promoted_right_child)` at `insert_idx`.
    static fn splitFullInternal(
        node: *BTreeNode<K, V>,
        allocator: std.mem.Allocator,
        insert_idx: usize,
        promoted_key: KeyValue<K, V>,
        promoted_right_child: RefBox<BTreeNode<K, V> >,
    ): !BTreeInsertResult<K, V> {
        let right_keys = node.keys.splitOff(ORD_MEDIAN) catch return ImError.IndexOutOfBounds;
        let right_children = node.children.splitOff(ORD_MEDIAN + 1) catch return ImError.IndexOutOfBounds;
        let median: KeyValue<K, V> = undefined;

        if (insert_idx < ORD_MEDIAN) {
            node.keys.insert(insert_idx, promoted_key) catch return ImError.CapacityExceeded;
            node.children.insert(insert_idx + 1, promoted_right_child) catch return ImError.CapacityExceeded;
            median = node.keys.popBack() ?? return ImError.InvalidTreeState;
            const moved_child = node.children.popBack() ?? return ImError.InvalidTreeState;
            right_children.pushFront(moved_child) catch return ImError.CapacityExceeded;
        } else if (insert_idx == ORD_MEDIAN) {
            median = promoted_key;
            right_children.pushFront(promoted_right_child) catch return ImError.CapacityExceeded;
        } else {
            right_keys.insert(insert_idx - ORD_MEDIAN, promoted_key) catch return ImError.CapacityExceeded;
            right_children.insert(insert_idx - ORD_MEDIAN, promoted_right_child) catch return ImError.CapacityExceeded;
            median = right_keys.popFront() ?? return ImError.InvalidTreeState;
        }

        const right_node = try RefBox<BTreeNode<K, V> >.new(allocator, BTreeNode<K, V> {
            keys: right_keys,
            children: right_children,
        });

        return BTreeInsertResult<K, V> {
            status: BTreeInsertStatus.Split,
            replaced: null,
            median: median,
            right: right_node,
        };
    }

    /// Insert `kv` at the root of a B-Tree, creating a new root level on split.
    /// Returns the replaced `KeyValue<K, V>` if the key already existed, or `null` if newly added.
    pub static fn insertRoot(
        root_ref: *RefBox<BTreeNode<K, V> >,
        allocator: std.mem.Allocator,
        kv: KeyValue<K, V>,
    ): !KeyValue<K, V>? {
        const res = try BTreeNode<K, V>.insertAt(root_ref, allocator, kv);
        switch (res.status) {
            .Added => return null,
            .Replaced => return res.replaced,
            .Split => {
                const median = res.median ?? return ImError.InvalidTreeState;
                const right = res.right ?? return ImError.InvalidTreeState;
                const old_left = root_ref.*;
                const new_root = try BTreeNode<K, V>.newFromSplit(allocator, old_left, median, right);
                root_ref.* = new_root;
                return null;
            },
        }
    }

    /// Rebalance child at `child_idx` inside `parent` if it has become underfull (`tooSmall`).
    static fn rebalanceChild(
        parent: *BTreeNode<K, V>,
        allocator: std.mem.Allocator,
        child_idx: usize,
    ): !void {
        if (!parent.children.asSlice()[child_idx].get().tooSmall()) return;

        // Try borrowing from left sibling
        if (child_idx > 0 && parent.children.asSlice()[child_idx - 1].get().canLend()) {
            let csl = parent.children.asMutSlice();
            const left_sib = try BTreeNode<K, V>.makeNodeMut(&csl[child_idx - 1], allocator);
            const cur_child = try BTreeNode<K, V>.makeNodeMut(&csl[child_idx], allocator);
            let pk = parent.keys.asMutSlice();

            const borrowed_key = left_sib.keys.popBack() ?? return ImError.InvalidTreeState;
            const sep_key = pk[child_idx - 1];
            pk[child_idx - 1] = borrowed_key;
            cur_child.keys.pushFront(sep_key) catch return ImError.CapacityExceeded;

            if (!left_sib.isLeaf()) {
                const borrowed_ch = left_sib.children.popBack() ?? return ImError.InvalidTreeState;
                cur_child.children.pushFront(borrowed_ch) catch return ImError.CapacityExceeded;
            }
            return;
        }

        // Try borrowing from right sibling
        if (child_idx + 1 < parent.children.len() && parent.children.asSlice()[child_idx + 1].get().canLend()) {
            let csl = parent.children.asMutSlice();
            const right_sib = try BTreeNode<K, V>.makeNodeMut(&csl[child_idx + 1], allocator);
            const cur_child = try BTreeNode<K, V>.makeNodeMut(&csl[child_idx], allocator);
            let pk = parent.keys.asMutSlice();

            const borrowed_key = right_sib.keys.popFront() ?? return ImError.InvalidTreeState;
            const sep_key = pk[child_idx];
            pk[child_idx] = borrowed_key;
            cur_child.keys.pushBack(sep_key) catch return ImError.CapacityExceeded;

            if (!right_sib.isLeaf()) {
                const borrowed_ch = right_sib.children.popFront() ?? return ImError.InvalidTreeState;
                cur_child.children.pushBack(borrowed_ch) catch return ImError.CapacityExceeded;
            }
            return;
        }

        // Neither sibling can lend: merge with left sibling (if available) or right sibling
        const merge_left_idx: usize = if (child_idx > 0) (child_idx - 1) else child_idx;
        const sep_key = parent.keys.remove(merge_left_idx) catch return ImError.InvalidTreeState;
        let right_ref = parent.children.remove(merge_left_idx + 1) catch return ImError.InvalidTreeState;

        let csl = parent.children.asMutSlice();
        const left_node = try BTreeNode<K, V>.makeNodeMut(&csl[merge_left_idx], allocator);
        const right_node = right_ref.get();

        left_node.keys.pushBack(sep_key) catch return ImError.CapacityExceeded;
        const rk = right_node.keys.asSlice();
        let i: usize = 0;
        while (i < rk.len) {
            left_node.keys.pushBack(rk[i]) catch return ImError.CapacityExceeded;
            i += 1;
        }
        const rc = right_node.children.asSlice();
        let j: usize = 0;
        while (j < rc.len) {
            left_node.children.pushBack(rc[j].cloneRef()) catch return ImError.CapacityExceeded;
            j += 1;
        }
        BTreeNode<K, V>.releaseNode(&right_ref, allocator);
    }

    /// Remove and return the minimum entry from the subtree rooted at `node_ref`.
    pub static fn removeMinAt(
        node_ref: *RefBox<BTreeNode<K, V> >,
        allocator: std.mem.Allocator,
    ): !KeyValue<K, V>? {
        const node = try BTreeNode<K, V>.makeNodeMut(node_ref, allocator);
        if (node.isLeaf()) {
            return node.keys.popFront();
        }
        let csl = node.children.asMutSlice();
        const removed = try BTreeNode<K, V>.removeMinAt(&csl[0], allocator);
        if (removed != null) {
            try BTreeNode<K, V>.rebalanceChild(node, allocator, 0);
        }
        return removed;
    }

    /// Remove and return the maximum entry from the subtree rooted at `node_ref`.
    pub static fn removeMaxAt(
        node_ref: *RefBox<BTreeNode<K, V> >,
        allocator: std.mem.Allocator,
    ): !KeyValue<K, V>? {
        const node = try BTreeNode<K, V>.makeNodeMut(node_ref, allocator);
        if (node.isLeaf()) {
            return node.keys.popBack();
        }
        const last_idx = node.children.len() - 1;
        let csl = node.children.asMutSlice();
        const removed = try BTreeNode<K, V>.removeMaxAt(&csl[last_idx], allocator);
        if (removed != null) {
            try BTreeNode<K, V>.rebalanceChild(node, allocator, last_idx);
        }
        return removed;
    }

    /// Remove `key` from the subtree rooted at `node_ref` with copy-on-write rebalancing.
    pub static fn removeAt(
        node_ref: *RefBox<BTreeNode<K, V> >,
        allocator: std.mem.Allocator,
        key: K,
    ): !KeyValue<K, V>? {
        // Avoid copy-on-write cloning if key is absent
        if (BTreeNode<K, V>.lookupAt(node_ref.get(), key) == null) return null;

        const node = try BTreeNode<K, V>.makeNodeMut(node_ref, allocator);
        const res = node.searchKey(key);

        if (node.isLeaf()) {
            if (!res.found) return null;
            return node.keys.remove(res.index) catch return ImError.InvalidTreeState;
        }

        if (res.found) {
            // Internal key match: replace with in-order predecessor from left child
            let csl = node.children.asMutSlice();
            const pred = (try BTreeNode<K, V>.removeMaxAt(&csl[res.index], allocator)) ?? return ImError.InvalidTreeState;
            let ksl = node.keys.asMutSlice();
            const removed = ksl[res.index];
            ksl[res.index] = pred;
            try BTreeNode<K, V>.rebalanceChild(node, allocator, res.index);
            return removed;
        }

        let csl = node.children.asMutSlice();
        const removed = try BTreeNode<K, V>.removeAt(&csl[res.index], allocator, key);
        if (removed != null) {
            try BTreeNode<K, V>.rebalanceChild(node, allocator, res.index);
        }
        return removed;
    }

    /// Collapse an empty internal root that has a single remaining child.
    pub static fn collapseRoot(root_ref: *RefBox<BTreeNode<K, V> >, allocator: std.mem.Allocator) {
        while (!root_ref.get().isLeaf() && root_ref.get().keys.isEmpty() && root_ref.get().children.len() == 1) {
            const only_child = root_ref.get().children.asSlice()[0].cloneRef();
            BTreeNode<K, V>.releaseNode(root_ref, allocator);
            root_ref.* = only_child;
        }
    }

    /// Remove `key` from the root of a B-Tree, collapsing the root if its height shrinks.
    pub static fn removeRoot(
        root_ref: *RefBox<BTreeNode<K, V> >,
        allocator: std.mem.Allocator,
        key: K,
    ): !KeyValue<K, V>? {
        const removed = try BTreeNode<K, V>.removeAt(root_ref, allocator, key);
        if (removed != null) {
            BTreeNode<K, V>.collapseRoot(root_ref, allocator);
        }
        return removed;
    }

    /// Remove and return the minimum entry from the root, collapsing root height if needed.
    pub static fn removeMinRoot(
        root_ref: *RefBox<BTreeNode<K, V> >,
        allocator: std.mem.Allocator,
    ): !KeyValue<K, V>? {
        const removed = try BTreeNode<K, V>.removeMinAt(root_ref, allocator);
        if (removed != null) {
            BTreeNode<K, V>.collapseRoot(root_ref, allocator);
        }
        return removed;
    }

    /// Remove and return the maximum entry from the root, collapsing root height if needed.
    pub static fn removeMaxRoot(
        root_ref: *RefBox<BTreeNode<K, V> >,
        allocator: std.mem.Allocator,
    ): !KeyValue<K, V>? {
        const removed = try BTreeNode<K, V>.removeMaxAt(root_ref, allocator);
        if (removed != null) {
            BTreeNode<K, V>.collapseRoot(root_ref, allocator);
        }
        return removed;
    }
}

/// Stack frame used by `BTreeIter` for non-recursive double-ended in-order traversal.
pub struct BTreeIterFrame<K, V> {
    pub node: *const BTreeNode<K, V>,
    pub index: usize,
}

/// Double-ended in-order iterator over all entries in a persistent B-Tree.
/// Mirrors `im::nodes::btree::Iter<A>`.
pub struct BTreeIter<K, V> {
    pub fwd_stack: [BTREE_MAX_DEPTH]BTreeIterFrame<K, V>,
    pub fwd_depth: usize,
    pub bwd_stack: [BTREE_MAX_DEPTH]BTreeIterFrame<K, V>,
    pub bwd_depth: usize,
    pub remaining: usize,

    /// Construct an empty `BTreeIter`.
    pub static fn empty(): BTreeIter<K, V> {
        return BTreeIter<K, V> {
            fwd_stack: undefined,
            fwd_depth: 0,
            bwd_stack: undefined,
            bwd_depth: 0,
            remaining: 0,
        };
    }

    /// Construct a double-ended `BTreeIter` starting at `root` with `count` total entries.
    pub static fn new(root: *const BTreeNode<K, V>, count: usize): BTreeIter<K, V> {
        let it = BTreeIter<K, V>.empty();
        if (count == 0 || root.keys.isEmpty()) return it;
        it.remaining = count;
        it.pushLeftSpine(root);
        it.pushRightSpine(root);
        return it;
    }

    fn pushLeftSpine(*_, start_node: *const BTreeNode<K, V>) {
        let cur = start_node;
        while (_.fwd_depth < BTREE_MAX_DEPTH) {
            _.fwd_stack[_.fwd_depth] = BTreeIterFrame<K, V> {
                node: cur,
                index: 0,
            };
            _.fwd_depth += 1;
            if (cur.isLeaf()) break;
            cur = cur.children.asSlice()[0].get();
        }
    }

    fn pushRightSpine(*_, start_node: *const BTreeNode<K, V>) {
        let cur = start_node;
        while (_.bwd_depth < BTREE_MAX_DEPTH) {
            _.bwd_stack[_.bwd_depth] = BTreeIterFrame<K, V> {
                node: cur,
                index: cur.keys.len(),
            };
            _.bwd_depth += 1;
            if (cur.isLeaf()) break;
            const csl = cur.children.asSlice();
            cur = csl[csl.len - 1].get();
        }
    }

    /// Advance forward and return the next smallest `KeyValue<K, V>` pointer.
    pub fn next(*_): (*const KeyValue<K, V>)? {
        if (_.remaining == 0) return null;
        while (_.fwd_depth > 0) {
            let top = &_.fwd_stack[_.fwd_depth - 1];
            const ksl = top.node.keys.asSlice();
            if (top.index < ksl.len) {
                const idx = top.index;
                top.index += 1;
                const item_ptr = &ksl[idx];
                if (!top.node.isLeaf()) {
                    const next_child = top.node.children.asSlice()[idx + 1].get();
                    _.pushLeftSpine(next_child);
                }
                _.remaining -= 1;
                return item_ptr;
            }
            _.fwd_depth -= 1;
        }
        return null;
    }

    /// Advance backward and return the next largest `KeyValue<K, V>` pointer.
    pub fn nextBack(*_): (*const KeyValue<K, V>)? {
        if (_.remaining == 0) return null;
        while (_.bwd_depth > 0) {
            let top = &_.bwd_stack[_.bwd_depth - 1];
            if (top.index > 0) {
                top.index -= 1;
                const idx = top.index;
                const ksl = top.node.keys.asSlice();
                const item_ptr = &ksl[idx];
                if (!top.node.isLeaf()) {
                    const prev_child = top.node.children.asSlice()[idx].get();
                    _.pushRightSpine(prev_child);
                }
                _.remaining -= 1;
                return item_ptr;
            }
            _.bwd_depth -= 1;
        }
        return null;
    }

    /// Return the remaining number of entries.
    pub fn len(): usize {
        return _.remaining;
    }

    /// Return exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.remaining);
    }
}

/// Range-bounded in-order iterator over a persistent B-Tree for `OrdMap.range` and `OrdSet.range`.
/// Mirrors `im::nodes::btree::RangedIter<A>`.
pub struct BTreeRangedIter<K, V> {
    pub inner: BTreeIter<K, V>,
    pub range: KeyRange<K>,
    pub done: bool,

    /// Construct a range iterator over `root` filtered by `range`.
    pub static fn new(root: *const BTreeNode<K, V>, total_count: usize, range: KeyRange<K>): BTreeRangedIter<K, V> {
        let inner = BTreeIter<K, V>.new(root, total_count);
        return BTreeRangedIter<K, V> {
            inner: inner,
            range: range,
            done: total_count == 0,
        };
    }

    /// Advance forward, yielding only entries whose keys fall inside `_.range`.
    pub fn next(*_): (*const KeyValue<K, V>)? {
        if (_.done) return null;
        while (entry := _.inner.next()) {
            if (!_.range.matchesEnd(entry.key, KeyOps<K>.cmp)) {
                _.done = true;
                return null;
            }
            if (_.range.matchesStart(entry.key, KeyOps<K>.cmp)) {
                return entry;
            }
        }
        _.done = true;
        return null;
    }

    /// Advance backward, yielding only entries whose keys fall inside `_.range`.
    pub fn nextBack(*_): (*const KeyValue<K, V>)? {
        if (_.done) return null;
        while (entry := _.inner.nextBack()) {
            if (!_.range.matchesStart(entry.key, KeyOps<K>.cmp)) {
                _.done = true;
                return null;
            }
            if (_.range.matchesEnd(entry.key, KeyOps<K>.cmp)) {
                return entry;
            }
        }
        _.done = true;
        return null;
    }
}
