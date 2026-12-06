[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ohash

> 版本：`2.0.12` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

UnJS deterministic value serializer, SHA-256 base64url digest/hash, objectHash, murmurHash, isEqual, and object diff (npm ohash 1:1 port in pure CP)

## 安装与导入

```bash
cap add ohash
```

```cp
import { asciiWeight } from "ohash";
```

## 核心导出 API

- `export enum DiffType`
- `export fn asciiWeight(code: u8): u16;`
- `export fn compareStrings(a: &[]u8, b: &[]u8): i32;`
- `export fn serializeInto(allocator: std.mem.Allocator, value: Value, no_quotes: bool, out: &mut std.ArrayList(u8)): !void;`
- `export fn serializeObjectEntries(allocator: std.mem.Allocator, obj_name: &[]u8, entries: &[]ObjectEntry, out: &mut std.ArrayList(u8)): !void;`
- `export fn serialize(allocator: std.mem.Allocator, input: Value): ![]u8;`
- `export fn serializeString(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn digest(allocator: std.mem.Allocator, message: &[]u8): ![]u8;`
- `export fn hash(allocator: std.mem.Allocator, input: Value): ![]u8;`
- `export fn objectHash(allocator: std.mem.Allocator, input: Value): ![]u8;`
- `export fn murmurHash(key: &[]u8, seed: u32): u32;`
- `export fn murmurHashValue(allocator: std.mem.Allocator, input: Value, seed: u32): !u32;`
- `export fn isEqual(allocator: std.mem.Allocator, a: Value, b: Value): !bool;`
- `export fn freeDiffEntries(allocator: std.mem.Allocator, entries: []DiffEntry);`
- `export fn findObjectEntry(entries: &[]ObjectEntry, key: &[]u8): Value?;`
- `export fn diffRecursive(allocator: std.mem.Allocator, v1: Value, v2: Value, key: &[]u8, out: &mut std.ArrayList(DiffEntry)): !void;`
- `export fn diff(allocator: std.mem.Allocator, obj1: Value, obj2: Value): ![]DiffEntry;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`ohash@2.0.12`)，许可证：MIT
