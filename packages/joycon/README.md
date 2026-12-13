[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# joycon

> Version: `3.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Load config files upward from a working directory with caching, custom loaders, and package.json key support

## Install & Import

```bash
cap add joycon
```

```cp
import { pathExistsSync } from "joycon";
```

## Core Exported API

- `export class Loader`
- `export class JoyConOptions`
- `export class NormalizedOptions`
- `export class LoadResult`
- `export class JoyCon`
- `export fn pathExistsSync(filepath: &[]u8): bool;`
- `export fn readFileSync(alloc: std.mem.Allocator, filepath: &[]u8): ![]u8;`
- `export fn extractPackageKeyJson(alloc: std.mem.Allocator, raw_json: &[]u8, key: &[]u8): !([]u8)?;`
- `export fn getRootPath(alloc: std.mem.Allocator, p: &[]u8): ![]u8;`
