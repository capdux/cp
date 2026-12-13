[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# opener

> Version: `1.5.2` | License: `WTFPL OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Cross-platform command builder to open files and URLs using the OS default application (migrated from npm/opener@1.5.2)

## Install & Import

```bash
cap add opener
```

```cp
import { detectPlatform } from "opener";
```

## Core Exported API

- `export class OpenerOptions`
- `export class OpenerCommand`
- `export fn detectPlatform(options: OpenerOptions): &[]u8;`
- `export fn escapeWindowsArg(allocator: std.mem.Allocator, value: &[]u8): ![]u8;`
- `export fn buildCommand(allocator: std.mem.Allocator, raw_args: &[]&[]u8, options: OpenerOptions): !OpenerCommand;`
