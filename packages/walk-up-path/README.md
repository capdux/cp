[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# walk-up-path

> Version: `4.0.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Walk up a path to the root directory (npm walk-up-path 1:1 port in pure CP)

## Install & Import

```bash
cap add walk-up-path
```

```cp
import { isPathSeparator } from "walk-up-path";
```

## Core Exported API

- `export class WalkUpIterator`
- `export fn isPathSeparator(ch: u8): bool;`
- `export fn isAsciiAlpha(ch: u8): bool;`
- `export fn hasWindowsDrive(p: &[]u8): bool;`
- `export fn isAbsolutePath(p: &[]u8): bool;`
- `export fn dirnamePath(p: &[]u8): &[]u8;`
- `export fn resolvePathWithBase(allocator: std.mem.Allocator, base_dir: &[]u8, input_path: &[]u8): ![]u8;`
- `export fn resolvePath(allocator: std.mem.Allocator, input_path: &[]u8): ![]u8;`
- `export fn walkUp(allocator: std.mem.Allocator, input_path: &[]u8): !WalkUpIterator;`
- `export fn walkUpFrom(allocator: std.mem.Allocator, base_dir: &[]u8, input_path: &[]u8): !WalkUpIterator;`
- `export fn walkUpAll(allocator: std.mem.Allocator, input_path: &[]u8): ![][]u8;`
- `export fn freeWalkUpPaths(allocator: std.mem.Allocator, paths: [][]u8);`
