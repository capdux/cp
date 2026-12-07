[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# filter-obj

> 版本：`6.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Filter object keys and values into a new object

## 安装与导入

```bash
cap add filter-obj
```

```cp
import { Entry } from "filter-obj";
```

## 核心导出 API

- `export fn Entry(comptime V: type): type;`
- `export fn findEnumerableEntry(comptime V: type, entries: &[]Entry(V), key: &[]u8): Entry(V)?;`
- `export fn includeKeys(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), keys: &[]&[]u8): ![]Entry(V);`
- `export fn includeKeysSet(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), key_set: &std.StringHashMapUnmanaged(void)): ![]Entry(V);`
- `export fn includeKeysByPredicate(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), predicate: &(&[]u8, V) => bool): ![]Entry(V);`
- `export fn excludeKeys(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), keys: &[]&[]u8): ![]Entry(V);`
- `export fn excludeKeysSet(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), key_set: &std.StringHashMapUnmanaged(void)): ![]Entry(V);`
- `export fn excludeKeysByPredicate(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), predicate: &(&[]u8, V) => bool): ![]Entry(V);`
