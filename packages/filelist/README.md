[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# filelist

> Version: `2.0.2` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Lazy-evaluated list of files based on glob include and exclude rules (npm/filelist@2.0.2)

## Install & Import

```bash
cap add filelist
```

```cp
import { escapeRegExpChars } from "filelist";
```

## Core Exported API

- `export class IncludeItem`
- `export class ExcludeRule`
- `export class FileList`
- `export fn escapeRegExpChars(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn normalizeSlashes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn basedir(allocator: std.mem.Allocator, pathParam: &[]u8): ![]u8;`
- `export fn readDirRec(allocator: std.mem.Allocator, dirPath: &[]u8, out: &mut std.ArrayList([]u8)): !void;`
- `export fn readdirR(allocator: std.mem.Allocator, dirPath: &[]u8): ![][]u8;`
- `export fn globSync(allocator: std.mem.Allocator, pat: &[]u8): ![][]u8;`
- `export fn hasGlobChar(s: &[]u8): bool;`
- `export fn hasSegment(path: &[]u8, segName: &[]u8): bool;`
- `export fn isDefaultIgnored(name: &[]u8): bool;`
- `export fn readdirRString(allocator: std.mem.Allocator, dirPath: &[]u8): ![]u8;`
