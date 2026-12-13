[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# boxcar

> Version: `0.2.14` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Lock-free concurrent append-only Vec with bucketed power-of-two storage — 1:1 port of crates.io/boxcar

## Install & Import

```bash
cap add boxcar
```

```cp
import { Vec } from "boxcar";
```

## Core Exported API

- `export fn Vec(comptime T: type): type;`
- `export fn Iter(comptime T: type): type;`
- `export fn IterMut(comptime T: type): type;`
- `export fn ValuesIter(comptime T: type): type;`
- `export fn IntoIter(comptime T: type): type;`
