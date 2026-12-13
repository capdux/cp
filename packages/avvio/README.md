[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# avvio

> Version: `10.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Asynchronous plugin loading with dependency ordering, encapsulation, lifecycle hooks, and TimeTree profiling

## Install & Import

```bash
cap add avvio
```

```cp
import { avvio } from "avvio";
```

## Core Exported API

- `export class ExposeOptions`
- `export class BootOptions`
- `export enum EventKind`
- `export class ReadyEntry`
- `export class CloseEntry`
- `export class ListenerEntry`
- `export class Boot`
- `export fn avvio(alloc: std.mem.Allocator, opts: BootOptions): !&mut Boot;`
