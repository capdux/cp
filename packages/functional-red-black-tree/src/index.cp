// Source: npm/functional-red-black-tree@1.0.1 (https://github.com/mikolalysenko/functional-red-black-tree, MIT) | Upstream LOC: 996 -> CP LOC: 1277 (128.2%)

const std = @import("std");

/// Red node color constant (`RED = 0`).
pub const RED: u8 = 0;

/// Black node color constant (`BLACK = 1`).
pub const BLACK: u8 = 1;

/// Errors returned by persistent Red-Black Tree operations.
pub const RBTreeError = error{
    EmptyNode,
    OutOfMemory,
};

/// Default comparison function for ordered scalar keys (`i32`, `i64`, `usize`, `f64`, etc.).
/// Mirrors `defaultCompare(a, b)` in `rbtree.js`.
pub fn defaultCompare(comptime K: type, a: K, b: K) -> i32 {
    if (a < b) {
        return -1;
    }
    if (a > b) {
        return 1;
    }
    return 0;
}

/// Lexicographical comparison function for `[]const u8` string keys.
pub fn defaultCompareStrings(a: []const u8, b: []const u8) -> i32 {
    return switch (std.mem.order(u8, a, b)) {
        .lt => -1,
        .eq => 0,
        .gt => 1,
    };
}

/// Persistent Red-Black Tree node storing color, key, value, child pointers, and subtree size.
/// Mirrors `RBNode(color, key, value, left, right, count)` in `rbtree.js`.
pub struct RBNode<K, V> {
    pub _color: u8,
    pub key: K,
    pub value: V,
    pub left: (*RBNode<K, V>)?,
    pub right: (*RBNode<K, V>)?,
    pub _count: usize,

    /// Allocate a new `RBNode` on `allocator`.
    pub static fn create(
        allocator: std.mem.Allocator,
        color: u8,
        k: K,
        v: V,
        left_child: (*RBNode<K, V>)?,
        right_child: (*RBNode<K, V>)?,
        cnt: usize,
    ) -> !*RBNode<K, V> {
        let ptr = try allocator.create(@This());
        ptr.* = RBNode<K, V>{
            ._color = color,
            .key = k,
            .value = v,
            .left = left_child,
            .right = right_child,
            ._count = cnt,
        };
        return ptr;
    }

    /// Shallow-clone an existing `RBNode` (mirrors `cloneNode(node)`).
    pub static fn cloneNode(allocator: std.mem.Allocator, src: *RBNode<K, V>) -> !*RBNode<K, V> {
        return RBNode<K, V>.create(
            allocator,
            src._color,
            src.key,
            src.value,
            src.left,
            src.right,
            src._count,
        );
    }

    /// Clone an existing `RBNode` with a new color (mirrors `repaint(color, node)`).
    pub static fn repaint(allocator: std.mem.Allocator, color: u8, src: *RBNode<K, V>) -> !*RBNode<K, V> {
        return RBNode<K, V>.create(
            allocator,
            color,
            src.key,
            src.value,
            src.left,
            src.right,
            src._count,
        );
    }

    /// Recompute `_count` from left and right subtree counts (mirrors `recount(node)`).
    pub static fn recount(target: *RBNode<K, V>) {
        let left_cnt: usize = 0;
        if (l := target.left) {
            left_cnt = l._count;
        }
        let right_cnt: usize = 0;
        if (r := target.right) {
            right_cnt = r._count;
        }
        target._count = 1 + left_cnt + right_cnt;
    }

    /// Copy all fields of `src` into `dst` (mirrors `swapNode(n, v)`).
    pub static fn swapNode(dst: *RBNode<K, V>, src: *RBNode<K, V>) {
        dst.key = src.key;
        dst.value = src.value;
        dst.left = src.left;
        dst.right = src.right;
        dst._color = src._color;
        dst._count = src._count;
    }
}

/// Visit all nodes in-order (mirrors `doVisitFull(visit, node)`).
fn doVisitFull(
    comptime K: type,
    comptime V: type,
    ctx: *anyopaque?,
    visit: *const fn (*anyopaque?, K, V) -> bool,
    cur: *RBNode<K, V>,
) -> bool {
    if (l := cur.left) {
        if (doVisitFull(K, V, ctx, visit, l)) return true;
    }
    if (visit(ctx, cur.key, cur.value)) return true;
    if (r := cur.right) {
        return doVisitFull(K, V, ctx, visit, r);
    }
    return false;
}

/// Visit all nodes with `key >= lo` in-order (mirrors `doVisitHalf(lo, compare, visit, node)`).
fn doVisitHalf(
    comptime K: type,
    comptime V: type,
    lo: K,
    cmp: *const fn (K, K) -> i32,
    ctx: *anyopaque?,
    visit: *const fn (*anyopaque?, K, V) -> bool,
    cur: *RBNode<K, V>,
) -> bool {
    const l_cmp = cmp(lo, cur.key);
    if (l_cmp <= 0) {
        if (left_n := cur.left) {
            if (doVisitHalf(K, V, lo, cmp, ctx, visit, left_n)) return true;
        }
        if (visit(ctx, cur.key, cur.value)) return true;
    }
    if (right_n := cur.right) {
        return doVisitHalf(K, V, lo, cmp, ctx, visit, right_n);
    }
    return false;
}

