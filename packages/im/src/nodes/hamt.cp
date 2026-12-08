// packages/im/src/nodes/hamt.cp
// Hash Array Mapped Trie (HAMT) persistent node implementation for `im::HashMap` and `im::HashSet`.
// Uses `Bitmap` from `bitmaps` and `SparseChunk` from `sized-chunks` with `RefBox` structural sharing.
// Ported from `im/src/nodes/hamt.rs`.
const std = @import("std");
import { Bitmap } from "bitmaps";
import { SparseChunk, SizeHint } from "sized-chunks";
import {
    HASH_LEVEL_SIZE,
    HASH_BUCKET_SIZE,
    HASH_LEVEL_MASK,
    HASH_BITS,
    HASH_MAX_DEPTH,
    ImError,
    hamtMask,
} from "../config.cp";
import { RefBox, KeyOps, KeyValue } from "../util.cp";

/// Extract the 5-bit slot index at bit offset `shift` from a 64-bit hash.
/// Mirrors `im::nodes::hamt::mask`.
pub fn maskHash(hash: u64, shift: usize): usize {
    return hamtMask(hash, shift);
}

/// Tag classifying a HAMT slot entry.
pub enum HamtEntryKind {
    Value,
    Collision,
    Node,
}

/// Collision bucket storing multiple entries that share an identical 64-bit hash.
/// Mirrors `im::nodes::hamt::CollisionNode<A>`.
pub struct CollisionNode<K, V> {
    pub hash: u64,
    pub entries: std.ArrayListUnmanaged(KeyValue<K, V>),

    /// Construct a new collision bucket containing two entries with the same `hash`.
    pub static fn pair(
        allocator: std.mem.Allocator,
        hash: u64,
        first: KeyValue<K, V>,
        second: KeyValue<K, V>,
    ): !CollisionNode<K, V> {
        let list: std.ArrayListUnmanaged(KeyValue<K, V>) = .empty;
        list.append(allocator, first) catch return ImError.OutOfMemory;
        list.append(allocator, second) catch {
            list.deinit(allocator);
            return ImError.OutOfMemory;
        };
        return CollisionNode<K, V> {
            hash: hash,
            entries: list,
        };
    }

    /// Deep-clone this collision bucket into a new allocation.
    pub fn cloneWith(allocator: std.mem.Allocator): !CollisionNode<K, V> {
        let list: std.ArrayListUnmanaged(KeyValue<K, V>) = .empty;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            list.append(allocator, _.entries.items[i]) catch {
                list.deinit(allocator);
                return ImError.OutOfMemory;
            };
            i += 1;
        }
        return CollisionNode<K, V> {
            hash: _.hash,
            entries: list,
        };
    }

    /// Free the backing list of this collision bucket.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    /// Return the number of entries in this collision bucket.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Look up `key` inside this collision bucket (read-only).
    pub fn get(key: K): (*const KeyValue<K, V>)? {
        const items = _.entries.items;
        let i: usize = 0;
        while (i < items.len) {
            if (KeyOps<K>.eql(items[i].key, key)) {
                return &items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Look up `key` inside this collision bucket (mutable).
    pub fn getMut(*_, key: K): (*KeyValue<K, V>)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (KeyOps<K>.eql(_.entries.items[i].key, key)) {
                return &_.entries.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Insert or replace an entry in this collision bucket.
    /// Returns the replaced entry if the key already existed.
    pub fn insert(*_, allocator: std.mem.Allocator, kv: KeyValue<K, V>): !KeyValue<K, V>? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (KeyOps<K>.eql(_.entries.items[i].key, kv.key)) {
                const prev = _.entries.items[i];
                _.entries.items[i] = kv;
                return prev;
            }
            i += 1;
        }
        _.entries.append(allocator, kv) catch return ImError.OutOfMemory;
        return null;
    }

    /// Remove `key` from this collision bucket, returning the removed entry if found.
    pub fn remove(*_, key: K): KeyValue<K, V>? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (KeyOps<K>.eql(_.entries.items[i].key, key)) {
                return _.entries.orderedRemove(i);
            }
            i += 1;
        }
        return null;
    }

    /// Pop the last entry from this collision bucket.
    pub fn pop(*_): KeyValue<K, V>? {
        return _.entries.pop();
    }
}

