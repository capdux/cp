[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# global-directory

> Version: `5.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get the directory of globally installed packages and binaries for npm, yarn, and pnpm

## Install & Import

```bash
cap add global-directory
```

```cp
import { getEnv } from "global-directory";
```

## Core Exported API

- `export class GlobalDirectoryEnv`
- `export class DirSet`
- `export class GlobalDirectory`
- `export fn getEnv(key: [*:0]&u8!): (&[]u8)?;`
- `export fn join2(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn join3(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8, c: &[]u8): ![]u8;`
- `export fn join4(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8, c: &[]u8, d: &[]u8): ![]u8;`
- `export fn untildify(alloc: std.mem.Allocator, path_str: &[]u8, home: (&[]u8)?): ![]u8;`
- `export fn readConfigValue(alloc: std.mem.Allocator, file_path: &[]u8, key: &[]u8): ([]u8)?;`
- `export fn getEnvironmentNpmConfigValue(env: GlobalDirectoryEnv, key: &[]u8): (&[]u8)?;`
- `export fn getGlobalNpmrc(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): !([]u8)?;`
- `export fn getDefaultNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8;`
- `export fn getNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8;`
- `export fn getYarnHomeDirectory(env: GlobalDirectoryEnv): &[]u8;`
- `export fn getYarnDataDirectory(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8;`
- `export fn getYarnBinPrefix(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8;`
- `export fn getPnpmDataDirectory(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8;`
- `export fn getPnpmConfigFilePath(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8;`
- `export fn getPnpmConfigValue(alloc: std.mem.Allocator, env: GlobalDirectoryEnv, key: &[]u8): !([]u8)?;`
- `export fn resolveGlobalDirectory(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): !GlobalDirectory;`
