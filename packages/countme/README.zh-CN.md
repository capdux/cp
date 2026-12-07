[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# countme

> 版本：`3.0.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Low-overhead live, total, and max-live allocation counter — 1:1 port of crates.io/countme

## 安装与导入

```bash
cap add countme
```

```cp
import { Count } from "countme";
```

## 核心导出 API

- `export fn Count(comptime T: type): type;`
- `export fn enable(yes: bool);`
- `export fn isEnabled(): bool;`
- `export fn get(comptime T: type): Counts;`
- `export fn getByName(name: &[]u8): Counts;`
- `export fn reset();`
- `export fn resetType(comptime T: type);`
- `export fn clear();`
- `export fn formatSep(n_in: usize, buf: &mut [32]u8): &[]u8;`
- `export fn writePaddedRight(list: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, text: &[]u8, width: usize): !void;`
- `export fn writePaddedLeft(list: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, text: &[]u8, width: usize): !void;`
- `export fn getAll(alloc: std.mem.Allocator): !AllCounts;`
- `export fn get_all(alloc: std.mem.Allocator): !AllCounts;`
