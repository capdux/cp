[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# rettime

> Version: `0.11.13` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Typed EventEmitter with LensList ordering, wildcard listeners, earlyOn/earlyOnce, AbortSignal cancellation, lifecycle hooks, and generator-style emission for CP (clean-room parity with npm rettime)

## Install & Import

```bash
cap add rettime
```

```cp
import { example } from "rettime";
```

## Core Exported API

- `export enum InsertMode`
- `export class ListenerSlot`
- `export class ListenerHandle`
- `export class EmitIterator`
- `export class Emitter`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`rettime@0.11.13`) (https://github.com/kettanaito/rettime), License: MIT
