[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# stream-shift

> Version: `1.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Returns the next buffer/object in a stream's readable queue (npm stream-shift 1:1 port in pure CP)

## Install & Import

```bash
cap add stream-shift
```

```cp
import { getStateLength } from "stream-shift";
```

## Core Exported API

- `export class ReadableState`
- `export class ReadableStream`
- `export fn getStateLength(state: &ReadableState): usize;`
- `export fn shift(stream: &mut ReadableStream): (&[]u8)?;`
