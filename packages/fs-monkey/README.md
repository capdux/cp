[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fs-monkey

> Version: `1.1.0` | License: `Unlicense` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Monkey-patches for filesystem and module resolution.

## Install & Import

```bash
cap add fs-monkey
```

```cp
import { isSeparator } from "fs-monkey";
```

## Core Exported API

- `export enum EntryKind`
- `export class VolumeEntry`
- `export class VirtualVolume`
- `export class FsBinding`
- `export class FsTarget`
- `export class FsPatchGuard`
- `export class PathCacheEntry`
- `export class ModuleResolver`
- `export fn isSeparator(str: &[]u8, idx: usize, is_win: bool): bool;`
- `export fn removeTrailingSeparator(str: &[]u8, is_win: bool): &[]u8;`
- `export fn normalizePath(alloc: std.mem.Allocator, input: &[]u8, strip_trailing: bool, is_win: bool): ![]u8;`
- `export fn unixify(alloc: std.mem.Allocator, filepath: &[]u8, strip_trailing: bool, is_win: bool): ![]u8;`
- `export fn correctPath(alloc: std.mem.Allocator, filepath: &[]u8, is_win: bool): ![]u8;`
- `export fn stripBom(content: &[]u8): &[]u8;`
- `export fn patchFs(alloc: std.mem.Allocator, vol: &mut VirtualVolume, target: &mut FsTarget): !FsPatchGuard;`
- `export fn patchRequire(alloc: std.mem.Allocator, vol: &mut VirtualVolume, unixify_paths: bool): ModuleResolver;`
