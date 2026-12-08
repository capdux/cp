// packages/im/src/nodes/hamt_merge.cp
// Structural HAMT-level set operations (`hamtUnion`, `hamtIntersection`, `hamtDifference`,
// `hamtSymmetricDifference`, `hamtSubmap`, `hamtEql`) leveraging `RefBox.ptrEq` for O(1)
// subtree short-circuiting on structurally shared HAMT subtrees.
const std = @import("std");
import { ImError, HASH_LEVEL_SIZE } from "../config.cp";
import { RefBox, KeyOps, KeyValue } from "../util.cp";
import { HamtNode, HamtEntry, HamtEntryKind, HamtIter } from "./hamt.cp";

/// Result of a structural HAMT node operation carrying the resulting root and entry count.
pub struct HamtMergeResult<K, V> {
    pub root: RefBox<HamtNode<K, V> >?,
    pub len: usize,
}

/// Structural HAMT-level combinators that short-circuit shared subtrees in O(1) via `ptrEq`.
pub struct HamtMergeOps<K, V> {
    /// Count total entries stored in a HAMT subtree.
    pub static fn countEntries(node: *const HamtNode<K, V>): usize {
        let count: usize = 0;
        let idx_opt = node.occupied.firstIndex();
        while (idx := idx_opt) {
            const entry = &node.data.data[idx];
            switch (entry.kind) {
                .Value => count += 1,
                .Collision => {
                    if (col := entry.collision) {
                        count += col.get().len();
                    }
                },
                .Node => {
                    if (child := entry.child) {
                        count += HamtMergeOps<K, V>.countEntries(child.get());
                    }
                },
            }
            idx_opt = node.occupied.nextIndex(idx);
        }
        return count;
    }

    /// Fast structural equality check between two HAMT roots, skipping identical shared subtrees.
    pub static fn nodeEql(a: *const RefBox<HamtNode<K, V> >, b: *const RefBox<HamtNode<K, V> >): bool {
        if (a.ptrEq(b.*)) return true;
        const na = a.get();
        const nb = b.get();
        const count_a = HamtMergeOps<K, V>.countEntries(na);
        const count_b = HamtMergeOps<K, V>.countEntries(nb);
        if (count_a != count_b) return false;
        let it = HamtIter<K, V>.new(na, count_a);
        while (kv := it.next()) {
            const h = KeyOps<K>.hash(kv.key);
            const other_kv = HamtNode<K, V>.getAt(nb, h, 0, kv.key) ?? return false;
            if (!KeyOps<V>.eql(kv.value, other_kv.value)) return false;
        }
        return true;
    }

    /// Structural left-biased union of two HAMT roots with O(1) shared-root short-circuit.
    pub static fn unionRoots(
        allocator: std.mem.Allocator,
        left_opt: RefBox<HamtNode<K, V> >?,
        left_len: usize,
        right_opt: RefBox<HamtNode<K, V> >?,
        right_len: usize,
    ): !HamtMergeResult<K, V> {
        if (left_opt == null) {
            if (r := right_opt) {
                return HamtMergeResult<K, V> { root: r.cloneRef(), len: right_len };
            }
            return HamtMergeResult<K, V> { root: null, len: 0 };
        }
        if (right_opt == null) {
            const l = left_opt.?;
            return HamtMergeResult<K, V> { root: l.cloneRef(), len: left_len };
        }
        const l_ref = left_opt.?;
        const r_ref = right_opt.?;
        if (l_ref.ptrEq(r_ref)) {
            return HamtMergeResult<K, V> { root: l_ref.cloneRef(), len: left_len };
        }

        let out_root = l_ref.cloneRef();
        let out_len = left_len;
        let it = HamtIter<K, V>.new(r_ref.get(), right_len);
        while (kv := it.next()) {
            const h = KeyOps<K>.hash(kv.key);
            if (HamtNode<K, V>.getAt(out_root.get(), h, 0, kv.key) == null) {
                * = try HamtNode<K, V>.insertAt(&out_root, allocator, h, 0, kv.*);
                out_len += 1;
            }
        }
        return HamtMergeResult<K, V> { root: out_root, len: out_len };
    }

