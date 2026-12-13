[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-wsl

> Version: `0.4.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Detect if the process is running inside Windows Subsystem for Linux (WSL)

## Install & Import

```bash
cap add is-wsl
```

```cp
import { containsMicrosoft } from "is-wsl";
```

## Core Exported API

- `export fn containsMicrosoft(text: &[]u8): bool;`
- `export fn getOsRelease(alloc: std.mem.Allocator): ![]u8;`
- `export fn procVersionIncludesMicrosoft(): bool;`
- `export fn isWslFrom(is_linux: bool, os_release: (&[]u8)?, proc_version: (&[]u8)?, in_docker: bool): bool;`
- `export fn isWsl(): bool;`
- `export fn computeIsWsl(): bool;`
