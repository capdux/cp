[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# global-modules

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

The directory used by npm for globally installed packages

## Install & Import

```bash
cap add global-modules
```

```cp
import { isWinPlatform } from "global-modules";
```

## Core Exported API

- `export fn isWinPlatform(env: PrefixEnv): bool;`
- `export fn resolveModulesFromPrefix(alloc: std.mem.Allocator, prefix: &[]u8, env: PrefixEnv): ![]u8;`
- `export fn getGlobalModules(alloc: std.mem.Allocator, env: PrefixEnv): ![]u8;`
- `export fn getPath(alloc: std.mem.Allocator): ![]u8;`
