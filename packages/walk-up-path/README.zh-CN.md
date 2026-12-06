[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# walk-up-path

> 版本：`4.0.0` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Walk up a path to the root directory (npm walk-up-path 1:1 port in pure CP)

## 安装与导入

```bash
cap add walk-up-path
```

```cp
import { isPathSeparator } from "walk-up-path";
```

## 核心导出 API

- `export fn isPathSeparator(ch: u8): bool;`
- `export fn isAsciiAlpha(ch: u8): bool;`
- `export fn hasWindowsDrive(p: &[]u8): bool;`
- `export fn isAbsolutePath(p: &[]u8): bool;`
- `export fn dirnamePath(p: &[]u8): &[]u8;`
- `export fn resolvePathWithBase(allocator: std.mem.Allocator, base_dir: &[]u8, input_path: &[]u8): ![]u8;`
- `export fn resolvePath(allocator: std.mem.Allocator, input_path: &[]u8): ![]u8;`
- `export fn walkUp(allocator: std.mem.Allocator, input_path: &[]u8): !WalkUpIterator;`
- `export fn walkUpFrom(allocator: std.mem.Allocator, base_dir: &[]u8, input_path: &[]u8): !WalkUpIterator;`
- `export fn walkUpAll(allocator: std.mem.Allocator, input_path: &[]u8): ![][]u8;`
- `export fn freeWalkUpPaths(allocator: std.mem.Allocator, paths: [][]u8);`
