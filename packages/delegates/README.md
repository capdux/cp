[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# delegates

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Property and method delegation builder (method, access, getter, setter, fluent)

## Install & Import

```bash
cap add delegates
```

```cp
import { delegate } from "delegates";
```

## Core Exported API

- `export enum DelegationKind`
- `export class DelegationEntry`
- `export class Delegator`
- `export fn delegate(alloc: std.mem.Allocator, proto: &[]u8, target: &[]u8): Delegator;`
