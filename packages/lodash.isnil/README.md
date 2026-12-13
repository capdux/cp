[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# lodash.isnil

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Checks if a value is null or undefined (migrated from npm/lodash.isnil@4.0.0)

## Install & Import

```bash
cap add lodash.isnil
```

```cp
import { Nullable } from "lodash.isnil";
```

## Core Exported API

- `export enum NilKind`
- `export fn Nullable(comptime T: type): type;`
- `export fn isNil(comptime T: type, value: T?): bool;`
- `export fn isNilTagged(comptime T: type, value: Nullable(T)): bool;`
- `export fn isNilKind(kind: NilKind): bool;`
