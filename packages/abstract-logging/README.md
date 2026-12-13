[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# abstract-logging

> Version: `2.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

No-op structured logger interface (fatal, error, warn, info, debug, trace, child, levels)

## Install & Import

```bash
cap add abstract-logging
```

```cp
import { noop } from "abstract-logging";
```

## Core Exported API

- `export enum LogLevel`
- `export class AbstractLogger`
- `export fn noop(_: &[]u8);`
- `export fn create(): AbstractLogger;`
