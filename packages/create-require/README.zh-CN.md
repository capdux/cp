[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# create-require

> 版本：`1.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Normalized Node.js createRequire filename resolution and module lookup path builder (migrated from npm/create-require@1.1.1)

## 安装与导入

```bash
cap add create-require
```

```cp
import { isDir } from "create-require";
```

## 核心导出 API

- `export fn isDir(target_path: &[]u8): bool;`
- `export fn joinAlloc(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn nodeModulePaths(allocator: std.mem.Allocator, from_dir: &[]u8): !std.ArrayList([]u8);`
- `export fn createRequire(allocator: std.mem.Allocator, filename: (&[]u8)?): !RequireContext;`
