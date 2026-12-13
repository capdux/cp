[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# handle-thing

> Version: `2.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Wrap any duplex stream as a libuv-style socket handle with intrusive request queue, readStart/readStop, writeBuffer, and shutdown (migrated from npm/handle-thing@2.0.1)

## Install & Import

```bash
cap add handle-thing
```

```cp
import { example } from "handle-thing";
```

## Core Exported API

- `export class HandleOptions`
- `export class Handle`
