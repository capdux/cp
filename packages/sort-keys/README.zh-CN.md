[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# sort-keys

> 版本：`6.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Sort the keys of an object

## 安装与导入

```bash
cap add sort-keys
```

```cp
import { shouldIgnoreKey } from "sort-keys";
```

## 核心导出 API

- `export fn shouldIgnoreKey(options: Options, ctx: KeyContext): bool;`
- `export fn shouldProcessDeep(options: Options, ctx: KeyContext): bool;`
- `export fn cloneValue(allocator: std.mem.Allocator, value: std.json.Value): std.json.Value ! SortKeysError;`
- `export fn buildPath(allocator: std.mem.Allocator, parent_path: &[]string, key: string): []string ! SortKeysError;`
- `export fn deepSortArray(allocator: std.mem.Allocator, arr: std.json.Array, current_path: &[]string, current_depth: i32, options: Options): std.json.Value ! SortKeysError;`
- `export fn sortObject(allocator: std.mem.Allocator, obj: std.json.ObjectMap, current_path: &[]string, current_depth: i32, options: Options): std.json.Value ! SortKeysError;`
- `export fn sortKeys(allocator: std.mem.Allocator, value: std.json.Value, options: Options): std.json.Value ! SortKeysError;`
