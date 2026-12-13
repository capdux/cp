[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# radix-ui

> Version: `1.8.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Unified Radix UI accessible headless primitive registry and state machines (1:1 port of npm/radix-ui)

## Install & Import

```bash
cap add radix-ui
```

```cp
import { findPrimitive } from "radix-ui";
```

## Core Exported API

- `export enum Direction`
- `export enum CheckedState`
- `export enum Orientation`
- `export class PrimitiveSpec`
- `export class PrimitiveState`
- `export fn findPrimitive(name: &[]u8): PrimitiveSpec?;`
- `export fn hideOthers(state: &mut PrimitiveState);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`radix-ui@1.8.4`) (https://github.com/radix-ui/primitives), License: MIT
