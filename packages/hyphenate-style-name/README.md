[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# hyphenate-style-name

> Version: `1.1.0` | License: `BSD-3-Clause` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Hyphenates a camelcased CSS property name

## Install & Import

```bash
cap add hyphenate-style-name
```

```cp
import { hyphenateStyleName } from "hyphenate-style-name";
```

## Core Exported API

- `export fn hyphenateStyleName(alloc: std.mem.Allocator, name: string): ![]u8;`
