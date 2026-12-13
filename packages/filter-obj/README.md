[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# filter-obj

> Version: `6.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Filter object keys and values into a new object

## Install & Import

```bash
cap add filter-obj
```

```cp
import { Entry } from "filter-obj";
```

## Core Exported API

- `export fn Entry(comptime V: type): type;`
- `export fn findEnumerableEntry(comptime V: type, entries: &[]Entry(V), key: &[]u8): Entry(V)?;`
- `export fn includeKeys(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), keys: &[]&[]u8): ![]Entry(V);`
- `export fn includeKeysSet(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), key_set: &std.StringHashMapUnmanaged(void)): ![]Entry(V);`
- `export fn includeKeysByPredicate(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), predicate: &(&[]u8, V) => bool): ![]Entry(V);`
- `export fn excludeKeys(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), keys: &[]&[]u8): ![]Entry(V);`
- `export fn excludeKeysSet(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), key_set: &std.StringHashMapUnmanaged(void)): ![]Entry(V);`
- `export fn excludeKeysByPredicate(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), predicate: &(&[]u8, V) => bool): ![]Entry(V);`
