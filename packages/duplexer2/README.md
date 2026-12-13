[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# duplexer2

> Version: `0.1.4` | License: `BSD-3-Clause` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Like duplexer but using streams3/ChunkQueue (wraps separate writable and readable streams into one duplex stream).

## Install & Import

```bash
cap add duplexer2
```

```cp
import { duplex2 } from "duplexer2";
```

## Core Exported API

- `export class DuplexOptions`
- `export class StreamEndpoint`
- `export class DuplexWrapper`
- `export fn duplex2(alloc: std.mem.Allocator, options: DuplexOptions?, writable: &mut StreamEndpoint, readable: &mut StreamEndpoint): DuplexWrapper;`
