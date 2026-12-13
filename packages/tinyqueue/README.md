[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# tinyqueue

> Version: `3.0.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

The smallest and simplest priority queue (binary min-heap)

## Install & Import

```bash
cap add tinyqueue
```

```cp
import { defaultCompare } from "tinyqueue";
```

## Core Exported API

- `export fn defaultCompare(comptime T: type, a: T, b: T): i32;`
- `export fn TinyQueue(comptime T: type, comptime compare: (T, T) => i32): type;`
