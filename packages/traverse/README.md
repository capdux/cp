[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# traverse

> Version: `0.6.14` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Traverse and transform objects by visiting every node on a recursive walk. (npm traverse 1:1 port in pure CP)

## Install & Import

```bash
cap add traverse
```

```cp
import { deinitRec } from "traverse";
```

## Core Exported API

- `export enum ValueTag`
- `export class Entry`
- `export class Value`
- `export class TraverseOptions`
- `export class WalkContext`
- `export class Traverse`
- `export class PathsAcc`
- `export class NodesAcc`
- `export fn deinitRec(node: &mut Value, allocator: std.mem.Allocator, visited: &mut std.ArrayListUnmanaged(*Value));`
- `export fn parseIndex(key: &[]u8): usize?;`
- `export fn isIndex(key: &[]u8): bool;`
- `export fn countBelow(ascending: &[]usize, idx: usize): usize;`
- `export fn wasSpliced(key: &[]u8, spliced: &[]usize): bool;`
- `export fn shallowCopy(allocator: std.mem.Allocator, src: &mut Value): *Value!;`
- `export fn walkNode(allocator: std.mem.Allocator, node_in: &mut Value, path_list: &mut std.ArrayListUnmanaged([]const u8), parents: &mut std.ArrayListUnmanaged(*WalkContext), spliced_siblings: (&mut std.ArrayListUnmanaged(usize))?, orig_key: (&[]u8)?, alive: &mut bool, options: TraverseOptions, cb: WalkCallback, user_ctx: &mut anyopaque, is_first: bool, is_last: bool): *Value!;`
- `export fn collectPathsCb(ctx: &mut WalkContext, raw: &mut anyopaque);`
- `export fn collectNodesCb(ctx: &mut WalkContext, raw: &mut anyopaque);`
- `export fn cloneRec(allocator: std.mem.Allocator, src: &mut Value, src_parents: &mut std.ArrayListUnmanaged(*Value), dst_nodes: &mut std.ArrayListUnmanaged(*Value)): *Value!;`
- `export fn traverse(root: &mut Value): Traverse;`
