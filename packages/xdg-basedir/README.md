[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# xdg-basedir

> Version: `5.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get XDG Base Directory paths (xdgData, xdgConfig, xdgState, xdgCache, xdgRuntime, xdgDataDirectories, xdgConfigDirectories)

## Install & Import

```bash
cap add xdg-basedir
```

```cp
import { getEnvSlice } from "xdg-basedir";
```

## Core Exported API

- `export class XdgEnv`
- `export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;`
- `export fn xdgData(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgConfig(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgState(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgCache(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgRuntime(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgDataDirectories(allocator: std.mem.Allocator, env: XdgEnv): ![][]u8;`
- `export fn xdgConfigDirectories(allocator: std.mem.Allocator, env: XdgEnv): ![][]u8;`
- `export fn freeDirectories(allocator: std.mem.Allocator, dirs: [][]u8);`
