[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ignore-walk

> Version: `9.0.1` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Walk a directory tree respecting hierarchical .gitignore/.npmignore/.ignore rules (port of npm/ignore-walk)

## Install & Import

```bash
cap add ignore-walk
```

```cp
import { joinPath } from "ignore-walk";
```

## Core Exported API

- `export class WalkOptions`
- `export class IgnoreRule`
- `export class IgnoreFileRules`
- `export class DirEntry`
- `export class WalkerNode`
- `export class Walker`
- `export fn joinPath(alloc: std.mem.Allocator, base: &[]u8, name: &[]u8): ![]u8;`
- `export fn sliceRelative(root: &[]u8, abs_path: &[]u8): &[]u8;`
- `export fn readDirEntries(alloc: std.mem.Allocator, dir_path: &[]u8, follow: bool): !std.ArrayListUnmanaged(DirEntry);`
- `export fn lessThanString(_ctx: void, a: []u8, b: []u8): bool;`
- `export fn walkSync(alloc: std.mem.Allocator, opts: WalkOptions): ![][]u8;`
- `export fn walk(alloc: std.mem.Allocator, opts: WalkOptions): ![][]u8;`
- `export fn freeResults(alloc: std.mem.Allocator, results: [][]u8);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`ignore-walk@9.0.1`) (https://github.com/npm/ignore-walk), License: ISC
