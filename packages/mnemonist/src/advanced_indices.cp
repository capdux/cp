// Mnemonist 0.40.8 — RadixTree, FenwickTree, SegmentTree & SkipList
// Path-compressed radix map, Binary Indexed Tree, iterative Segment Tree,
// and probabilistic ordered SkipList.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { strEq } from "cap:ascii";

// ============================================================================
// 1. RadixTree<V> — Path-Compressed Byte-String Prefix Tree
// ============================================================================

/// Entry returned by `RadixTree.findPrefix`.
pub struct RadixEntry<V> {
    key: []u8,
    value: V,
}

/// Internal node of a path-compressed RadixTree<V>.
pub struct RadixNode<V> {
    edge: []u8 = [],
    children: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    has_value: bool = false,
    value: V = undefined,
}

fn commonPrefixLen(a: []const u8, b: []const u8): usize {
    const n = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < n && a[i] == b[i]) : (i += 1) {}
    return i;
}

/// Path-compressed Radix Tree (compact prefix tree) storing string keys
/// with O(|key|) lookup, split-on-insert, prefix search, and longest-prefix match.
pub struct RadixTree<V> {
    nodes: ManagedVec<RadixNode<V> > = ManagedVec<RadixNode<V> >.init(std.heap.page_allocator),
    count: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty RadixTree.
    pub static fn init(allocator: std.mem.Allocator): RadixTree<V>! {
        let rt = RadixTree<V>{
            nodes: ManagedVec<RadixNode<V> >.init(allocator),
            count: 0,
            allocator: allocator,
        };
        try rt.nodes.push(RadixNode<V>{ children: ManagedVec<usize>.init(allocator) });
        return rt;
    }

