[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# boolean

> Version: `3.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

boolean converts lots of things to boolean.

## Install & Import

```bash
cap add boolean
```

```cp
import { booleanStr } from "boolean";
```

## Core Exported API

- `export fn booleanStr(value: &[]u8): bool;`
- `export fn isBooleanableStr(value: &[]u8): bool;`
- `export fn boolean(value: BoolInput): bool;`
- `export fn isBooleanable(value: BoolInput): bool;`