/// Entry stored in a `HamtNode` sparse slot: a single leaf value, a hash collision
/// bucket, or a child sub-node.
/// Mirrors `im::nodes::hamt::Entry<A>`.
pub struct HamtEntry<K, V> {
    pub kind: HamtEntryKind,
    pub hash: u64,
    pub kv: KeyValue<K, V>?,
    pub collision: RefBox<CollisionNode<K, V> >?,
    pub child: RefBox<HamtNode<K, V> >?,

    /// Construct a leaf value entry.
    pub static fn fromValue(hash: u64, kv: KeyValue<K, V>): HamtEntry<K, V> {
        return HamtEntry<K, V> {
            kind: HamtEntryKind.Value,
            hash: hash,
            kv: kv,
            collision: null,
            child: null,
        };
    }

    /// Construct a collision bucket entry.
    pub static fn fromCollision(hash: u64, col: RefBox<CollisionNode<K, V> >): HamtEntry<K, V> {
        return HamtEntry<K, V> {
            kind: HamtEntryKind.Collision,
            hash: hash,
            kv: null,
            collision: col,
            child: null,
        };
    }

    /// Construct a sub-node entry.
    pub static fn fromNode(node: RefBox<HamtNode<K, V> >): HamtEntry<K, V> {
        return HamtEntry<K, V> {
            kind: HamtEntryKind.Node,
            hash: 0,
            kv: null,
            collision: null,
            child: node,
        };
    }

    /// Shallow-clone this entry, bumping refcounts for shared child/collision nodes.
    pub fn cloneRef(): HamtEntry<K, V> {
        switch (_.kind) {
            .Value => return _,
            .Collision => {
                let c_opt: RefBox<CollisionNode<K, V> >? = null;
                if (c := _.collision) {
                    c_opt = c.cloneRef();
                }
                return HamtEntry<K, V> {
                    kind: HamtEntryKind.Collision,
                    hash: _.hash,
                    kv: null,
                    collision: c_opt,
                    child: null,
                };
            },
            .Node => {
                let n_opt: RefBox<HamtNode<K, V> >? = null;
                if (n := _.child) {
                    n_opt = n.cloneRef();
                }
                return HamtEntry<K, V> {
                    kind: HamtEntryKind.Node,
                    hash: 0,
                    kv: null,
                    collision: null,
                    child: n_opt,
                };
            },
        }
    }

    /// Release any heap references owned by this entry.
    pub fn release(*_, allocator: std.mem.Allocator) {
        switch (_.kind) {
            .Value => {},
            .Collision => {
                if (c := _.collision) {
                    let mut_c = c;
                    if (mut_c.refCount() <= 1) {
                        mut_c.inner.value.deinit(allocator);
                    }
                    mut_c.release(allocator);
                }
            },
            .Node => {
                if (n := _.child) {
                    let mut_n = n;
                    HamtNode<K, V>.releaseNode(&mut_n, allocator);
                }
            },
        }
    }
}

/// Persistent Hash Array Mapped Trie (HAMT) node backed by `SparseChunk<HamtEntry<K, V> >`
/// (from `sized-chunks`) and a 32-bit occupancy `Bitmap` (from `bitmaps`).
///
/// Supports O(1) structural sharing via `RefBox`, copy-on-write mutation, and
/// O(log_32 n) lookup, insertion, and deletion.
/// Mirrors `im::nodes::hamt::Node<A>`.
pub struct HamtNode<K, V> {
    pub occupied: Bitmap,
    pub data: SparseChunk<HamtEntry<K, V> >,

    /// Construct an empty HAMT node with 32 slots (`HASH_BUCKET_SIZE`).
    pub static fn empty(): !HamtNode<K, V> {
        const sc = SparseChunk<HamtEntry<K, V> >.withCapacity(HASH_BUCKET_SIZE) catch return ImError.CapacityExceeded;
        return HamtNode<K, V> {
            occupied: Bitmap.new(HASH_BUCKET_SIZE),
            data: sc,
        };
    }

    /// Allocate a new empty `RefBox<HamtNode<K, V> >`.
    pub static fn newEmpty(allocator: std.mem.Allocator): !RefBox<HamtNode<K, V> > {
        const node = try HamtNode<K, V>.empty();
        return RefBox<HamtNode<K, V> >.new(allocator, node);
    }

    /// Construct a HAMT node holding a single entry at `index`.
    pub static fn single(allocator: std.mem.Allocator, index: usize, entry: HamtEntry<K, V>): !RefBox<HamtNode<K, V> > {
        let node = try HamtNode<K, V>.empty();
        * = node.occupied.set(index, true);
        * = node.data.insert(index, entry) catch return ImError.CapacityExceeded;
        return RefBox<HamtNode<K, V> >.new(allocator, node);
    }

