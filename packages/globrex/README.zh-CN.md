[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# globrex

> 版本：`0.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Glob to regular expression with support for extended globs, globstar and path segments

## 安装与导入

```bash
cap add globrex
```

```cp
import { defaultOptions } from "globrex";
```

## 核心导出 API

- `export enum AddOnly`
- `export fn defaultOptions(): GlobrexOptions;`
- `export fn hasFlag(flags: &[]u8, flag: u8): bool;`
- `export fn globrex(allocator: std.mem.Allocator, glob: &[]u8, opts: GlobrexOptions): !GlobrexResult;`
