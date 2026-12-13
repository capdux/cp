[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# num-order

> Version: `1.2.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Numerically consistent cross-type Eq, Ord, and Hash across signed/unsigned ints, floats, rationals, and complex numbers — 1:1 port of crates.io/num-order

## Install & Import

```bash
cap add num-order
```

```cp
import { NumOrd } from "num-order";
```

## Core Exported API

- `export fn NumOrd(comptime T: type): type;`
- `export fn sortNums(comptime T: type, items: []T);`
- `export fn minNum(comptime T: type, a: T, b: T): T;`
- `export fn maxNum(comptime T: type, a: T, b: T): T;`
- `export fn clampNum(comptime T: type, val: T, lo: T, hi: T): T;`
