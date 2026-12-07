[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# scratch

> 版本：`1.0.9` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Compile-time / build-time temporary scratch directory shareable by multiple packages — 1:1 port of crates.io/scratch

## 安装与导入

```bash
cap add scratch
```

```cp
import { getEnvSlice } from "scratch";
```

## 核心导出 API

- `export enum ScratchError`
- `export fn getEnvSlice(key: [:0:const]u8): (&[]u8)?;`
- `export fn resolveBaseDir(): string;`
- `export fn createDirBestEffort(dir_path: string);`
- `export fn ensureDirTree(dir_path: string);`
- `export fn dirExists(dir_path: string): bool;`
- `export fn pathWithBase(alloc: std.mem.Allocator, base: string, suffix: string): ![]u8;`
- `export fn path(alloc: std.mem.Allocator, suffix: string): ![]u8;`
- `export fn lockFilePathWithBase(alloc: std.mem.Allocator, base: string, suffix: string): ![]u8;`
- `export fn lockFilePath(alloc: std.mem.Allocator, suffix: string): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`scratch@1.0.9`)，许可证：MIT OR Apache-2.0
