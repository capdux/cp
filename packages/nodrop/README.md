[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# nodrop

> Version: `0.1.14` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A wrapper type to inhibit drop (destructor) with Flagged and Union variants — 1:1 port of crates.io/nodrop

## Install & Import

```bash
cap add nodrop
```

```cp
import { typeNeedsDrop } from "nodrop";
```

## Core Exported API

- `export enum FlagState`
- `export class NoDrop`
- `export class NoDropUnion`
- `export fn typeNeedsDrop(comptime T: type): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`nodrop@0.1.14`) (https://github.com/bluss/arrayvec), License: MIT/Apache-2.0
