[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# constant-case

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Transform into a upper case string with an underscore between words

## Install & Import

```bash
cap add constant-case
```

```cp
import { constantCase } from "constant-case";
```

## Core Exported API

- `export fn constantCase(alloc: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