    /// Free all edge labels, child lists, and node arena.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            if (_.nodes.items[i].edge.len > 0) {
                unsafe { _.allocator.free(_.nodes.items[i].edge); }
            }
            _.nodes.items[i].children.deinit();
        }
        _.nodes.deinit();
        _.count = 0;
    }

    pub fn size(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Insert or update `(key, value)` in the radix tree.
    pub fn set(*_, key: []const u8, value: V)! {
        let cur: usize = 0;
        let rem: []const u8 = key;

        while (true) {
            if (rem.len == 0) {
                if (!_.nodes.items[cur].has_value) {
                    _.nodes.items[cur].has_value = true;
                    _.count += 1;
                }
                _.nodes.items[cur].value = value;
                return;
            }

            // Look for a child whose edge starts with rem[0]
            let match_pos: usize? = null;
            const children = _.nodes.items[cur].children.items;
            let ci: usize = 0;
            while (ci < children.len) : (ci += 1) {
                const child_idx = children[ci];
                const edge = _.nodes.items[child_idx].edge;
                if (edge.len > 0 && edge[0] == rem[0]) {
                    match_pos = ci;
                    break;
                }
            }

            if (match_pos == null) {
                // No matching edge: create a new leaf child for all of `rem`
                const edge_copy = try unsafe { _.allocator.alloc(u8, rem.len) };
                @memcpy(edge_copy, rem);
                const new_idx = _.nodes.items.len;
                try _.nodes.push(RadixNode<V>{
                    edge: edge_copy,
                    children: ManagedVec<usize>.init(_.allocator),
                    has_value: true,
                    value: value,
                });
                try _.nodes.items[cur].children.push(new_idx);
                _.count += 1;
                return;
            }

            const child_slot = match_pos.?;
            const child_idx = _.nodes.items[cur].children.items[child_slot];
            const edge = _.nodes.items[child_idx].edge;
            const lcp = commonPrefixLen(rem, edge);

            if (lcp == edge.len) {
                // Full edge matched: descend into child
                cur = child_idx;
                rem = rem[lcp..];
                continue;
            }

            // Partial edge match: split `child_idx` at `lcp`
            const prefix_edge = try unsafe { _.allocator.alloc(u8, lcp) };
            @memcpy(prefix_edge, edge[0..lcp]);
            const suffix_edge = try unsafe { _.allocator.alloc(u8, edge.len - lcp) };
            @memcpy(suffix_edge, edge[lcp..]);

            unsafe { _.allocator.free(_.nodes.items[child_idx].edge); }
            _.nodes.items[child_idx].edge = suffix_edge;

            const split_idx = _.nodes.items.len;
            try _.nodes.push(RadixNode<V>{
                edge: prefix_edge,
                children: ManagedVec<usize>.init(_.allocator),
                has_value: false,
            });
            try _.nodes.items[split_idx].children.push(child_idx);
            _.nodes.items[cur].children.items[child_slot] = split_idx;

            if (lcp == rem.len) {
                _.nodes.items[split_idx].has_value = true;
                _.nodes.items[split_idx].value = value;
                _.count += 1;
                return;
            }

            const new_rem = rem[lcp..];
            const rem_edge = try unsafe { _.allocator.alloc(u8, new_rem.len) };
            @memcpy(rem_edge, new_rem);
            const leaf_idx = _.nodes.items.len;
            try _.nodes.push(RadixNode<V>{
                edge: rem_edge,
                children: ManagedVec<usize>.init(_.allocator),
                has_value: true,
                value: value,
            });
            try _.nodes.items[split_idx].children.push(leaf_idx);
            _.count += 1;
            return;
        }
    }

    /// Look up `key` in O(|key|).
    pub fn get(key: []const u8): V? {
        let cur: usize = 0;
        let rem: []const u8 = key;

        while (rem.len > 0) {
            let found: usize? = null;
            const children = _.nodes.items[cur].children.items;
            let i: usize = 0;
            while (i < children.len) : (i += 1) {
                const c = children[i];
                const edge = _.nodes.items[c].edge;
                if (edge.len > 0 && edge[0] == rem[0]) {
                    if (rem.len >= edge.len && strEq(rem[0..edge.len], edge)) {
                        found = c;
                        rem = rem[edge.len..];
                    }
                    break;
                }
            }
            if (nxt := found) {
                cur = nxt;
            } else {
                return null;
            }
        }
        if (!_.nodes.items[cur].has_value) return null;
        return _.nodes.items[cur].value;
    }

    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    /// Delete `key` from the radix tree. Returns true if it existed.
    pub fn delete(*_, key: []const u8): bool {
        let cur: usize = 0;
        let rem: []const u8 = key;
        while (rem.len > 0) {
            let found: usize? = null;
            const children = _.nodes.items[cur].children.items;
            let i: usize = 0;
            while (i < children.len) : (i += 1) {
                const c = children[i];
                const edge = _.nodes.items[c].edge;
                if (edge.len > 0 && edge[0] == rem[0]) {
                    if (rem.len >= edge.len && strEq(rem[0..edge.len], edge)) {
                        found = c;
                        rem = rem[edge.len..];
                    }
                    break;
                }
            }
            if (nxt := found) {
                cur = nxt;
            } else {
                return false;
            }
        }
        if (!_.nodes.items[cur].has_value) return false;
        _.nodes.items[cur].has_value = false;
        _.count -= 1;
        return true;
    }

    /// Find the value associated with the longest stored key that is a prefix of `text`.
    pub fn longestPrefixValue(text: []const u8): V? {
        let cur: usize = 0;
        let rem: []const u8 = text;
        let best: V? = if (_.nodes.items[0].has_value) _.nodes.items[0].value else null;

        while (rem.len > 0) {
            let found: usize? = null;
            const children = _.nodes.items[cur].children.items;
            let i: usize = 0;
            while (i < children.len) : (i += 1) {
                const c = children[i];
                const edge = _.nodes.items[c].edge;
                if (edge.len > 0 && edge[0] == rem[0]) {
                    if (rem.len >= edge.len && strEq(rem[0..edge.len], edge)) {
                        found = c;
                        rem = rem[edge.len..];
                    }
                    break;
                }
            }
            if (nxt := found) {
                cur = nxt;
                if (_.nodes.items[cur].has_value) {
                    best = _.nodes.items[cur].value;
                }
            } else {
                break;
            }
        }
        return best;
    }

    fn collectSubtree(
        allocator: std.mem.Allocator,
        node_idx: usize,
        buf: *OwnedBytes,
        out: *ManagedVec<RadixEntry<V> >,
    )! {
        if (_.nodes.items[node_idx].has_value) {
            let copy = try unsafe { allocator.alloc(u8, buf.items.len) };
            if (buf.items.len > 0) @memcpy(copy, buf.items);
            try out.push(RadixEntry<V>{
                key: copy,
                value: _.nodes.items[node_idx].value,
            });
        }
        const children = _.nodes.items[node_idx].children.items;
        let i: usize = 0;
        while (i < children.len) : (i += 1) {
            const c = children[i];
            const prev_len = buf.items.len;
            try buf.appendSlice(_.nodes.items[c].edge);
            try _.collectSubtree(allocator, c, buf, out);
            buf.truncate(prev_len);
        }
    }

    /// Return all `(key, value)` entries starting with `prefix`.
    pub fn findPrefix(allocator: std.mem.Allocator, prefix: []const u8): ([]RadixEntry<V>)! {
        let out = ManagedVec<RadixEntry<V> >.init(allocator);
        let buf = OwnedBytes.init(allocator);

        let cur: usize = 0;
        let rem: []const u8 = prefix;
        while (rem.len > 0) {
            let found: usize? = null;
            const children = _.nodes.items[cur].children.items;
            let i: usize = 0;
            while (i < children.len) : (i += 1) {
                const c = children[i];
                const edge = _.nodes.items[c].edge;
                if (edge.len > 0 && edge[0] == rem[0]) {
                    const lcp = commonPrefixLen(rem, edge);
                    if (lcp == edge.len) {
                        try buf.appendSlice(edge);
                        rem = rem[edge.len..];
                        found = c;
                    } else if (lcp == rem.len) {
                        // Prefix ends inside this edge: collect entire subtree of `c`
                        try buf.appendSlice(edge);
                        try _.collectSubtree(allocator, c, *buf, *out);
                        return try out.toOwnedSlice();
                    }
                    break;
                }
            }
            if (nxt := found) {
                cur = nxt;
            } else {
                return try out.toOwnedSlice();
            }
        }

        try _.collectSubtree(allocator, cur, *buf, *out);
        return try out.toOwnedSlice();
    }
}

