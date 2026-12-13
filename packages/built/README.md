[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# built

> Version: `0.9.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Provides a crate with information from the time it was built (CI, env, git, dependencies, RFC 2822 build time) — pure CP port of crates.io/built

## Install & Import

```bash
cap add built
```

```cp
import { writeBuiltToBuffer } from "built";
```

## Core Exported API

- `export class BuiltOptions`
- `export fn writeBuiltToBuffer(alloc: std.mem.Allocator, envmap: &mut EnvironmentMap, opts: BuiltOptions): ![]u8;`
- `export fn writeBuiltFileWithOpts(alloc: std.mem.Allocator, envmap: &mut EnvironmentMap, opts: BuiltOptions, dst_path: &[]u8): !void;`
