[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# duplexer

> Version: `0.1.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Creates a duplex stream from separate writable and readable streams.

## Install & Import

```bash
cap add duplexer
```

```cp
import { duplex } from "duplexer";
```

## Core Exported API

- `export enum DuplexEventKind`
- `export class DuplexEvent`
- `export class DuplexStream`
- `export fn duplex(alloc: std.mem.Allocator, writer: &mut StreamEndpoint, reader: &mut StreamEndpoint): DuplexStream;`