// ============================================================================
// 2. FenwickTree — Binary Indexed Tree (Prefix / Range Sums in O(log N))
// ============================================================================

/// Binary Indexed Tree (Fenwick Tree) over `i64` values supporting O(log N)
/// point additions, prefix sums, range sums, and order-statistic binary lifting.
pub struct FenwickTree {
    tree: []i64, // 1-indexed internal array of length `length + 1`
    length: usize,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create a zero-initialized FenwickTree of `length` elements.
    pub static fn init(allocator: std.mem.Allocator, length: usize): FenwickTree! {
        let tree = try unsafe { allocator.alloc(i64, length + 1) };
        @memset(tree, 0);
        return FenwickTree{
            tree: tree,
            length: length,
            allocator: allocator,
        };
    }

    /// Build a FenwickTree from an initial slice in O(N) time.
    pub static fn fromSlice(allocator: std.mem.Allocator, values: []const i64): FenwickTree! {
        let ft = try FenwickTree.init(allocator, values.len);
        let i: usize = 1;
        while (i <= values.len) : (i += 1) {
            ft.tree[i] += values[i - 1];
            const parent = i + (i & (0 -% i));
            if (parent <= values.len) {
                ft.tree[parent] += ft.tree[i];
            }
        }
        return ft;
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.tree); }
        _.tree = [];
        _.length = 0;
    }

    pub fn size(): usize {
        return _.length;
    }

    /// Add `delta` to 0-based element `index` in O(log N).
    pub fn add(*_, index: usize, delta: i64) {
        if (index >= _.length) return;
        let i = index + 1;
        while (i <= _.length) {
            _.tree[i] += delta;
            i += i & (0 -% i);
        }
    }

    /// Compute inclusive prefix sum `sum(0..=index)` in O(log N).
    pub fn prefixSum(index: usize): i64 {
        if (_.length == 0) return 0;
        const clamped = if (index >= _.length) _.length - 1 else index;
        let sum: i64 = 0;
        let i = clamped + 1;
        while (i > 0) {
            sum += _.tree[i];
            i -= i & (0 -% i);
        }
        return sum;
    }

    /// Compute inclusive range sum `sum(left..=right)` in O(log N).
    pub fn rangeSum(left: usize, right: usize): i64 {
        if (_.length == 0 || left > right || left >= _.length) return 0;
        const hi = _.prefixSum(right);
        if (left == 0) return hi;
        return hi - _.prefixSum(left - 1);
    }

    /// Read single element value at `index` in O(log N).
    pub fn get(index: usize): i64 {
        if (index >= _.length) return 0;
        return _.rangeSum(index, index);
    }

    /// Set element at `index` to `value` in O(log N).
    pub fn set(*_, index: usize, value: i64) {
        if (index >= _.length) return;
        const cur = _.get(index);
        _.add(index, value - cur);
    }

    /// Find smallest 0-based index whose prefix sum is `>= target` (for non-negative values).
    pub fn lowerBoundPrefix(target: i64): usize? {
        if (target <= 0) return if (_.length > 0) 0 else null;
        let idx: usize = 0;
        let bit_mask: usize = 1;
        while ((bit_mask << 1) <= _.length) {
            bit_mask <<= 1;
        }
        let acc: i64 = 0;
        while (bit_mask > 0) : (bit_mask >>= 1) {
            const nxt = idx + bit_mask;
            if (nxt <= _.length && acc + _.tree[nxt] < target) {
                idx = nxt;
                acc += _.tree[nxt];
            }
        }
        if (idx >= _.length) return null;
        return idx;
    }

    /// Reset all elements to 0.
    pub fn clear(*_) {
        @memset(_.tree, 0);
    }
}