/// Visit all nodes with `lo <= key < hi` in-order (mirrors `doVisit(lo, hi, compare, visit, node)`).
fn doVisitRange(
    comptime K: type,
    comptime V: type,
    lo: K,
    hi: K,
    cmp: *const fn (K, K) -> i32,
    ctx: *anyopaque?,
    visit: *const fn (*anyopaque?, K, V) -> bool,
    cur: *RBNode<K, V>,
) -> bool {
    const l_cmp = cmp(lo, cur.key);
    const h_cmp = cmp(hi, cur.key);
    if (l_cmp <= 0) {
        if (left_n := cur.left) {
            if (doVisitRange(K, V, lo, hi, cmp, ctx, visit, left_n)) return true;
        }
        if (h_cmp > 0) {
            if (visit(ctx, cur.key, cur.value)) return true;
        }
    }
    if (h_cmp > 0) {
        if (right_n := cur.right) {
            return doVisitRange(K, V, lo, hi, cmp, ctx, visit, right_n);
        }
    }
    return false;
}

/// Fix up a double-black node in a cloned path stack during persistent removal.
/// Mirrors `fixDoubleBlack(stack)` in `rbtree.js` (lines 535-725).
fn fixDoubleBlack(
    comptime K: type,
    comptime V: type,
    node_alloc: std.mem.Allocator,
    stack_alloc: std.mem.Allocator,
    stack: *std.ArrayListUnmanaged(*RBNode<K, V>),
) -> !void {
    let i: i64 = @as(i64, @intCast(stack.items.len)) - 1;
    while (i >= 0) {
        const iu: usize = @as(usize, @intCast(i));
        let n = stack.items[iu];
        if (i == 0) {
            n._color = BLACK;
            return;
        }
        let p = stack.items[iu - 1];
        if (p.left != null and p.left.? == n) {
            // Left child
            let s = p.right.?;
            if (s.right != null and s.right.?._color == RED) {
                // Case 1: right sibling child red
                s = try RBNode<K, V>.cloneNode(node_alloc, s);
                p.right = s;
                let z = try RBNode<K, V>.cloneNode(node_alloc, s.right.?);
                s.right = z;
                p.right = s.left;
                s.left = p;
                s.right = z;
                s._color = p._color;
                n._color = BLACK;
                p._color = BLACK;
                z._color = BLACK;
                RBNode<K, V>.recount(p);
                RBNode<K, V>.recount(s);
                if (i > 1) {
                    let pp = stack.items[iu - 2];
                    if (pp.left != null and pp.left.? == p) {
                        pp.left = s;
                    } else {
                        pp.right = s;
                    }
                }
                stack.items[iu - 1] = s;
                return;
            } else if (s.left != null and s.left.?._color == RED) {
                // Case 1: left sibling child red
                s = try RBNode<K, V>.cloneNode(node_alloc, s);
                p.right = s;
                let z = try RBNode<K, V>.cloneNode(node_alloc, s.left.?);
                s.left = z;
                p.right = z.left;
                s.left = z.right;
                z.left = p;
                z.right = s;
                z._color = p._color;
                p._color = BLACK;
                s._color = BLACK;
                n._color = BLACK;
                RBNode<K, V>.recount(p);
                RBNode<K, V>.recount(s);
                RBNode<K, V>.recount(z);
                if (i > 1) {
                    let pp = stack.items[iu - 2];
                    if (pp.left != null and pp.left.? == p) {
                        pp.left = z;
                    } else {
                        pp.right = z;
                    }
                }
                stack.items[iu - 1] = z;
                return;
            }
            if (s._color == BLACK) {
                if (p._color == RED) {
                    // Case 2: black sibling, red parent
                    p._color = BLACK;
                    p.right = try RBNode<K, V>.repaint(node_alloc, RED, s);
                    return;
                } else {
                    // Case 2: black sibling, black parent
                    p.right = try RBNode<K, V>.repaint(node_alloc, RED, s);
                    i -= 1;
                    continue;
                }
            } else {
                // Case 3: red sibling
                s = try RBNode<K, V>.cloneNode(node_alloc, s);
                p.right = s.left;
                s.left = p;
                s._color = p._color;
                p._color = RED;
                RBNode<K, V>.recount(p);
                RBNode<K, V>.recount(s);
                if (i > 1) {
                    let pp = stack.items[iu - 2];
                    if (pp.left != null and pp.left.? == p) {
                        pp.left = s;
                    } else {
                        pp.right = s;
                    }
                }
                stack.items[iu - 1] = s;
                stack.items[iu] = p;
                if (iu + 1 < stack.items.len) {
                    stack.items[iu + 1] = n;
                } else {
                    try stack.append(stack_alloc, n);
                }
                i = i + 2;
            }
        } else {
            // Right child
            let s = p.left.?;
            if (s.left != null and s.left.?._color == RED) {
                // Case 1: left sibling child red
                s = try RBNode<K, V>.cloneNode(node_alloc, s);
                p.left = s;
                let z = try RBNode<K, V>.cloneNode(node_alloc, s.left.?);
                s.left = z;
                p.left = s.right;
                s.right = p;
                s.left = z;
                s._color = p._color;
                n._color = BLACK;
                p._color = BLACK;
                z._color = BLACK;
                RBNode<K, V>.recount(p);
                RBNode<K, V>.recount(s);
                if (i > 1) {
                    let pp = stack.items[iu - 2];
                    if (pp.right != null and pp.right.? == p) {
                        pp.right = s;
                    } else {
                        pp.left = s;
                    }
                }
                stack.items[iu - 1] = s;
                return;
            } else if (s.right != null and s.right.?._color == RED) {
                // Case 1: right sibling child red
                s = try RBNode<K, V>.cloneNode(node_alloc, s);
                p.left = s;
                let z = try RBNode<K, V>.cloneNode(node_alloc, s.right.?);
                s.right = z;
                p.left = z.right;
                s.right = z.left;
                z.right = p;
                z.left = s;
                z._color = p._color;
                p._color = BLACK;
                s._color = BLACK;
                n._color = BLACK;
                RBNode<K, V>.recount(p);
                RBNode<K, V>.recount(s);
                RBNode<K, V>.recount(z);
                if (i > 1) {
                    let pp = stack.items[iu - 2];
                    if (pp.right != null and pp.right.? == p) {
                        pp.right = z;
                    } else {
                        pp.left = z;
                    }
                }
                stack.items[iu - 1] = z;
                return;
            }
            if (s._color == BLACK) {
                if (p._color == RED) {
                    // Case 2: black sibling, red parent
                    p._color = BLACK;
                    p.left = try RBNode<K, V>.repaint(node_alloc, RED, s);
                    return;
                } else {
                    // Case 2: black sibling, black parent
                    p.left = try RBNode<K, V>.repaint(node_alloc, RED, s);
                    i -= 1;
                    continue;
                }
            } else {
                // Case 3: red sibling
                s = try RBNode<K, V>.cloneNode(node_alloc, s);
                p.left = s.right;
                s.right = p;
                s._color = p._color;
                p._color = RED;
                RBNode<K, V>.recount(p);
                RBNode<K, V>.recount(s);
                if (i > 1) {
                    let pp = stack.items[iu - 2];
                    if (pp.right != null and pp.right.? == p) {
                        pp.right = s;
                    } else {
                        pp.left = s;
                    }
                }
                stack.items[iu - 1] = s;
                stack.items[iu] = p;
                if (iu + 1 < stack.items.len) {
                    stack.items[iu + 1] = n;
                } else {
                    try stack.append(stack_alloc, n);
                }
                i = i + 2;
            }
        }
        i -= 1;
    }
}

