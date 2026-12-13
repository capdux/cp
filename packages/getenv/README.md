[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# getenv

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get and typecast environment variables

## Install & Import

```bash
cap add getenv
```

```cp
import { readProcessEnv } from "getenv";
```

## Core Exported API

- `export class MultiSpec`
- `export class MultiEntry`
- `export class GetEnv`
- `export fn readProcessEnv(var_name: string): string?;`
- `export fn parseInt(value: string): i64 ! GetEnvError;`
- `export fn parseFloat(value: string): f64 ! GetEnvError;`
- `export fn parseBool(value: string): bool ! GetEnvError;`
- `export fn parseBoolish(value: string): bool ! GetEnvError;`
- `export fn convertValue(value_type: ValueType, value: string): TypedValue ! GetEnvError;`