    /// Construct a HAMT node holding two distinct entries, descending levels if their
    /// 5-bit slices collide at `shift`.
    pub static fn mergeValues(
        allocator: std.mem.Allocator,
        shift: usize,
        hash1: u64,
        kv1: KeyValue<K, V>,
        hash2: u64,
        kv2: KeyValue<K, V>,
    ): !RefBox<HamtNode<K, V> > {
        if (hash1 == hash2 || shift >= HASH_BITS) {
            const col = try CollisionNode<K, V>.pair(allocator, hash1, kv1, kv2);
            const col_ref = try RefBox<CollisionNode<K, V> >.new(allocator, col);
            const idx = maskHash(hash1, shift);
            return HamtNode<K, V>.single(allocator, idx, HamtEntry<K, V>.fromCollision(hash1, col_ref));
        }
        const idx1 = maskHash(hash1, shift);
        const idx2 = maskHash(hash2, shift);
        if (idx1 == idx2) {
            const sub = try HamtNode<K, V>.mergeValues(allocator, shift + HASH_LEVEL_SIZE, hash1, kv1, hash2, kv2);
            return HamtNode<K, V>.single(allocator, idx1, HamtEntry<K, V>.fromNode(sub));
        }
        let node = try HamtNode<K, V>.empty();
        * = node.occupied.set(idx1, true);
        * = node.occupied.set(idx2, true);
        * = node.data.insert(idx1, HamtEntry<K, V>.fromValue(hash1, kv1)) catch return ImError.CapacityExceeded;
        * = node.data.insert(idx2, HamtEntry<K, V>.fromValue(hash2, kv2)) catch return ImError.CapacityExceeded;
        return RefBox<HamtNode<K, V> >.new(allocator, node);
    }

    /// Clone this `HamtNode` shallowly, incrementing refcounts of all occupied entries.
    pub fn cloneShallow(): !HamtNode<K, V> {
        let out = try HamtNode<K, V>.empty();
        let idx_opt = _.occupied.firstIndex();
        while (idx := idx_opt) {
            const entry = _.data.data[idx].cloneRef();
            * = out.occupied.set(idx, true);
            * = out.data.insert(idx, entry) catch return ImError.CapacityExceeded;
            idx_opt = _.occupied.nextIndex(idx);
        }
        return out;
    }

    /// Copy-on-write helper for a `RefBox<HamtNode<K, V> >`.
    pub static fn makeNodeMut(node_ref: *RefBox<HamtNode<K, V> >, allocator: std.mem.Allocator): !*HamtNode<K, V> {
        if (node_ref.refCount() > 1) {
            const cloned = try node_ref.get().cloneShallow();
            const fresh = try RefBox<HamtNode<K, V> >.new(allocator, cloned);
            HamtNode<K, V>.releaseNode(node_ref, allocator);
            node_ref.* = fresh;
        }
        return &node_ref.inner.value;
    }

    /// Copy-on-write helper for a `RefBox<CollisionNode<K, V> >`.
    pub static fn makeCollisionMut(col_ref: *RefBox<CollisionNode<K, V> >, allocator: std.mem.Allocator): !*CollisionNode<K, V> {
        if (col_ref.refCount() > 1) {
            const cloned = try col_ref.get().cloneWith(allocator);
            const fresh = try RefBox<CollisionNode<K, V> >.new(allocator, cloned);
            col_ref.release(allocator);
            col_ref.* = fresh;
        }
        return &col_ref.inner.value;
    }

    /// Recursively release this HAMT node when its refcount drops to 0.
    pub static fn releaseNode(node_ref: *RefBox<HamtNode<K, V> >, allocator: std.mem.Allocator) {
        if (node_ref.refCount() > 1) {
            node_ref.inner.strong -= 1;
            return;
        }
        const node = &node_ref.inner.value;
        let idx_opt = node.occupied.firstIndex();
        while (idx := idx_opt) {
            node.data.data[idx].release(allocator);
            idx_opt = node.occupied.nextIndex(idx);
        }
        allocator.destroy(node_ref.inner);
    }

    /// Return the number of occupied direct slots in this node (`0..=32`).
    pub fn slotCount(): usize {
        return _.occupied.len();
    }

    /// Return true if this node has no occupied slots.
    pub fn isEmpty(): bool {
        return _.occupied.isEmpty();
    }

