[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# thunky

> Version: `1.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Delay the evaluation of a paramless function and cache the result with error-retry

## Install & Import

```bash
cap add thunky
```

```cp
import { Thunk } from "thunky";
```

## Core Exported API

- `export enum ThunkState`
- `export fn Thunk(comptime Ctx: type, comptime T: type): type;`
