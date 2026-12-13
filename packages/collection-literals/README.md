[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# collection-literals

> Version: `1.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Ergonomic collection literal constructors for HashMap, HashSet, StringHashMap, OrderedMap, OrderedSet, and ArrayList (migrated from crates.io/collection_literals@1.0.3)

## Install & Import

```bash
cap add collection-literals
```

```cp
import { Entry } from "collection-literals";
```

## Core Exported API

- `export fn Entry(comptime K: type, comptime V: type): type;`
- `export fn entry(comptime K: type, comptime V: type, key: K, value: V): Entry(K, V);`
- `export fn emptyHashMap(comptime K: type, comptime V: type, allocator: std.mem.Allocator): std.AutoHashMap(K, V);`
- `export fn hashMap(comptime K: type, comptime V: type, allocator: std.mem.Allocator, entries: &[]Entry(K, V)): !std.AutoHashMap(K, V);`
- `export fn emptyStringHashMap(comptime V: type, allocator: std.mem.Allocator): std.StringHashMap(V);`
- `export fn stringHashMap(comptime V: type, allocator: std.mem.Allocator, entries: &[]Entry([]const u8, V)): !std.StringHashMap(V);`
- `export fn emptyHashSet(comptime T: type, allocator: std.mem.Allocator): std.AutoHashMap(T, bool);`
- `export fn hashSet(comptime T: type, allocator: std.mem.Allocator, values: &[]T): !std.AutoHashMap(T, bool);`
- `export fn stringHashSet(allocator: std.mem.Allocator, values: &[]&[]u8): !std.StringHashMap(bool);`
- `export fn orderedMap(comptime K: type, comptime V: type, allocator: std.mem.Allocator, entries: &[]Entry(K, V)): !std.ArrayList(Entry(K, V));`
- `export fn orderedSet(comptime T: type, allocator: std.mem.Allocator, values: &[]T): !std.ArrayList(T);`
- `export fn arrayList(comptime T: type, allocator: std.mem.Allocator, values: &[]T): !std.ArrayList(T);`
