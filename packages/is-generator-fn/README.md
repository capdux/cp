[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-generator-fn

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Check if something is a generator function

## Install & Import

```bash
cap add is-generator-fn
```

```cp
import { isGeneratorSource } from "is-generator-fn";
```

## Core Exported API

- `export class FnValue`
- `export fn isGeneratorSource(source: string): bool;`
- `export fn isGeneratorFunction(val: FnValue): bool;`