/// Fully persistent balanced Red-Black Tree (1:1 port of `RedBlackTree` in `rbtree.js`).
/// Pass an `ArenaAllocator` as `allocator` when keeping multiple historical tree versions
/// so shared persistent nodes can be reclaimed cleanly in bulk.
pub struct RedBlackTree<K, V> {
    pub allocator: std.mem.Allocator,
    pub _compare: *const fn (K, K) -> i32,
    pub root: (*RBNode<K, V>)?,

    /// Default scalar comparator bound to key type `K`.
    pub static fn defaultCmp(a: K, b: K) -> i32 {
        return defaultCompare(K, a, b);
    }

    /// Construct a `RedBlackTree` with an explicit allocator, comparator, and root node.
    pub static fn init(
        allocator: std.mem.Allocator,
        compare_fn: *const fn (K, K) -> i32,
        root_node: (*RBNode<K, V>)?,
    ) -> RedBlackTree<K, V> {
        return RedBlackTree<K, V>{
            .allocator = allocator,
            ._compare = compare_fn,
            .root = root_node,
        };
    }

    /// Build an empty persistent `RedBlackTree` (mirrors `createRBTree(compare)`).
    pub static fn create(
        allocator: std.mem.Allocator,
        compare_fn: (*const fn (K, K) -> i32)?,
    ) -> RedBlackTree<K, V> {
        const cmp = compare_fn orelse &RedBlackTree<K, V>.defaultCmp;
        return RedBlackTree<K, V>.init(allocator, cmp, null);
    }

    /// Returns the number of nodes in the tree (mirrors `tree.length`).
    pub fn length() -> usize {
        if (r := _.root) {
            return r._count;
        }
        return 0;
    }

    /// Collect all keys in sorted order into an owned slice (mirrors `tree.keys`).
    pub fn keys(out_alloc: std.mem.Allocator) -> ![]K {
        let out: std.ArrayListUnmanaged(K) = .{};
        errdefer out.deinit(out_alloc);
        let it = try _.begin(out_alloc);
        defer it.deinit();
        while (it.valid()) {
            try out.append(out_alloc, it.key().?);
            try it.next();
        }
        return try out.toOwnedSlice(out_alloc);
    }

    /// Collect all values in key-sorted order into an owned slice (mirrors `tree.values`).
    pub fn values(out_alloc: std.mem.Allocator) -> ![]V {
        let out: std.ArrayListUnmanaged(V) = .{};
        errdefer out.deinit(out_alloc);
        let it = try _.begin(out_alloc);
        defer it.deinit();
        while (it.valid()) {
            try out.append(out_alloc, it.value().?);
            try it.next();
        }
        return try out.toOwnedSlice(out_alloc);
    }

