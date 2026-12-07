# functional-red-black-tree@1.0.1 (Agent Quickref)

> A fully persistent balanced binary search tree (npm functional-red-black-tree@1.0.1 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "functional-red-black-tree";` | Full types: `src/index.d.cp`

## Functions
- `export fn defaultCompare(comptime K: type, a: K, b: K): i32;`
- `export fn defaultCompareStrings(a: &[]u8, b: &[]u8): i32;`
- `export fn doVisitFull(comptime K: type, comptime V: type, ctx: (&mut anyopaque)?, visit: &((&mut anyopaque)?, K, V) => bool, cur: &mut RBNode<K, V>): bool;`
- `export fn doVisitHalf(comptime K: type, comptime V: type, lo: K, cmp: &(K, K) => i32, ctx: (&mut anyopaque)?, visit: &((&mut anyopaque)?, K, V) => bool, cur: &mut RBNode<K, V>): bool;`
- `export fn doVisitRange(comptime K: type, comptime V: type, lo: K, hi: K, cmp: &(K, K) => i32, ctx: (&mut anyopaque)?, visit: &((&mut anyopaque)?, K, V) => bool, cur: &mut RBNode<K, V>): bool;`
- `export fn fixDoubleBlack(comptime K: type, comptime V: type, node_alloc: std.mem.Allocator, stack_alloc: std.mem.Allocator, stack: &mut std.ArrayListUnmanaged(*RBNode<K, V>)): !void;`
- `export fn createRBTree(comptime K: type, comptime V: type, allocator: std.mem.Allocator, compare_fn: (&(K, K) => i32)?): RedBlackTree<K, V>;`
