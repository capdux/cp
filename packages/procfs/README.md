[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# procfs

> Version: `0.18.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Linux /proc filesystem interface and parsers in pure CP — 1:1 port of crates.io/procfs

## Install & Import

```bash
cap add procfs
```

```cp
import { bootTimeSecs } from "procfs";
```

## Core Exported API

- `export fn bootTimeSecs(alloc: std.mem.Allocator): !u64;`
- `export fn currentSystemInfo(alloc: std.mem.Allocator): !SystemInfo;`
- `export fn version(alloc: std.mem.Allocator): ![]u8;`
