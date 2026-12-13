[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# nice-try

> Version: `5.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Tries to execute a function and discards any error that occurs

## Install & Import

```bash
cap add nice-try
```

```cp
import { niceTry } from "nice-try";
```

## Core Exported API

- `export fn niceTry(comptime T: type, func: &() => T ! AnyErr): T?;`
- `export fn niceTryWith(comptime A: type, comptime T: type, arg: A, func: &(A) => T ! AnyErr): T?;`
- `export fn niceTryOr(comptime T: type, func: &() => T ! AnyErr, fallback: T): T;`
- `export fn niceTryOrWith(comptime A: type, comptime T: type, arg: A, func: &(A) => T ! AnyErr, fallback: T): T;`
- `export fn niceTryVoid(func: &() => void ! AnyErr): bool;`
