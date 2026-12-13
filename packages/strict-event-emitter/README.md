[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# strict-event-emitter

> Version: `0.5.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Type-safe EventEmitter with listener management, maxListeners leak warning, prependListener, once, and emit

## Install & Import

```bash
cap add strict-event-emitter
```

```cp
import { example } from "strict-event-emitter";
```

## Core Exported API

- `export class ListenerEntry`
- `export class MemoryLeakError`
- `export class Emitter`
