[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# upath

> Version: `3.0.8` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A drop-in replacement / proxy to Node.js path, replacing \ with / for all results & adding file extension functions (npm upath@3.0.8 1:1 port in pure CP)

## Install & Import

```bash
cap add upath
```

```cp
import { toUnix } from "upath";
```

## Core Exported API

- `export class ParsedPath`
- `export class FormatInputPathObject`
- `export fn toUnix(allocator: std.mem.Allocator, p: &[]u8): ![]u8;`
- `export fn isAbsolute(p: &[]u8): bool;`
- `export fn normalizePosix(allocator: std.mem.Allocator, p: &[]u8): ![]u8;`
- `export fn normalize(allocator: std.mem.Allocator, p: &[]u8): ![]u8;`
- `export fn join(allocator: std.mem.Allocator, segments: &[]&[]u8): ![]u8;`
- `export fn resolve(allocator: std.mem.Allocator, segments: &[]&[]u8): ![]u8;`
- `export fn relative(allocator: std.mem.Allocator, from_path: &[]u8, to_path: &[]u8): ![]u8;`
- `export fn dirname(allocator: std.mem.Allocator, p: &[]u8): ![]u8;`
- `export fn basename(allocator: std.mem.Allocator, p: &[]u8, suffix: (&[]u8)?): ![]u8;`
- `export fn extnameSlice(p: &[]u8): &[]u8;`
- `export fn extname(allocator: std.mem.Allocator, p: &[]u8): ![]u8;`
- `export fn format(allocator: std.mem.Allocator, path_object: FormatInputPathObject): ![]u8;`
- `export fn parse(allocator: std.mem.Allocator, p: &[]u8): !ParsedPath;`
- `export fn toNamespacedPath(allocator: std.mem.Allocator, p: &[]u8): ![]u8;`
- `export fn matchGlobImpl(p: &[]u8, pi: usize, pat: &[]u8, qi: usize): bool;`
- `export fn matchesGlob(allocator: std.mem.Allocator, p: &[]u8, pattern: &[]u8): !bool;`
- `export fn isValidExt(ext: &[]u8, ignore_exts: &[]&[]u8, max_size: usize): bool;`
- `export fn normalizeSafe(allocator: std.mem.Allocator, p: &[]u8): ![]u8;`
- `export fn normalizeTrim(allocator: std.mem.Allocator, p: &[]u8): ![]u8;`
- `export fn joinSafe(allocator: std.mem.Allocator, segments: &[]&[]u8): ![]u8;`
- `export fn addExt(allocator: std.mem.Allocator, file: &[]u8, ext: &[]u8): ![]u8;`
- `export fn trimExt(allocator: std.mem.Allocator, filename: &[]u8, ignore_exts: (&[]&[]u8)?, max_size: usize?): ![]u8;`
- `export fn removeExt(allocator: std.mem.Allocator, filename: &[]u8, ext: &[]u8): ![]u8;`
- `export fn changeExt(allocator: std.mem.Allocator, filename: &[]u8, ext: &[]u8, ignore_exts: (&[]&[]u8)?, max_size: usize?): ![]u8;`
- `export fn defaultExt(allocator: std.mem.Allocator, filename: &[]u8, ext: &[]u8, ignore_exts: (&[]&[]u8)?, max_size: usize?): ![]u8;`
