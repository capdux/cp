[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# lodash.get

> Version: `4.4.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

The lodash method _.get exported as a module

## Install & Import

```bash
cap add lodash.get
```

```cp
import { parseArrayIndex } from "lodash.get";
```

## Core Exported API

- `export enum ValueKind`
- `export class ObjectEntry`
- `export class Value`
- `export class ListCacheEntry`
- `export class HashCache`
- `export class ListCache`
- `export class MapCache`
- `export class PathCache`
- `export fn parseArrayIndex(key: &[]u8): usize?;`
- `export fn objectToString(val: Value): &[]u8;`
- `export fn eq(a: Value, b: Value): bool;`
- `export fn isArray(val: Value): bool;`
- `export fn isObject(val: Value): bool;`
- `export fn isObjectLike(val: Value): bool;`
- `export fn isFunction(val: Value): bool;`
- `export fn isSymbol(val: Value): bool;`
- `export fn isKeyable(key: &[]u8): bool;`
- `export fn isNegativeZero(n: f64): bool;`
- `export fn baseToString(allocator: std.mem.Allocator, val: Value): ![]u8;`
- `export fn toString(allocator: std.mem.Allocator, val: Value): ![]u8;`
- `export fn toKey(allocator: std.mem.Allocator, val: Value): ![]u8;`
- `export fn assocIndexOf(entries: &[]ListCacheEntry, key: &[]u8): usize?;`
- `export fn freeSegments(allocator: std.mem.Allocator, segs: [][]u8);`
- `export fn cloneSegments(allocator: std.mem.Allocator, segs: &[]&[]u8): ![][]u8;`
- `export fn isPlainProp(s: &[]u8): bool;`
- `export fn isDeepProp(s: &[]u8): bool;`
- `export fn isKey(path: &[]u8, object: (&Value)?): bool;`
- `export fn unescapeQuoted(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;`
- `export fn isNumericBracketToken(raw: &[]u8): bool;`
- `export fn stringToPath(allocator: std.mem.Allocator, input: &[]u8): ![][]u8;`
- `export fn freePath(allocator: std.mem.Allocator, path: [][]u8);`
- `export fn getValue(object: (&Value)?, key: &[]u8): (&Value)?;`
- `export fn baseGetBySegments(object: (&Value)?, segments: &[]&[]u8): (&Value)?;`
- `export fn baseGet(allocator: std.mem.Allocator, object: (&Value)?, path: &[]u8): !(&Value)?;`
- `export fn get(allocator: std.mem.Allocator, object: (&Value)?, path: &[]u8, default_value: (&Value)?): !(&Value)?;`
- `export fn getByPath(object: (&Value)?, segments: &[]&[]u8, default_value: (&Value)?): (&Value)?;`
- `export fn getWithCache(allocator: std.mem.Allocator, cache: &mut PathCache, object: (&Value)?, path: &[]u8, default_value: (&Value)?): !(&Value)?;`