    /// Insert a new `(k, v)` pair and return a new persistent `RedBlackTree` without mutating this tree.
    /// Mirrors `RedBlackTree.prototype.insert(key, value)` (lines 67-229).
    pub fn insert(k: K, v: V) -> !RedBlackTree<K, V> {
        const cmp = _._compare;
        const alloc = _.allocator;

        let n_stack: std.ArrayListUnmanaged(*RBNode<K, V>) = .{};
        defer n_stack.deinit(alloc);
        let d_stack: std.ArrayListUnmanaged(i32) = .{};
        defer d_stack.deinit(alloc);

        // Find point to insert new node at
        let cur = _.root;
        while (node_ptr := cur) {
            const d = cmp(k, node_ptr.key);
            try n_stack.append(alloc, node_ptr);
            try d_stack.append(alloc, d);
            if (d <= 0) {
                cur = node_ptr.left;
            } else {
                cur = node_ptr.right;
            }
        }

        // Rebuild path to leaf node
        const leaf = try RBNode<K, V>.create(alloc, RED, k, v, null, null, 1);
        try n_stack.append(alloc, leaf);

        let s_rebuild: i64 = @as(i64, @intCast(n_stack.items.len)) - 2;
        while (s_rebuild >= 0) {
            const su: usize = @as(usize, @intCast(s_rebuild));
            const orig = n_stack.items[su];
            if (d_stack.items[su] <= 0) {
                n_stack.items[su] = try RBNode<K, V>.create(
                    alloc,
                    orig._color,
                    orig.key,
                    orig.value,
                    n_stack.items[su + 1],
                    orig.right,
                    orig._count + 1,
                );
            } else {
                n_stack.items[su] = try RBNode<K, V>.create(
                    alloc,
                    orig._color,
                    orig.key,
                    orig.value,
                    orig.left,
                    n_stack.items[su + 1],
                    orig._count + 1,
                );
            }
            s_rebuild -= 1;
        }

        // Rebalance tree using rotations
        let s: i64 = @as(i64, @intCast(n_stack.items.len)) - 1;
        while (s > 1) {
            const su: usize = @as(usize, @intCast(s));
            let p = n_stack.items[su - 1];
            let n = n_stack.items[su];
            if (p._color == BLACK or n._color == BLACK) {
                break;
            }
            let pp = n_stack.items[su - 2];
            if (pp.left != null and pp.left.? == p) {
                if (p.left != null and p.left.? == n) {
                    const y = pp.right;
                    if (y != null and y.?._color == RED) {
                        // LLr
                        p._color = BLACK;
                        pp.right = try RBNode<K, V>.repaint(alloc, BLACK, y.?);
                        pp._color = RED;
                        s -= 1;
                    } else {
                        // LLb
                        pp._color = RED;
                        pp.left = p.right;
                        p._color = BLACK;
                        p.right = pp;
                        n_stack.items[su - 2] = p;
                        n_stack.items[su - 1] = n;
                        RBNode<K, V>.recount(pp);
                        RBNode<K, V>.recount(p);
                        if (s >= 3) {
                            let ppp = n_stack.items[su - 3];
                            if (ppp.left != null and ppp.left.? == pp) {
                                ppp.left = p;
                            } else {
                                ppp.right = p;
                            }
                        }
                        break;
                    }
                } else {
                    const y = pp.right;
                    if (y != null and y.?._color == RED) {
                        // LRr
                        p._color = BLACK;
                        pp.right = try RBNode<K, V>.repaint(alloc, BLACK, y.?);
                        pp._color = RED;
                        s -= 1;
                    } else {
                        // LRb
                        p.right = n.left;
                        pp._color = RED;
                        pp.left = n.right;
                        n._color = BLACK;
                        n.left = p;
                        n.right = pp;
                        n_stack.items[su - 2] = n;
                        n_stack.items[su - 1] = p;
                        RBNode<K, V>.recount(pp);
                        RBNode<K, V>.recount(p);
                        RBNode<K, V>.recount(n);
                        if (s >= 3) {
                            let ppp = n_stack.items[su - 3];
                            if (ppp.left != null and ppp.left.? == pp) {
                                ppp.left = n;
                            } else {
                                ppp.right = n;
                            }
                        }
                        break;
                    }
                }
            } else {
                if (p.right != null and p.right.? == n) {
                    const y = pp.left;
                    if (y != null and y.?._color == RED) {
                        // RRr
                        p._color = BLACK;
                        pp.left = try RBNode<K, V>.repaint(alloc, BLACK, y.?);
                        pp._color = RED;
                        s -= 1;
                    } else {
                        // RRb
                        pp._color = RED;
                        pp.right = p.left;
                        p._color = BLACK;
                        p.left = pp;
                        n_stack.items[su - 2] = p;
                        n_stack.items[su - 1] = n;
                        RBNode<K, V>.recount(pp);
                        RBNode<K, V>.recount(p);
                        if (s >= 3) {
                            let ppp = n_stack.items[su - 3];
                            if (ppp.right != null and ppp.right.? == pp) {
                                ppp.right = p;
                            } else {
                                ppp.left = p;
                            }
                        }
                        break;
                    }
                } else {
                    const y = pp.left;
                    if (y != null and y.?._color == RED) {
                        // RLr
                        p._color = BLACK;
                        pp.left = try RBNode<K, V>.repaint(alloc, BLACK, y.?);
                        pp._color = RED;
                        s -= 1;
                    } else {
                        // RLb
                        p.left = n.right;
                        pp._color = RED;
                        pp.right = n.left;
                        n._color = BLACK;
                        n.right = p;
                        n.left = pp;
                        n_stack.items[su - 2] = n;
                        n_stack.items[su - 1] = p;
                        RBNode<K, V>.recount(pp);
                        RBNode<K, V>.recount(p);
                        RBNode<K, V>.recount(n);
                        if (s >= 3) {
                            let ppp = n_stack.items[su - 3];
                            if (ppp.right != null and ppp.right.? == pp) {
                                ppp.right = n;
                            } else {
                                ppp.left = n;
                            }
                        }
                        break;
                    }
                }
            }
            s -= 1;
        }

        // Return new tree with black root
        let new_root = n_stack.items[0];
        new_root._color = BLACK;
        return RedBlackTree<K, V>.init(alloc, cmp, new_root);
    }

