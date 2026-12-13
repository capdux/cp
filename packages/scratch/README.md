[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# scratch

> Version: `1.0.9` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Compile-time / build-time temporary scratch directory shareable by multiple packages — 1:1 port of crates.io/scratch

## Install & Import

```bash
cap add scratch
```

```cp
import { getEnvSlice } from "scratch";
```

## Core Exported API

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
## Upstream Source & License

- **Upstream**: `crates.io` (`scratch@1.0.9`) (https://github.com/dtolnay/scratch), License: MIT OR Apache-2.0
