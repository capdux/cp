[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# warning

> Version: `4.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A mirror of Facebook's Warning (formatted development-mode warning logger)

## Install & Import

```bash
cap add warning
```

```cp
import { formatWarning } from "warning";
```

## Core Exported API

- `export fn formatWarning(allocator: std.mem.Allocator, format: &[]u8, args: &[]&[]u8): []u8 ! WarningError;`
- `export fn checkWarning(allocator: std.mem.Allocator, condition: bool, format_opt: (&[]u8)?, args: &[]&[]u8, is_production: bool): ([]u8)? ! WarningError;`
- `export fn warning(allocator: std.mem.Allocator, condition: bool, format_opt: (&[]u8)?, args: &[]&[]u8): ([]u8)? ! WarningError;`
