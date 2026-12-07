// Type definitions for CP

export fn defaultCompare(comptime K: type, a: K, b: K): i32;
export fn defaultCompareStrings(a: &[]u8, b: &[]u8): i32;
export class RBNode {
    _color: u8,
    key: K,
    value: V,
    left: (&mut RBNode<K, V>)?,
    right: (&mut RBNode<K, V>)?,
    _count: usize,
    fn create(allocator: std.mem.Allocator, color: u8, k: K, v: V, left_child: (&mut RBNode<K, V>)?, right_child: (&mut RBNode<K, V>)?, cnt: usize): !&mut RBNode<K, V>;
    fn cloneNode(allocator: std.mem.Allocator, src: &mut RBNode<K, V>): !&mut RBNode<K, V>;
    fn repaint(allocator: std.mem.Allocator, color: u8, src: &mut RBNode<K, V>): !&mut RBNode<K, V>;
    fn recount(target: &mut RBNode<K, V>);
    fn swapNode(dst: &mut RBNode<K, V>, src: &mut RBNode<K, V>);
}

export fn doVisitFull(comptime K: type, comptime V: type, ctx: (&mut anyopaque)?, visit: &((&mut anyopaque)?, K, V) => bool, cur: &mut RBNode<K, V>): bool;
export fn doVisitHalf(comptime K: type, comptime V: type, lo: K, cmp: &(K, K) => i32, ctx: (&mut anyopaque)?, visit: &((&mut anyopaque)?, K, V) => bool, cur: &mut RBNode<K, V>): bool;
export fn doVisitRange(comptime K: type, comptime V: type, lo: K, hi: K, cmp: &(K, K) => i32, ctx: (&mut anyopaque)?, visit: &((&mut anyopaque)?, K, V) => bool, cur: &mut RBNode<K, V>): bool;
export fn fixDoubleBlack(comptime K: type, comptime V: type, node_alloc: std.mem.Allocator, stack_alloc: std.mem.Allocator, stack: &mut std.ArrayListUnmanaged(*RBNode<K, V>)): !void;
export class RedBlackTree {
    allocator: std.mem.Allocator,
    _compare: &(K, K) => i32,
    root: (&mut RBNode<K, V>)?,
    fn defaultCmp(a: K, b: K): i32;
    fn init(allocator: std.mem.Allocator, compare_fn: &(K, K) => i32, root_node: (&mut RBNode<K, V>)?): RedBlackTree<K, V>;
    fn create(allocator: std.mem.Allocator, compare_fn: (&(K, K) => i32)?): RedBlackTree<K, V>;
    fn length(): usize;
    fn keys(out_alloc: std.mem.Allocator): ![]K;
    fn values(out_alloc: std.mem.Allocator): ![]V;
    fn insert(k: K, v: V): !RedBlackTree<K, V>;
    fn forEach(ctx: (&mut anyopaque)?, visit: &((&mut anyopaque)?, K, V) => bool): bool;
    fn forEachFrom(ctx: (&mut anyopaque)?, visit: &((&mut anyopaque)?, K, V) => bool, lo: K): bool;
    fn forEachRange(ctx: (&mut anyopaque)?, visit: &((&mut anyopaque)?, K, V) => bool, lo: K, hi: K): bool;
    fn begin(stack_alloc: std.mem.Allocator): !RedBlackTreeIterator<K, V>;
    fn end(stack_alloc: std.mem.Allocator): !RedBlackTreeIterator<K, V>;
    fn at(stack_alloc: std.mem.Allocator, idx_in: i64): !RedBlackTreeIterator<K, V>;
    fn ge(stack_alloc: std.mem.Allocator, k: K): !RedBlackTreeIterator<K, V>;
    fn gt(stack_alloc: std.mem.Allocator, k: K): !RedBlackTreeIterator<K, V>;
    fn lt(stack_alloc: std.mem.Allocator, k: K): !RedBlackTreeIterator<K, V>;
    fn le(stack_alloc: std.mem.Allocator, k: K): !RedBlackTreeIterator<K, V>;
    fn find(stack_alloc: std.mem.Allocator, k: K): !RedBlackTreeIterator<K, V>;
    fn remove(k: K): !RedBlackTree<K, V>;
    fn get(k: K): V?;
}

export class RedBlackTreeIterator {
    tree: RedBlackTree<K, V>,
    stack_allocator: std.mem.Allocator,
    _stack: std.ArrayListUnmanaged(*RBNode<K, V>),
    fn init(t: RedBlackTree<K, V>, stack_alloc: std.mem.Allocator, stack: std.ArrayListUnmanaged(*RBNode<K, V>)): RedBlackTreeIterator<K, V>;
    fn deinit(_: auto);
    fn valid(): bool;
    fn node(): (&mut RBNode<K, V>)?;
    fn clone(): !RedBlackTreeIterator<K, V>;
    fn remove(): !RedBlackTree<K, V>;
    fn key(): K?;
    fn value(): V?;
    fn index(): usize;
    fn next(_: auto): !void;
    fn hasNext(): bool;
    fn update(new_val: V): RedBlackTree<K, V> ! RBTreeError;
    fn prev(_: auto): !void;
    fn hasPrev(): bool;
}

export fn createRBTree(comptime K: type, comptime V: type, allocator: std.mem.Allocator, compare_fn: (&(K, K) => i32)?): RedBlackTree<K, V>;
