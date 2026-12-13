[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# buffers

> Version: `0.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Treat a collection of Buffers as a single contiguous partially mutable Buffer — 1:1 port of npm/buffers

## Install & Import

```bash
cap add buffers
```

```cp
import { createBuffers } from "buffers";
```

## Core Exported API

- `export class BufferPos`
- `export class Buffers`
- `export fn createBuffers(allocator: std.mem.Allocator, bufs: &[]&[]u8): Buffers ! AnyErr;`
