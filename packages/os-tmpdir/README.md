[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# os-tmpdir

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Node.js os.tmpdir() cross-platform temporary directory resolver (POSIX & Windows)

## Install & Import

```bash
cap add os-tmpdir
```

```cp
import { getEnvNonEmpty } from "os-tmpdir";
```

## Core Exported API

- `export class TmpdirEnv`
- `export fn getEnvNonEmpty(key: [*:0]&u8!): (&[]u8)?;`
- `export fn stripTrailingSlash(path: &[]u8, is_windows: bool): &[]u8;`
- `export fn osTmpdirWithEnv(allocator: std.mem.Allocator, env: TmpdirEnv): ![]u8;`
- `export fn osTmpdir(allocator: std.mem.Allocator): ![]u8;`
