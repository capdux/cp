[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# globwalk

> 版本：`0.9.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Recursively find files in a directory using gitignore-style globs — 1:1 port of crates.io/globwalk

## 安装与导入

```bash
cap add globwalk
```

```cp
import { getIo } from "globwalk";
```

## 核心导出 API

- `export fn getIo(): std.Io;`
- `export fn normalizePattern(pattern: &[]u8): &[]u8;`
- `export fn stripLeadingSlash(p: &[]u8): &[]u8;`
- `export fn hasGlobMeta(s: &[]u8): bool;`
- `export fn globBuilder(alloc: std.mem.Allocator, pattern: &[]u8): !GlobWalkerBuilder;`
- `export fn glob(alloc: std.mem.Allocator, pattern: &[]u8): !GlobWalker;`