    /// Lookup `key` with precomputed `hash` starting at `root` and bit offset `shift`.
    pub static fn getAt(
        root: *const HamtNode<K, V>,
        hash: u64,
        shift_start: usize,
        key: K,
    ): (*const KeyValue<K, V>)? {
        let cur: *const HamtNode<K, V> = root;
        let shift = shift_start;
        while (true) {
            const idx = maskHash(hash, shift);
            if (!cur.occupied.get(idx)) return null;
            const entry = &cur.data.data[idx];
            switch (entry.kind) {
                .Value => {
                    if (entry.hash == hash) {
                        if (kv := entry.kv) {
                            if (KeyOps<K>.eql(kv.key, key)) {
                                return &entry.kv.?;
                            }
                        }
                    }
                    return null;
                },
                .Collision => {
                    if (entry.hash == hash) {
                        if (col := entry.collision) {
                            return col.get().get(key);
                        }
                    }
                    return null;
                },
                .Node => {
                    const next_node = entry.child ?? return null;
                    cur = next_node.get();
                    shift += HASH_LEVEL_SIZE;
                },
            }
        }
    }

    /// Mutable copy-on-write lookup for `key` with precomputed `hash`.
    pub static fn getMutAt(
        node_ref: *RefBox<HamtNode<K, V> >,
        allocator: std.mem.Allocator,
        hash: u64,
        shift_start: usize,
        key: K,
    ): !(*KeyValue<K, V>)? {
        // First check read-only whether key exists so we don't clone paths on miss
        if (HamtNode<K, V>.getAt(node_ref.get(), hash, shift_start, key) == null) {
            return null;
        }
        let cur_ref = node_ref;
        let shift = shift_start;
        while (true) {
            const cur = try HamtNode<K, V>.makeNodeMut(cur_ref, allocator);
            const idx = maskHash(hash, shift);
            if (!cur.occupied.get(idx)) return null;
            const entry = &cur.data.data[idx];
            switch (entry.kind) {
                .Value => {
                    return &entry.kv.?;
                },
                .Collision => {
                    if (entry.collision != null) {
                        const col_mut = try HamtNode<K, V>.makeCollisionMut(&entry.collision.?, allocator);
                        return col_mut.getMut(key);
                    }
                    return null;
                },
                .Node => {
                    if (entry.child != null) {
                        cur_ref = &entry.child.?;
                        shift += HASH_LEVEL_SIZE;
                    } else {
                        return null;
                    }
                },
            }
        }
    }

    /// Insert `kv` with precomputed `hash` into this HAMT subtree using copy-on-write.
    /// Returns the previous `KeyValue<K, V>` if the key was already present, or `null` if newly inserted.
    pub static fn insertAt(
        node_ref: *RefBox<HamtNode<K, V> >,
        allocator: std.mem.Allocator,
        hash: u64,
        shift: usize,
        kv: KeyValue<K, V>,
    ): !KeyValue<K, V>? {
        const node = try HamtNode<K, V>.makeNodeMut(node_ref, allocator);
        const idx = maskHash(hash, shift);

        if (!node.occupied.get(idx)) {
            * = node.occupied.set(idx, true);
            * = node.data.insert(idx, HamtEntry<K, V>.fromValue(hash, kv)) catch return ImError.CapacityExceeded;
            return null;
        }

        let entry = &node.data.data[idx];
        switch (entry.kind) {
            .Value => {
                const existing_kv = entry.kv ?? return ImError.InvalidTreeState;
                if (entry.hash == hash && KeyOps<K>.eql(existing_kv.key, kv.key)) {
                    entry.kv = kv;
                    return existing_kv;
                }
                if (entry.hash == hash || shift + HASH_LEVEL_SIZE >= HASH_BITS) {
                    const col = try CollisionNode<K, V>.pair(allocator, hash, existing_kv, kv);
                    const col_ref = try RefBox<CollisionNode<K, V> >.new(allocator, col);
                    entry.* = HamtEntry<K, V>.fromCollision(hash, col_ref);
                    return null;
                }
                const sub = try HamtNode<K, V>.mergeValues(
                    allocator,
                    shift + HASH_LEVEL_SIZE,
                    entry.hash,
                    existing_kv,
                    hash,
                    kv,
                );
                entry.* = HamtEntry<K, V>.fromNode(sub);
                return null;
            },
            .Collision => {
                if (entry.hash == hash) {
                    const col_mut = try HamtNode<K, V>.makeCollisionMut(&entry.collision.?, allocator);
                    return col_mut.insert(allocator, kv);
                }
                // Different hash sharing prefix up to `shift`: push collision down into a child node
                const col_clone = entry.collision.?.cloneRef();
                const col_hash = entry.hash;
                let sub_ref = try HamtNode<K, V>.single(
                    allocator,
                    maskHash(col_hash, shift + HASH_LEVEL_SIZE),
                    HamtEntry<K, V>.fromCollision(col_hash, col_clone),
                );
                const replaced = try HamtNode<K, V>.insertAt(&sub_ref, allocator, hash, shift + HASH_LEVEL_SIZE, kv);
                entry.release(allocator);
                entry.* = HamtEntry<K, V>.fromNode(sub_ref);
                return replaced;
            },
            .Node => {
                return HamtNode<K, V>.insertAt(&entry.child.?, allocator, hash, shift + HASH_LEVEL_SIZE, kv);
            },
        }
    }

