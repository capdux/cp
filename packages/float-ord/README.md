[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# float-ord

> Version: `0.3.2` | License: `MIT / Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Order floating point numbers into a total ordering with equality, comparison, hashing, and in-place sorting

## Install & Import

```bash
cap add float-ord
```

```cp
import { FloatOrd } from "float-ord";
```

## Core Exported API

- `export fn FloatOrd(comptime T: type): type;`
- `export fn sort(comptime T: type, v: []T);`
