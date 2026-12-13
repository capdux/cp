[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# global-prefix

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get the npm global path prefix from env, .npmrc config, npm binary, or platform defaults

## Install & Import

```bash
cap add global-prefix
```

```cp
import { getEnv } from "global-prefix";
```

## Core Exported API

- `export class PrefixEnv`
- `export fn getEnv(key: [*:0]&u8!): (&[]u8)?;`
- `export fn parseNpmrcPrefix(alloc: std.mem.Allocator, content: &[]u8): !([]u8)?;`
- `export fn tryConfigPath(alloc: std.mem.Allocator, config_path: &[]u8): ([]u8)?;`
- `export fn tryNpmPath(alloc: std.mem.Allocator): ([]u8)?;`
- `export fn join2(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn getPrefix(alloc: std.mem.Allocator, env: PrefixEnv): ![]u8;`
