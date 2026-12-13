[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# flow-enums-runtime

> Version: `0.0.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Meta Flow Enums runtime: Mirrored, cast, isValid, members, getName

## Install & Import

```bash
cap add flow-enums-runtime
```

```cp
import { createEnum } from "flow-enums-runtime";
```

## Core Exported API

- `export class EnumEntry`
- `export class FlowEnum`
- `export fn createEnum(allocator: std.mem.Allocator, entries: &[]EnumEntry): !FlowEnum;`
- `export fn Mirrored(allocator: std.mem.Allocator, member_names: &[]&[]u8): !FlowEnum;`
