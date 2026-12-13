[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# find-cache-dir

> Version: `6.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Finds the common standard cache directory (node_modules/.cache/<name>) respecting CACHE_DIR, files common path prefix, pkg-dir, and writability.

## Install & Import

```bash
cap add find-cache-dir
```

```cp
import { isIgnoredEnvVal } from "find-cache-dir";
```

## Core Exported API

- `export class FindCacheDirOptions`
- `export fn isIgnoredEnvVal(val: &[]u8): bool;`
- `export fn isWritable(path: &[]u8): bool;`
- `export fn useDirectory(dir: &[]u8, create_dir: bool): &[]u8;`
- `export fn findPkgDir(start: &[]u8, out: []u8): (&[]u8)?;`
- `export fn getNodeModuleDirectory(directory: &[]u8, buf: []u8): (&[]u8)?;`
- `export fn findCacheDirectory(opts: FindCacheDirOptions, out: []u8): (&[]u8)?;`
