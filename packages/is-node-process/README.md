[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-node-process

> Version: `1.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Reliably determines if the code is running in Node.js (npm is-node-process 1:1 port in pure CP)

## Install & Import

```bash
cap add is-node-process
```

```cp
import { isNodeProcessWith } from "is-node-process";
```

## Core Exported API

- `export class RuntimeEnv`
- `export fn isNodeProcessWith(env: RuntimeEnv): bool;`
- `export fn isNodeProcess(): bool;`