    /// Remove `key` with precomputed `hash` from this HAMT subtree using copy-on-write.
    /// Compacts single-leaf child nodes back up the tree when possible.
    pub static fn removeAt(
        node_ref: *RefBox<HamtNode<K, V> >,
        allocator: std.mem.Allocator,
        hash: u64,
        shift: usize,
        key: K,
    ): !KeyValue<K, V>? {
        // Avoid unnecessary path cloning if the key is absent
        if (HamtNode<K, V>.getAt(node_ref.get(), hash, shift, key) == null) {
            return null;
        }
        const node = try HamtNode<K, V>.makeNodeMut(node_ref, allocator);
        const idx = maskHash(hash, shift);
        if (!node.occupied.get(idx)) return null;

        let entry = &node.data.data[idx];
        switch (entry.kind) {
            .Value => {
                const existing = entry.kv ?? return null;
                if (entry.hash == hash && KeyOps<K>.eql(existing.key, key)) {
                    * = node.occupied.set(idx, false);
                    * = node.data.remove(idx) catch return ImError.InvalidTreeState;
                    return existing;
                }
                return null;
            },
            .Collision => {
                if (entry.hash != hash) return null;
                const col_mut = try HamtNode<K, V>.makeCollisionMut(&entry.collision.?, allocator);
                const removed = col_mut.remove(key) ?? return null;
                if (col_mut.len() == 0) {
                    entry.release(allocator);
                    * = node.occupied.set(idx, false);
                    * = node.data.remove(idx) catch return ImError.InvalidTreeState;
                } else if (col_mut.len() == 1) {
                    const last_kv = col_mut.entries.items[0];
                    const h = col_mut.hash;
                    entry.release(allocator);
                    entry.* = HamtEntry<K, V>.fromValue(h, last_kv);
                }
                return removed;
            },
            .Node => {
                const removed = try HamtNode<K, V>.removeAt(&entry.child.?, allocator, hash, shift + HASH_LEVEL_SIZE, key);
                if (removed == null) return null;
                const child_node = entry.child.?.get();
                const child_slots = child_node.slotCount();
                if (child_slots == 0) {
                    entry.release(allocator);
                    * = node.occupied.set(idx, false);
                    * = node.data.remove(idx) catch return ImError.InvalidTreeState;
                } else if (child_slots == 1) {
                    if (only_idx := child_node.occupied.firstIndex()) {
                        const only_entry = &child_node.data.data[only_idx];
                        if (only_entry.kind == HamtEntryKind.Value || only_entry.kind == HamtEntryKind.Collision) {
                            const promoted = only_entry.cloneRef();
                            entry.release(allocator);
                            entry.* = promoted;
                        }
                    }
                }
                return removed;
            },
        }
    }