// ============================================================================
// 3. SegmentTree<T> — Iterative Associative Range-Query Tree
// ============================================================================

/// Iterative bottom-up Segment Tree supporting O(log N) point updates and
/// associative range queries over `[left, right)` with identity element.
pub struct SegmentTree<T> {
    tree: []T,
    length: usize,
    identity: T,
    combine: fn(T, T) T,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Build a SegmentTree from `values`, `identity`, and associative `combine(a, b) -> T`.
    pub static fn fromSlice(
        allocator: std.mem.Allocator,
        values: []const T,
        identity: T,
        combine: fn(T, T) T,
    ): SegmentTree<T>! {
        const n = values.len;
        let tree = try unsafe { allocator.alloc(T, n * 2) };
        let i: usize = 0;
        while (i < n) : (i += 1) {
            tree[n + i] = values[i];
        }
        if (n > 0) {
            let k = n - 1;
            while (k > 0) : (k -= 1) {
                tree[k] = combine(tree[k << 1], tree[(k << 1) | 1]);
            }
            tree[0] = identity;
        }
        return SegmentTree<T>{
            tree: tree,
            length: n,
            identity: identity,
            combine: combine,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        if (_.tree.len > 0) unsafe { _.allocator.free(_.tree); }
        _.tree = [];
        _.length = 0;
    }

    pub fn size(): usize {
        return _.length;
    }

    /// Read leaf element at `index`.
    pub fn get(index: usize): T? {
        if (index >= _.length) return null;
        return _.tree[_.length + index];
    }

    /// Point update at `index` to `value` in O(log N).
    pub fn update(*_, index: usize, value: T) {
        if (index >= _.length) return;
        let pos = index + _.length;
        _.tree[pos] = value;
        pos >>= 1;
        while (pos >= 1) : (pos >>= 1) {
            _.tree[pos] = _.combine(_.tree[pos << 1], _.tree[(pos << 1) | 1]);
        }
    }

    /// Range query over half-open interval `[left, right)` in O(log N).
    pub fn query(left_in: usize, right_in: usize): T {
        if (_.length == 0 || left_in >= right_in || left_in >= _.length) return _.identity;
        let l = left_in + _.length;
        let r = (if (right_in > _.length) _.length else right_in) + _.length;
        let res_left = _.identity;
        let res_right = _.identity;
        while (l < r) {
            if ((l & 1) == 1) {
                res_left = _.combine(res_left, _.tree[l]);
                l += 1;
            }
            if ((r & 1) == 1) {
                r -= 1;
                res_right = _.combine(_.tree[r], res_right);
            }
            l >>= 1;
            r >>= 1;
        }
        return _.combine(res_left, res_right);
    }
}

// ============================================================================
// 4. SkipList<K, V> — Probabilistic O(log N) Ordered Map
// ============================================================================

const SK_NONE: usize = std.math.maxInt(usize);
const SK_MAX_LEVEL: usize = 16;

/// Entry returned by `SkipList` queries.
pub struct SkipListEntry<K, V> {
    key: K,
    value: V,
}

/// Internal node of arena-backed SkipList<K, V>.
pub struct SkipNode<K, V> {
    key: K = undefined,
    value: V = undefined,
    level: usize = 1,
    forward: [SK_MAX_LEVEL]usize = [SK_NONE; SK_MAX_LEVEL],
}

/// Arena-backed probabilistic SkipList<K, V> maintaining sorted key order
/// with O(log N) expected `set`, `get`, `has`, `delete`, `minKey`, `maxKey`,
/// and range queries.
pub struct SkipList<K, V> {
    nodes: ManagedVec<SkipNode<K, V> > = ManagedVec<SkipNode<K, V> >.init(std.heap.page_allocator),
    free_list: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    level: usize = 1,
    count: usize = 0,
    rng_state: u64 = 0x9e3779b97f4a7c15,
    cmp: fn(K, K) i32,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty SkipList with custom comparator `cmp(a, b) -> i32`.
    pub static fn init(allocator: std.mem.Allocator, cmp: fn(K, K) i32): SkipList<K, V>! {
        let sl = SkipList<K, V>{
            nodes: ManagedVec<SkipNode<K, V> >.init(allocator),
            free_list: ManagedVec<usize>.init(allocator),
            level: 1,
            count: 0,
            rng_state: 0x9e3779b97f4a7c15,
            cmp: cmp,
            allocator: allocator,
        };
        // Node 0 is the sentinel header node
        try sl.nodes.push(SkipNode<K, V>{ level: SK_MAX_LEVEL });
        return sl;
    }

