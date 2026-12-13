[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# tempy

> Version: `3.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get a random temporary file or directory path

## Install & Import

```bash
cap add tempy
```

```cp
import { assertSafePathComponent } from "tempy";
```

## Core Exported API

- `export class TempDirOptions`
- `export class TempFileOptions`
- `export fn assertSafePathComponent(component: &[]u8): void ! TempyError;`
- `export fn uniqueString(allocator: std.mem.Allocator): ![]u8;`
- `export fn rootTemporaryDirectory(allocator: std.mem.Allocator): ![]u8;`
- `export fn ensureDirRecursive(dir_path: &[]u8);`
- `export fn joinTwo(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn resolveParentDirectory(allocator: std.mem.Allocator, parent_dir: &[]u8, root_dir: (&[]u8)?): ![]u8;`
- `export fn getPath(allocator: std.mem.Allocator, prefix: &[]u8, parent_dir: (&[]u8)?, root_dir: (&[]u8)?): ![]u8;`
- `export fn temporaryDirectory(allocator: std.mem.Allocator, opts: TempDirOptions): ![]u8;`
- `export fn temporaryFile(allocator: std.mem.Allocator, opts: TempFileOptions): ![]u8;`
- `export fn temporaryWriteSync(allocator: std.mem.Allocator, content: &[]u8, opts: TempFileOptions): ![]u8;`
