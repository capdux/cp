[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# index-to-position

> Version: `1.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Convert a string index to its line and column position

## Install & Import

```bash
cap add index-to-position
```

```cp
import { getOffsets } from "index-to-position";
```

## Core Exported API

- `export class Options`
- `export class Position`
- `export class Offsets`
- `export fn getOffsets(options: Options): Offsets;`
- `export fn getPosition(text: &[]u8, textIndex: usize, options: Options): Position;`
- `export fn indexToPosition(text: &[]u8, textIndex: i64, options: Options): Position ! IndexToPositionError;`
