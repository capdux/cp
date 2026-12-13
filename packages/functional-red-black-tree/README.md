[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# functional-red-black-tree

> Version: `1.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A fully persistent balanced binary search tree (npm functional-red-black-tree@1.0.1 1:1 port in pure CP)

## Install & Import

```bash
cap add functional-red-black-tree
```

```cp
import { defaultCompare } from "functional-red-black-tree";
```

## Core Exported API

- `export class RBNode`
- `export class RedBlackTree`
- `export class RedBlackTreeIterator`
- `export fn defaultCompare(comptime K: type, a: K, b: K): i32;`
- `export fn defaultCompareStrings(a: &[]u8, b: &[]u8): i32;`
- `export fn doVisitFull(comptime K: type, comptime V: type, ctx: (&mut anyopaque)?, visit: &((&mut anyopaque)?, K, V) => bool, cur: &mut RBNode<K, V>): bool;`
- `export fn doVisitHalf(comptime K: type, comptime V: type, lo: K, cmp: &(K, K) => i32, ctx: (&mut anyopaque)?, visit: &((&mut anyopaque)?, K, V) => bool, cur: &mut RBNode<K, V>): bool;`
- `export fn doVisitRange(comptime K: type, comptime V: type, lo: K, hi: K, cmp: &(K, K) => i32, ctx: (&mut anyopaque)?, visit: &((&mut anyopaque)?, K, V) => bool, cur: &mut RBNode<K, V>): bool;`
- `export fn fixDoubleBlack(comptime K: type, comptime V: type, node_alloc: std.mem.Allocator, stack_alloc: std.mem.Allocator, stack: &mut std.ArrayListUnmanaged(*RBNode<K, V>)): !void;`
- `export fn createRBTree(comptime K: type, comptime V: type, allocator: std.mem.Allocator, compare_fn: (&(K, K) => i32)?): RedBlackTree<K, V>;`