    /// Visit all nodes in-order; stops early if `visit` returns `true` (mirrors `forEach(visit)`).
    pub fn forEach(ctx: *anyopaque?, visit: *const fn (*anyopaque?, K, V) -> bool) -> bool {
        if (r := _.root) {
            return doVisitFull(K, V, ctx, visit, r);
        }
        return false;
    }

    /// Visit all nodes with `key >= lo` in-order; stops early if `visit` returns `true` (mirrors `forEach(visit, lo)`).
    pub fn forEachFrom(ctx: *anyopaque?, visit: *const fn (*anyopaque?, K, V) -> bool, lo: K) -> bool {
        if (r := _.root) {
            return doVisitHalf(K, V, lo, _._compare, ctx, visit, r);
        }
        return false;
    }

    /// Visit all nodes with `lo <= key < hi` in-order; stops early if `visit` returns `true` (mirrors `forEach(visit, lo, hi)`).
    pub fn forEachRange(ctx: *anyopaque?, visit: *const fn (*anyopaque?, K, V) -> bool, lo: K, hi: K) -> bool {
        if (r := _.root) {
            if (_._compare(lo, hi) >= 0) {
                return false;
            }
            return doVisitRange(K, V, lo, hi, _._compare, ctx, visit, r);
        }
        return false;
    }

    /// Return an iterator positioned at the first (smallest) element in the tree (mirrors `tree.begin`).
    pub fn begin(stack_alloc: std.mem.Allocator) -> !RedBlackTreeIterator<K, V> {
        let stack: std.ArrayListUnmanaged(*RBNode<K, V>) = .{};
        errdefer stack.deinit(stack_alloc);
        let cur = _.root;
        while (n := cur) {
            try stack.append(stack_alloc, n);
            cur = n.left;
        }
        return RedBlackTreeIterator<K, V>.init(_, stack_alloc, stack);
    }

    /// Return an iterator positioned at the last (largest) element in the tree (mirrors `tree.end`).
    pub fn end(stack_alloc: std.mem.Allocator) -> !RedBlackTreeIterator<K, V> {
        let stack: std.ArrayListUnmanaged(*RBNode<K, V>) = .{};
        errdefer stack.deinit(stack_alloc);
        let cur = _.root;
        while (n := cur) {
            try stack.append(stack_alloc, n);
            cur = n.right;
        }
        return RedBlackTreeIterator<K, V>.init(_, stack_alloc, stack);
    }

    /// Return an iterator positioned at the `idx`-th element in sorted order (mirrors `tree.at(idx)`).
    pub fn at(stack_alloc: std.mem.Allocator, idx_in: i64) -> !RedBlackTreeIterator<K, V> {
        let stack: std.ArrayListUnmanaged(*RBNode<K, V>) = .{};
        errdefer stack.deinit(stack_alloc);
        if (idx_in < 0 or _.root == null) {
            return RedBlackTreeIterator<K, V>.init(_, stack_alloc, stack);
        }
        let idx: usize = @as(usize, @intCast(idx_in));
        let n = _.root.?;
        while (true) {
            try stack.append(stack_alloc, n);
            if (l := n.left) {
                if (idx < l._count) {
                    n = l;
                    continue;
                }
                idx -= l._count;
            }
            if (idx == 0) {
                return RedBlackTreeIterator<K, V>.init(_, stack_alloc, stack);
            }
            idx -= 1;
            if (r := n.right) {
                if (idx >= r._count) {
                    break;
                }
                n = r;
            } else {
                break;
            }
        }
        stack.clearRetainingCapacity();
        return RedBlackTreeIterator<K, V>.init(_, stack_alloc, stack);
    }

    /// Find the first item with key `>= k` (mirrors `tree.ge(key)`).
    pub fn ge(stack_alloc: std.mem.Allocator, k: K) -> !RedBlackTreeIterator<K, V> {
        const cmp = _._compare;
        let stack: std.ArrayListUnmanaged(*RBNode<K, V>) = .{};
        errdefer stack.deinit(stack_alloc);
        let cur = _.root;
        let last_ptr: usize = 0;
        while (n := cur) {
            const d = cmp(k, n.key);
            try stack.append(stack_alloc, n);
            if (d <= 0) {
                last_ptr = stack.items.len;
            }
            if (d <= 0) {
                cur = n.left;
            } else {
                cur = n.right;
            }
        }
        stack.shrinkRetainingCapacity(last_ptr);
        return RedBlackTreeIterator<K, V>.init(_, stack_alloc, stack);
    }

    /// Find the first item with key `> k` (mirrors `tree.gt(key)`).
    pub fn gt(stack_alloc: std.mem.Allocator, k: K) -> !RedBlackTreeIterator<K, V> {
        const cmp = _._compare;
        let stack: std.ArrayListUnmanaged(*RBNode<K, V>) = .{};
        errdefer stack.deinit(stack_alloc);
        let cur = _.root;
        let last_ptr: usize = 0;
        while (n := cur) {
            const d = cmp(k, n.key);
            try stack.append(stack_alloc, n);
            if (d < 0) {
                last_ptr = stack.items.len;
            }
            if (d < 0) {
                cur = n.left;
            } else {
                cur = n.right;
            }
        }
        stack.shrinkRetainingCapacity(last_ptr);
        return RedBlackTreeIterator<K, V>.init(_, stack_alloc, stack);
    }

