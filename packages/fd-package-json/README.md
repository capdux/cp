[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fd-package-json

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Walk up directories to find and read the nearest package.json reusing cap:fs, cap:path, and cap:json (migrated from npm/fd-package-json@2.0.0)

## Install & Import

```bash
cap add fd-package-json
```

```cp
import { fileExistsSync } from "fd-package-json";
```

## Core Exported API

- `export class PackageJson`
- `export fn fileExistsSync(path: &[]u8): bool;`
- `export fn fileExists(path: &[]u8): bool;`
- `export fn findPackagePathSync(allocator: std.mem.Allocator, cwd: &[]u8): !([]u8)?;`
- `export fn findPackagePath(allocator: std.mem.Allocator, cwd: &[]u8): !([]u8)?;`
- `export fn findPackageSync(allocator: std.mem.Allocator, cwd: &[]u8): !PackageJson?;`
- `export fn findPackage(allocator: std.mem.Allocator, cwd: &[]u8): !PackageJson?;`
