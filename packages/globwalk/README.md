[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# globwalk

> Version: `0.9.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Recursively find files in a directory using gitignore-style globs — 1:1 port of crates.io/globwalk

## Install & Import

```bash
cap add globwalk
```

```cp
import { getIo } from "globwalk";
```

## Core Exported API

- `export class FileType`
- `export class DirEntry`
- `export class GlobWalkerBuilder`
- `export class GlobWalker`
- `export fn getIo(): std.Io;`
- `export fn normalizePattern(pattern: &[]u8): &[]u8;`
- `export fn stripLeadingSlash(p: &[]u8): &[]u8;`
- `export fn hasGlobMeta(s: &[]u8): bool;`
- `export fn globBuilder(alloc: std.mem.Allocator, pattern: &[]u8): !GlobWalkerBuilder;`
- `export fn glob(alloc: std.mem.Allocator, pattern: &[]u8): !GlobWalker;`