    /// Find the last item with key `< k` (mirrors `tree.lt(key)`).
    pub fn lt(stack_alloc: std.mem.Allocator, k: K) -> !RedBlackTreeIterator<K, V> {
        const cmp = _._compare;
        let stack: std.ArrayListUnmanaged(*RBNode<K, V>) = .{};
        errdefer stack.deinit(stack_alloc);
        let cur = _.root;
        let last_ptr: usize = 0;
        while (n := cur) {
            const d = cmp(k, n.key);
            try stack.append(stack_alloc, n);
            if (d > 0) {
                last_ptr = stack.items.len;
            }
            if (d <= 0) {
                cur = n.left;
            } else {
                cur = n.right;
            }
        }
        stack.shrinkRetainingCapacity(last_ptr);
        return RedBlackTreeIterator<K, V>.init(_, stack_alloc, stack);
    }

    /// Find the last item with key `<= k` (mirrors `tree.le(key)`).
    pub fn le(stack_alloc: std.mem.Allocator, k: K) -> !RedBlackTreeIterator<K, V> {
        const cmp = _._compare;
        let stack: std.ArrayListUnmanaged(*RBNode<K, V>) = .{};
        errdefer stack.deinit(stack_alloc);
        let cur = _.root;
        let last_ptr: usize = 0;
        while (n := cur) {
            const d = cmp(k, n.key);
            try stack.append(stack_alloc, n);
            if (d >= 0) {
                last_ptr = stack.items.len;
            }
            if (d < 0) {
                cur = n.left;
            } else {
                cur = n.right;
            }
        }
        stack.shrinkRetainingCapacity(last_ptr);
        return RedBlackTreeIterator<K, V>.init(_, stack_alloc, stack);
    }

    /// Find an iterator pointing to `k` if it exists, or an invalid iterator otherwise (mirrors `tree.find(key)`).
    pub fn find(stack_alloc: std.mem.Allocator, k: K) -> !RedBlackTreeIterator<K, V> {
        const cmp = _._compare;
        let stack: std.ArrayListUnmanaged(*RBNode<K, V>) = .{};
        errdefer stack.deinit(stack_alloc);
        let cur = _.root;
        while (n := cur) {
            const d = cmp(k, n.key);
            try stack.append(stack_alloc, n);
            if (d == 0) {
                return RedBlackTreeIterator<K, V>.init(_, stack_alloc, stack);
            }
            if (d <= 0) {
                cur = n.left;
            } else {
                cur = n.right;
            }
        }
        stack.clearRetainingCapacity();
        return RedBlackTreeIterator<K, V>.init(_, stack_alloc, stack);
    }

    /// Remove the first item matching `k` and return a new persistent tree (mirrors `tree.remove(key)`).
    pub fn remove(k: K) -> !RedBlackTree<K, V> {
        let iter = try _.find(_.allocator, k);
        defer iter.deinit();
        if (iter.valid()) {
            return iter.remove();
        }
        return _;
    }

    /// Look up the value associated with `k`, returning `null` if not found (mirrors `tree.get(key)`).
    pub fn get(k: K) -> V? {
        const cmp = _._compare;
        let cur = _.root;
        while (n := cur) {
            const d = cmp(k, n.key);
            if (d == 0) {
                return n.value;
            }
            if (d <= 0) {
                cur = n.left;
            } else {
                cur = n.right;
            }
        }
        return null;
    }
}

/// Bidirectional persistent iterator over a `RedBlackTree` (1:1 port of `RedBlackTreeIterator` in `rbtree.js`).
pub struct RedBlackTreeIterator<K, V> {
    pub tree: RedBlackTree<K, V>,
    pub stack_allocator: std.mem.Allocator,
    pub _stack: std.ArrayListUnmanaged(*RBNode<K, V>),

    pub static fn init(
        t: RedBlackTree<K, V>,
        stack_alloc: std.mem.Allocator,
        stack: std.ArrayListUnmanaged(*RBNode<K, V>),
    ) -> RedBlackTreeIterator<K, V> {
        return RedBlackTreeIterator<K, V>{
            .tree = t,
            .stack_allocator = stack_alloc,
            ._stack = stack,
        };
    }

    /// Release the iterator's internal traversal stack.
    pub fn deinit(*_) {
        _._stack.deinit(_.stack_allocator);
    }

    /// Returns `true` if the iterator currently points to a valid node (mirrors `iter.valid`).
    pub fn valid() -> bool {
        return _._stack.items.len > 0;
    }

    /// Returns the current `RBNode` pointer, or `null` if invalid (mirrors `iter.node`).
    pub fn node() -> (*RBNode<K, V>)? {
        if (_._stack.items.len > 0) {
            return _._stack.items[_._stack.items.len - 1];
        }
        return null;
    }

    /// Makes an independent copy of this iterator (mirrors `iter.clone()`).
    pub fn clone() -> !RedBlackTreeIterator<K, V> {
        let copy_stack: std.ArrayListUnmanaged(*RBNode<K, V>) = .{};
        errdefer copy_stack.deinit(_.stack_allocator);
        try copy_stack.appendSlice(_.stack_allocator, _._stack.items);
        return RedBlackTreeIterator<K, V>.init(_.tree, _.stack_allocator, copy_stack);
    }