    /// Pop an arbitrary entry from this HAMT subtree.
    pub static fn popAny(
        node_ref: *RefBox<HamtNode<K, V> >,
        allocator: std.mem.Allocator,
    ): !KeyValue<K, V>? {
        if (node_ref.get().isEmpty()) return null;
        const node = try HamtNode<K, V>.makeNodeMut(node_ref, allocator);
        const idx = node.occupied.firstIndex() ?? return null;
        let entry = &node.data.data[idx];
        switch (entry.kind) {
            .Value => {
                const kv = entry.kv ?? return null;
                * = node.occupied.set(idx, false);
                * = node.data.remove(idx) catch return ImError.InvalidTreeState;
                return kv;
            },
            .Collision => {
                const col_mut = try HamtNode<K, V>.makeCollisionMut(&entry.collision.?, allocator);
                const popped = col_mut.pop() ?? return null;
                if (col_mut.len() == 0) {
                    entry.release(allocator);
                    * = node.occupied.set(idx, false);
                    * = node.data.remove(idx) catch return ImError.InvalidTreeState;
                } else if (col_mut.len() == 1) {
                    const last_kv = col_mut.entries.items[0];
                    const h = col_mut.hash;
                    entry.release(allocator);
                    entry.* = HamtEntry<K, V>.fromValue(h, last_kv);
                }
                return popped;
            },
            .Node => {
                const popped = try HamtNode<K, V>.popAny(&entry.child.?, allocator);
                if (entry.child.?.get().isEmpty()) {
                    entry.release(allocator);
                    * = node.occupied.set(idx, false);
                    * = node.data.remove(idx) catch return ImError.InvalidTreeState;
                }
                return popped;
            },
        }
    }
}

/// Stack frame used by `HamtIter` for non-recursive depth-first traversal.
pub struct HamtIterFrame<K, V> {
    pub node: *const HamtNode<K, V>,
    pub next_slot: usize?,
}

/// Non-allocating stack-based iterator over all `KeyValue<K, V>` entries in a HAMT.
/// Mirrors `im::nodes::hamt::Iter<A>`.
pub struct HamtIter<K, V> {
    pub stack: [HASH_MAX_DEPTH + 2]HamtIterFrame<K, V>,
    pub depth: usize,
    pub active_collision: (*const CollisionNode<K, V>)?,
    pub collision_idx: usize,
    pub remaining: usize,

    /// Create an empty `HamtIter`.
    pub static fn empty(): HamtIter<K, V> {
        return HamtIter<K, V> {
            stack: undefined,
            depth: 0,
            active_collision: null,
            collision_idx: 0,
            remaining: 0,
        };
    }

    /// Create a `HamtIter` traversing `root` containing `count` total elements.
    pub static fn new(root: *const HamtNode<K, V>, count: usize): HamtIter<K, V> {
        let it = HamtIter<K, V>.empty();
        if (count == 0 || root.isEmpty()) return it;
        it.stack[0] = HamtIterFrame<K, V> {
            node: root,
            next_slot: root.occupied.firstIndex(),
        };
        it.depth = 1;
        it.remaining = count;
        return it;
    }

    /// Return the next `KeyValue<K, V>` reference, or `null` when exhausted.
    pub fn next(*_): (*const KeyValue<K, V>)? {
        if (col := _.active_collision) {
            if (_.collision_idx < col.entries.items.len) {
                const ptr = &col.entries.items[_.collision_idx];
                _.collision_idx += 1;
                if (_.remaining > 0) _.remaining -= 1;
                if (_.collision_idx >= col.entries.items.len) {
                    _.active_collision = null;
                    _.collision_idx = 0;
                }
                return ptr;
            }
            _.active_collision = null;
            _.collision_idx = 0;
        }

        while (_.depth > 0) {
            let top = &_.stack[_.depth - 1];
            if (slot := top.next_slot) {
                top.next_slot = top.node.occupied.nextIndex(slot);
                const entry = &top.node.data.data[slot];
                switch (entry.kind) {
                    .Value => {
                        if (entry.kv != null) {
                            if (_.remaining > 0) _.remaining -= 1;
                            return &entry.kv.?;
                        }
                    },
                    .Collision => {
                        if (col := entry.collision) {
                            const col_ptr = col.get();
                            if (col_ptr.entries.items.len > 0) {
                                const ptr = &col_ptr.entries.items[0];
                                if (col_ptr.entries.items.len > 1) {
                                    _.active_collision = col_ptr;
                                    _.collision_idx = 1;
                                }
                                if (_.remaining > 0) _.remaining -= 1;
                                return ptr;
                            }
                        }
                    },
                    .Node => {
                        if (child := entry.child) {
                            const child_ptr = child.get();
                            if (!child_ptr.isEmpty() && _.depth < HASH_MAX_DEPTH + 2) {
                                _.stack[_.depth] = HamtIterFrame<K, V> {
                                    node: child_ptr,
                                    next_slot: child_ptr.occupied.firstIndex(),
                                };
                                _.depth += 1;
                            }
                        }
                    },
                }
            } else {
                _.depth -= 1;
            }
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