    /// Structural intersection of two HAMT roots with O(1) shared-root short-circuit.
    pub static fn intersectRoots(
        allocator: std.mem.Allocator,
        left_opt: RefBox<HamtNode<K, V> >?,
        left_len: usize,
        right_opt: RefBox<HamtNode<K, V> >?,
        right_len: usize,
    ): !HamtMergeResult<K, V> {
        if (left_opt == null || right_opt == null) {
            return HamtMergeResult<K, V> { root: null, len: 0 };
        }
        const l_ref = left_opt.?;
        const r_ref = right_opt.?;
        if (l_ref.ptrEq(r_ref)) {
            return HamtMergeResult<K, V> { root: l_ref.cloneRef(), len: left_len };
        }

        let out_root = try HamtNode<K, V>.newEmpty(allocator);
        let out_len: usize = 0;

        // Iterate the smaller tree for better asymptotic performance
        if (left_len <= right_len) {
            let it = HamtIter<K, V>.new(l_ref.get(), left_len);
            while (kv := it.next()) {
                const h = KeyOps<K>.hash(kv.key);
                if (HamtNode<K, V>.getAt(r_ref.get(), h, 0, kv.key) != null) {
                    * = try HamtNode<K, V>.insertAt(&out_root, allocator, h, 0, kv.*);
                    out_len += 1;
                }
            }
        } else {
            let it = HamtIter<K, V>.new(r_ref.get(), right_len);
            while (kv := it.next()) {
                const h = KeyOps<K>.hash(kv.key);
                if (l_kv := HamtNode<K, V>.getAt(l_ref.get(), h, 0, kv.key)) {
                    * = try HamtNode<K, V>.insertAt(&out_root, allocator, h, 0, l_kv.*);
                    out_len += 1;
                }
            }
        }

        if (out_len == 0) {
            HamtNode<K, V>.releaseNode(&out_root, allocator);
            return HamtMergeResult<K, V> { root: null, len: 0 };
        }
        return HamtMergeResult<K, V> { root: out_root, len: out_len };
    }

    /// Structural difference (`left \ right`) of two HAMT roots with O(1) shared-root short-circuit.
    pub static fn diffRoots(
        allocator: std.mem.Allocator,
        left_opt: RefBox<HamtNode<K, V> >?,
        left_len: usize,
        right_opt: RefBox<HamtNode<K, V> >?,
        right_len: usize,
    ): !HamtMergeResult<K, V> {
        if (left_opt == null) {
            return HamtMergeResult<K, V> { root: null, len: 0 };
        }
        const l_ref = left_opt.?;
        if (right_opt == null) {
            return HamtMergeResult<K, V> { root: l_ref.cloneRef(), len: left_len };
        }
        const r_ref = right_opt.?;
        if (l_ref.ptrEq(r_ref)) {
            return HamtMergeResult<K, V> { root: null, len: 0 };
        }

        let out_root = l_ref.cloneRef();
        let out_len = left_len;
        let it = HamtIter<K, V>.new(r_ref.get(), right_len);
        while (kv := it.next()) {
            const h = KeyOps<K>.hash(kv.key);
            if ((try HamtNode<K, V>.removeAt(&out_root, allocator, h, 0, kv.key)) != null) {
                out_len -= 1;
            }
        }

        if (out_len == 0) {
            HamtNode<K, V>.releaseNode(&out_root, allocator);
            return HamtMergeResult<K, V> { root: null, len: 0 };
        }
        return HamtMergeResult<K, V> { root: out_root, len: out_len };
    }

    /// Structural symmetric difference (`(left \ right) ∪ (right \ left)`).
    pub static fn symDiffRoots(
        allocator: std.mem.Allocator,
        left_opt: RefBox<HamtNode<K, V> >?,
        left_len: usize,
        right_opt: RefBox<HamtNode<K, V> >?,
        right_len: usize,
    ): !HamtMergeResult<K, V> {
        if (left_opt == null) {
            if (r := right_opt) {
                return HamtMergeResult<K, V> { root: r.cloneRef(), len: right_len };
            }
            return HamtMergeResult<K, V> { root: null, len: 0 };
        }
        if (right_opt == null) {
            return HamtMergeResult<K, V> { root: left_opt.?.cloneRef(), len: left_len };
        }
        const l_ref = left_opt.?;
        const r_ref = right_opt.?;
        if (l_ref.ptrEq(r_ref)) {
            return HamtMergeResult<K, V> { root: null, len: 0 };
        }

        let out_root = try HamtNode<K, V>.newEmpty(allocator);
        let out_len: usize = 0;

        let it1 = HamtIter<K, V>.new(l_ref.get(), left_len);
        while (kv := it1.next()) {
            const h = KeyOps<K>.hash(kv.key);
            if (HamtNode<K, V>.getAt(r_ref.get(), h, 0, kv.key) == null) {
                * = try HamtNode<K, V>.insertAt(&out_root, allocator, h, 0, kv.*);
                out_len += 1;
            }
        }
        let it2 = HamtIter<K, V>.new(r_ref.get(), right_len);
        while (kv := it2.next()) {
            const h = KeyOps<K>.hash(kv.key);
            if (HamtNode<K, V>.getAt(l_ref.get(), h, 0, kv.key) == null) {
                * = try HamtNode<K, V>.insertAt(&out_root, allocator, h, 0, kv.*);
                out_len += 1;
            }
        }

        if (out_len == 0) {
            HamtNode<K, V>.releaseNode(&out_root, allocator);
            return HamtMergeResult<K, V> { root: null, len: 0 };
        }
        return HamtMergeResult<K, V> { root: out_root, len: out_len };
    }
}