    /// Removes the item at this iterator from the tree and returns a new persistent `RedBlackTree`.
    /// Mirrors `RedBlackTreeIterator.prototype.remove()` (lines 728-828).
    pub fn remove() -> !RedBlackTree<K, V> {
        const stack = _._stack.items;
        if (stack.len == 0) {
            return _.tree;
        }
        const alloc = _.tree.allocator;
        let cstack: std.ArrayListUnmanaged(*RBNode<K, V>) = .{};
        defer cstack.deinit(_.stack_allocator);
        try cstack.resize(_.stack_allocator, stack.len);

        // First copy path to node
        let n = stack[stack.len - 1];
        cstack.items[cstack.items.len - 1] = try RBNode<K, V>.create(
            alloc,
            n._color,
            n.key,
            n.value,
            n.left,
            n.right,
            n._count,
        );
        let ci: i64 = @as(i64, @intCast(stack.len)) - 2;
        while (ci >= 0) {
            const cu: usize = @as(usize, @intCast(ci));
            const cur = stack[cu];
            if (cur.left != null and cur.left.? == stack[cu + 1]) {
                cstack.items[cu] = try RBNode<K, V>.create(
                    alloc,
                    cur._color,
                    cur.key,
                    cur.value,
                    cstack.items[cu + 1],
                    cur.right,
                    cur._count,
                );
            } else {
                cstack.items[cu] = try RBNode<K, V>.create(
                    alloc,
                    cur._color,
                    cur.key,
                    cur.value,
                    cur.left,
                    cstack.items[cu + 1],
                    cur._count,
                );
            }
            ci -= 1;
        }

        // Get node
        n = cstack.items[cstack.items.len - 1];

        // If not leaf (has both children), swap with predecessor node
        if (n.left != null and n.right != null) {
            const split = cstack.items.len;
            n = n.left.?;
            while (r := n.right) {
                try cstack.append(_.stack_allocator, n);
                n = r;
            }
            // Copy path to leaf
            let v = cstack.items[split - 1];
            const swapped_leaf = try RBNode<K, V>.create(
                alloc,
                n._color,
                v.key,
                v.value,
                n.left,
                n.right,
                n._count,
            );
            try cstack.append(_.stack_allocator, swapped_leaf);
            v.key = n.key;
            v.value = n.value;

            // Fix up stack
            let si: i64 = @as(i64, @intCast(cstack.items.len)) - 2;
            const split_i: i64 = @as(i64, @intCast(split));
            while (si >= split_i) {
                const su: usize = @as(usize, @intCast(si));
                const orig = cstack.items[su];
                cstack.items[su] = try RBNode<K, V>.create(
                    alloc,
                    orig._color,
                    orig.key,
                    orig.value,
                    orig.left,
                    cstack.items[su + 1],
                    orig._count,
                );
                si -= 1;
            }
            cstack.items[split - 1].left = cstack.items[split];
        }

        // Remove leaf node
        n = cstack.items[cstack.items.len - 1];
        if (n._color == RED) {
            // Easy case: removing red leaf
            let p = cstack.items[cstack.items.len - 2];
            if (p.left != null and p.left.? == n) {
                p.left = null;
            } else if (p.right != null and p.right.? == n) {
                p.right = null;
            }
            * = cstack.pop();
            let k: usize = 0;
            while (k < cstack.items.len) {
                cstack.items[k]._count -= 1;
                k += 1;
            }
            return RedBlackTree<K, V>.init(alloc, _.tree._compare, cstack.items[0]);
        } else {
            if (n.left != null or n.right != null) {
                // Second easy case: single child black parent
                if (l := n.left) {
                    RBNode<K, V>.swapNode(n, l);
                } else if (r := n.right) {
                    RBNode<K, V>.swapNode(n, r);
                }
                // Child must be red, so repaint it black to balance color
                n._color = BLACK;
                let k: usize = 0;
                while (k + 1 < cstack.items.len) {
                    cstack.items[k]._count -= 1;
                    k += 1;
                }
                return RedBlackTree<K, V>.init(alloc, _.tree._compare, cstack.items[0]);
            } else if (cstack.items.len == 1) {
                // Third easy case: root
                return RedBlackTree<K, V>.init(alloc, _.tree._compare, null);
            } else {
                // Hard case: black leaf with no children
                let k: usize = 0;
                while (k < cstack.items.len) {
                    cstack.items[k]._count -= 1;
                    k += 1;
                }
                let parent = cstack.items[cstack.items.len - 2];
                try fixDoubleBlack(K, V, alloc, _.stack_allocator, &cstack);
                if (parent.left != null and parent.left.? == n) {
                    parent.left = null;
                } else {
                    parent.right = null;
                }
            }
        }
        return RedBlackTree<K, V>.init(alloc, _.tree._compare, cstack.items[0]);
    }

    /// Returns the key of the current node, or `null` if invalid (mirrors `iter.key`).
    pub fn key() -> K? {
        if (_._stack.items.len > 0) {
            return _._stack.items[_._stack.items.len - 1].key;
        }
        return null;
    }

    /// Returns the value of the current node, or `null` if invalid (mirrors `iter.value`).
    pub fn value() -> V? {
        if (_._stack.items.len > 0) {
            return _._stack.items[_._stack.items.len - 1].value;
        }
        return null;
    }

