[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# atomically

> Version: `2.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Atomically write files with retries, temp file management, and per-path scheduling (migrated from npm/atomically@2.1.1)

## Install & Import

```bash
cap add atomically
```

```cp
import { isString } from "atomically";
```

## Core Exported API

- `export fn isString(s: (&[]u8)?): bool;`
- `export fn isUndefined(comptime T: type, val: T?): bool;`
- `export fn isExceptionCode(code: &[]u8): bool;`
- `export fn readFileSync(filePath: &[]u8, options: ReadOptions): !&[]u8;`
- `export fn readFile(filePath: &[]u8, options: ReadOptions): !&[]u8;`
- `export fn writeFileSync(allocator: std.mem.Allocator, filePath: &[]u8, data: &[]u8, options: WriteOptions): !void;`
- `export fn writeFile(allocator: std.mem.Allocator, filePath: &[]u8, data: &[]u8, options: WriteOptions): !void;`
- `export fn writeFileWithTemp(allocator: std.mem.Allocator, temp_mgr: &mut TempManager, filePath: &[]u8, data: &[]u8, options: WriteOptions): !void;`
- `export fn ensureParentDirs(dirPath: &[]u8);`
- `export fn checkChangeError(code: &[]u8, is_root: bool): bool;`
- `export fn cleanupTempFile(path: &[]u8);`
- `export fn defaultWriteOptions(): WriteOptions;`
