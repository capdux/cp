[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-arguments

> Version: `1.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Is this an arguments object? It's a harder question than you think.

## Install & Import

```bash
cap add is-arguments
```

```cp
import { isStandardArguments } from "is-arguments";
```

## Core Exported API

- `export class ObjectValue`
- `export fn isStandardArguments(val: ObjectValue, supports_to_string_tag: bool): bool;`
- `export fn isLegacyArguments(val: ObjectValue, supports_to_string_tag: bool): bool;`
- `export fn isArguments(val: ObjectValue): bool;`