    /// Returns the 0-based sorted position of this iterator in the tree (mirrors `iter.index`).
    pub fn index() -> usize {
        let idx: usize = 0;
        const stack = _._stack.items;
        if (stack.len == 0) {
            if (r := _.tree.root) {
                return r._count;
            }
            return 0;
        } else if (l := stack[stack.len - 1].left) {
            idx = l._count;
        }
        let s: i64 = @as(i64, @intCast(stack.len)) - 2;
        while (s >= 0) {
            const su: usize = @as(usize, @intCast(s));
            if (stack[su].right != null and stack[su].right.? == stack[su + 1]) {
                idx += 1;
                if (l := stack[su].left) {
                    idx += l._count;
                }
            }
            s -= 1;
        }
        return idx;
    }

    /// Advances the iterator to the next element in sorted order (mirrors `iter.next()`).
    pub fn next(*_) -> !void {
        if (_._stack.items.len == 0) {
            return;
        }
        let n = _._stack.items[_._stack.items.len - 1];
        if (r := n.right) {
            let cur: (*RBNode<K, V>)? = r;
            while (c := cur) {
                try _._stack.append(_.stack_allocator, c);
                cur = c.left;
            }
        } else {
            * = _._stack.pop();
            while (_._stack.items.len > 0 and _._stack.items[_._stack.items.len - 1].right != null and _._stack.items[_._stack.items.len - 1].right.? == n) {
                n = _._stack.items[_._stack.items.len - 1];
                * = _._stack.pop();
            }
        }
    }

    /// Checks whether there is a next element after the current position (mirrors `iter.hasNext`).
    pub fn hasNext() -> bool {
        const stack = _._stack.items;
        if (stack.len == 0) {
            return false;
        }
        if (stack[stack.len - 1].right != null) {
            return true;
        }
        let s: usize = stack.len - 1;
        while (s > 0) {
            if (stack[s - 1].left != null and stack[s - 1].left.? == stack[s]) {
                return true;
            }
            s -= 1;
        }
        return false;
    }

    /// Return a new persistent `RedBlackTree` with the value at this iterator replaced by `new_val`.
    /// Mirrors `iter.update(value)` (lines 922-939).
    pub fn update(new_val: V) -> RBTreeError!RedBlackTree<K, V> {
        const stack = _._stack.items;
        if (stack.len == 0) {
            return RBTreeError.EmptyNode;
        }
        const alloc = _.tree.allocator;
        let cstack: std.ArrayListUnmanaged(*RBNode<K, V>) = .{};
        defer cstack.deinit(_.stack_allocator);
        try cstack.resize(_.stack_allocator, stack.len);

        const last = stack[stack.len - 1];
        cstack.items[cstack.items.len - 1] = try RBNode<K, V>.create(
            alloc,
            last._color,
            last.key,
            new_val,
            last.left,
            last.right,
            last._count,
        );
        let ci: i64 = @as(i64, @intCast(stack.len)) - 2;
        while (ci >= 0) {
            const cu: usize = @as(usize, @intCast(ci));
            const cur = stack[cu];
            if (cur.left != null and cur.left.? == stack[cu + 1]) {
                cstack.items[cu] = try RBNode<K, V>.create(
                    alloc,
                    cur._color,
                    cur.key,
                    cur.value,
                    cstack.items[cu + 1],
                    cur.right,
                    cur._count,
                );
            } else {
                cstack.items[cu] = try RBNode<K, V>.create(
                    alloc,
                    cur._color,
                    cur.key,
                    cur.value,
                    cur.left,
                    cstack.items[cu + 1],
                    cur._count,
                );
            }
            ci -= 1;
        }
        return RedBlackTree<K, V>.init(alloc, _.tree._compare, cstack.items[0]);
    }

    /// Moves the iterator backward one element in sorted order (mirrors `iter.prev()`).
    pub fn prev(*_) -> !void {
        if (_._stack.items.len == 0) {
            return;
        }
        let n = _._stack.items[_._stack.items.len - 1];
        if (l := n.left) {
            let cur: (*RBNode<K, V>)? = l;
            while (c := cur) {
                try _._stack.append(_.stack_allocator, c);
                cur = c.right;
            }
        } else {
            * = _._stack.pop();
            while (_._stack.items.len > 0 and _._stack.items[_._stack.items.len - 1].left != null and _._stack.items[_._stack.items.len - 1].left.? == n) {
                n = _._stack.items[_._stack.items.len - 1];
                * = _._stack.pop();
            }
        }
    }

    /// Checks whether there is a previous element before the current position (mirrors `iter.hasPrev`).
    pub fn hasPrev() -> bool {
        const stack = _._stack.items;
        if (stack.len == 0) {
            return false;
        }
        if (stack[stack.len - 1].left != null) {
            return true;
        }
        let s: usize = stack.len - 1;
        while (s > 0) {
            if (stack[s - 1].right != null and stack[s - 1].right.? == stack[s]) {
                return true;
            }
            s -= 1;
        }
        return false;
    }
}

/// Build an empty persistent `RedBlackTree` (mirrors `createRBTree(compare)` in `rbtree.js`).
/// When `compare_fn` is `null`, `RedBlackTree<K, V>.defaultCmp` is used.
pub fn createRBTree(
    comptime K: type,
    comptime V: type,
    allocator: std.mem.Allocator,
    compare_fn: (*const fn (K, K) -> i32)?,
) -> RedBlackTree<K, V> {
    return RedBlackTree<K, V>.create(allocator, compare_fn);
}
