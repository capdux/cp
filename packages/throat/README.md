[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# throat

> Version: `6.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Concurrency limiter and bounded-slot FIFO semaphore scheduler

## Install & Import

```bash
cap add throat
```

```cp
import { throat } from "throat";
```

## Core Exported API

- `export class Delayed`
- `export class BlockQueue`
- `export class Throat`
- `export class BoundThroat`
- `export fn throat(alloc: std.mem.Allocator, size: usize): !Throat;`
- `export fn throatBound(alloc: std.mem.Allocator, size: usize, task: &((&mut anyopaque)?) => void): !BoundThroat;`
