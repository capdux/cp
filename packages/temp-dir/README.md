[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# temp-dir

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get the real path of the system temp directory

## Install & Import

```bash
cap add temp-dir
```

```cp
import { realpath } from "temp-dir";
```

## Core Exported API

- `export fn realpath(path: [*:0]&u8!, resolved_path: [*]u8!?): [*:0]u8!?;`
- `export fn free(ptr: (&mut anyopaque)?);`
- `export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;`
- `export fn trimTrailingSlashes(path: &[]u8): &[]u8;`
- `export fn osTmpdir(allocator: std.mem.Allocator): ![]u8;`
- `export fn resolveRealpath(allocator: std.mem.Allocator, path: &[]u8): ![]u8;`
- `export fn temporaryDirectory(allocator: std.mem.Allocator): ![]u8;`
