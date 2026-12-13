[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# sparse-bitfield

> Version: `3.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Bitfield implementation that allocates a series of 1kb buffers instead of one big buffer

## Install & Import

```bash
cap add sparse-bitfield
```

```cp
import { powerOfTwo } from "sparse-bitfield";
```

## Core Exported API

- `export class Options`
- `export class Page`
- `export class Bitfield`
- `export fn powerOfTwo(x: usize): bool;`