    pub fn deinit(*_) {
        _.nodes.deinit();
        _.free_list.deinit();
        _.count = 0;
        _.level = 1;
    }

    pub fn size(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Deterministic fast Xorshift64* geometric level generator (p = 0.5).
    fn randomLevel(*_): usize {
        let lvl: usize = 1;
        while (lvl < SK_MAX_LEVEL) {
            _.rng_state ^= _.rng_state >> 12;
            _.rng_state ^= _.rng_state << 25;
            _.rng_state ^= _.rng_state >> 27;
            const r = _.rng_state *% 0x2545F4914F6CDD1D;
            if ((r & 1) == 0) break;
            lvl += 1;
        }
        return lvl;
    }

    fn allocNode(*_, key: K, value: V, lvl: usize): usize! {
        const node = SkipNode<K, V>{
            key: key,
            value: value,
            level: lvl,
            forward: [SK_NONE; SK_MAX_LEVEL],
        };
        if (_.free_list.items.len > 0) {
            const idx = _.free_list.pop().?;
            _.nodes.items[idx] = node;
            return idx;
        }
        const idx = _.nodes.items.len;
        try _.nodes.push(node);
        return idx;
    }

    /// Look up `key` in O(log N) expected time.
    pub fn get(key: K): V? {
        let cur: usize = 0;
        let lvl = _.level;
        while (lvl > 0) {
            lvl -= 1;
            while (_.nodes.items[cur].forward[lvl] != SK_NONE) {
                const nxt = _.nodes.items[cur].forward[lvl];
                if (_.cmp(_.nodes.items[nxt].key, key) < 0) {
                    cur = nxt;
                } else {
                    break;
                }
            }
        }
        const cand = _.nodes.items[cur].forward[0];
        if (cand != SK_NONE && _.cmp(_.nodes.items[cand].key, key) == 0) {
            return _.nodes.items[cand].value;
        }
        return null;
    }

    pub fn has(key: K): bool {
        return _.get(key) != null;
    }

    /// Insert or update `(key, value)` in O(log N) expected time.
    pub fn set(*_, key: K, value: V)! {
        let update: [SK_MAX_LEVEL]usize = [0; SK_MAX_LEVEL];
        let cur: usize = 0;
        let lvl = _.level;
        while (lvl > 0) {
            lvl -= 1;
            while (_.nodes.items[cur].forward[lvl] != SK_NONE) {
                const nxt = _.nodes.items[cur].forward[lvl];
                if (_.cmp(_.nodes.items[nxt].key, key) < 0) {
                    cur = nxt;
                } else {
                    break;
                }
            }
            update[lvl] = cur;
        }

        const cand = _.nodes.items[cur].forward[0];
        if (cand != SK_NONE && _.cmp(_.nodes.items[cand].key, key) == 0) {
            _.nodes.items[cand].value = value;
            return;
        }

        const new_lvl = _.randomLevel();
        if (new_lvl > _.level) {
            let l = _.level;
            while (l < new_lvl) : (l += 1) {
                update[l] = 0;
            }
            _.level = new_lvl;
        }

        const new_idx = try _.allocNode(key, value, new_lvl);
        let l: usize = 0;
        while (l < new_lvl) : (l += 1) {
            _.nodes.items[new_idx].forward[l] = _.nodes.items[update[l]].forward[l];
            _.nodes.items[update[l]].forward[l] = new_idx;
        }
        _.count += 1;
    }

    /// Delete `key` in O(log N) expected time. Returns true if key existed.
    pub fn delete(*_, key: K): bool {
        let update: [SK_MAX_LEVEL]usize = [0; SK_MAX_LEVEL];
        let cur: usize = 0;
        let lvl = _.level;
        while (lvl > 0) {
            lvl -= 1;
            while (_.nodes.items[cur].forward[lvl] != SK_NONE) {
                const nxt = _.nodes.items[cur].forward[lvl];
                if (_.cmp(_.nodes.items[nxt].key, key) < 0) {
                    cur = nxt;
                } else {
                    break;
                }
            }
            update[lvl] = cur;
        }

        const target = _.nodes.items[cur].forward[0];
        if (target == SK_NONE || _.cmp(_.nodes.items[target].key, key) != 0) {
            return false;
        }

        let l: usize = 0;
        while (l < _.level) : (l += 1) {
            if (_.nodes.items[update[l]].forward[l] != target) break;
            _.nodes.items[update[l]].forward[l] = _.nodes.items[target].forward[l];
        }
        _.free_list.push(target) catch {};
        while (_.level > 1 && _.nodes.items[0].forward[_.level - 1] == SK_NONE) {
            _.level -= 1;
        }
        _.count -= 1;
        return true;
    }

    /// Return the smallest key in O(1), or null if empty.
    pub fn minKey(): K? {
        const first = _.nodes.items[0].forward[0];
        if (first == SK_NONE) return null;
        return _.nodes.items[first].key;
    }

    /// Return all entries with `low <= key <= high` in ascending order.
    pub fn range(allocator: std.mem.Allocator, low: K, high: K): ([]SkipListEntry<K, V>)! {
        let out = ManagedVec<SkipListEntry<K, V> >.init(allocator);
        let cur: usize = 0;
        let lvl = _.level;
        while (lvl > 0) {
            lvl -= 1;
            while (_.nodes.items[cur].forward[lvl] != SK_NONE) {
                const nxt = _.nodes.items[cur].forward[lvl];
                if (_.cmp(_.nodes.items[nxt].key, low) < 0) {
                    cur = nxt;
                } else {
                    break;
                }
            }
        }
        let iter = _.nodes.items[cur].forward[0];
        while (iter != SK_NONE && _.cmp(_.nodes.items[iter].key, high) <= 0) {
            try out.push(SkipListEntry<K, V>{
                key: _.nodes.items[iter].key,
                value: _.nodes.items[iter].value,
            });
            iter = _.nodes.items[iter].forward[0];
        }
        return try out.toOwnedSlice();
    }

    /// Clear all entries retaining arena memory.
    pub fn clear(*_)! {
        _.nodes.clearRetainingCapacity();
        _.free_list.clearRetainingCapacity();
        try _.nodes.push(SkipNode<K, V>{ level: SK_MAX_LEVEL });
        _.level = 1;
        _.count = 0;
    }
}
