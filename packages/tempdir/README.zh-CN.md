[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# tempdir

> 版本：`0.3.7` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A library for managing a temporary directory and deleting all contents when it is dropped — 1:1 port of crates.io/tempdir

## 安装与导入

```bash
cap add tempdir
```

```cp
import { getIo } from "tempdir";
```

## 核心导出 API

- `export fn getIo(): std.Io;`
- `export fn nextSeed(): u64;`
- `export fn fillRandSuffix(prng: &mut std.Random.DefaultPrng, out: &mut [NUM_RAND_CHARS]u8);`
- `export fn formatLeafName(allocator: std.mem.Allocator, prefix: &[]u8, suffix: &[]u8): []u8 ! TempDirError;`
- `export fn removeDirAll(dir_path: &[]u8): void ! TempDirError;`
- `export fn resolveBaseDir(allocator: std.mem.Allocator, base_dir: &[]u8): []u8 ! TempDirError;`
