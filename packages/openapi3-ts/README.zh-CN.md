[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# openapi3-ts

> 版本：`4.6.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

TypeScript/CP model and builder DSL for OpenAPI 3.0, 3.1, and 3.2 specifications

## 安装与导入

```bash
cap add openapi3-ts
```

```cp
import { getExtension } from "openapi3-ts";
```

## 核心导出 API

- `export enum OasVersion`
- `export fn getExtension(ext: SpecificationExtension, name: &[]u8): (&[]u8)?;`
- `export fn addExtension(ext: &mut SpecificationExtension, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;`
- `export fn isReferenceObject(obj: SchemaOrRef): bool;`
- `export fn isSchemaObject(obj: SchemaOrRef): bool;`
- `export fn getPath(paths: &[]PathEntry, path: &[]u8): PathItemObject?;`
- `export fn upsertEntry(list: &mut std.ArrayList(Entry), allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;`
- `export fn mergePathItem(dst: &mut PathItemObject, src: PathItemObject);`
- `export fn appendJsonEscaped(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, s: &[]u8): !void;`
- `export fn appendJsonEntryMap(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, entries: &[]Entry): !void;`
- `export fn appendOptField(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, first: &mut bool, key: &[]u8, val: (&[]u8)?, raw: bool): !void;`
- `export fn appendPathItemJson(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, item: PathItemObject): !void;`
