[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# v8-compile-cache-lib

> Version: `3.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

FileSystemBlobStore and NativeCompileCache for V8 bytecode caching (npm/v8-compile-cache-lib@3.0.1)

## Install & Import

```bash
cap add v8-compile-cache-lib
```

```cp
import { appendJsonEntry } from "v8-compile-cache-lib";
```

## Core Exported API

- `export class BlobRange`
- `export class DumpResult`
- `export class FileSystemBlobStore`
- `export class CompileResult`
- `export class NativeCompileCache`
- `export class InstallOptions`
- `export class InstallHandle`
- `export fn appendJsonEntry(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), key: &[]u8, inv: &[]u8, start: usize, end: usize): !void;`
- `export fn appendJsonStr(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;`
- `export fn stripShebang(content: &[]u8): &[]u8;`
- `export fn mkdirpSync(p: &[]u8): !void;`
- `export fn slashEscape(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn supportsCachedData(): bool;`
- `export fn getCacheDir(allocator: std.mem.Allocator): ![]u8;`
- `export fn getMainName(allocator: std.mem.Allocator): ![]u8;`
- `export fn install(allocator: std.mem.Allocator, opts: InstallOptions): !InstallHandle?;`
