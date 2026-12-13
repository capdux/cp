[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# enabled

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Check if a certain debug flag is enabled — 1:1 port of npm/enabled

## Install & Import

```bash
cap add enabled
```

```cp
import { isDelimiter } from "enabled";
```

## Core Exported API

- `export fn isDelimiter(ch: u8): bool;`
- `export fn matchPattern(pattern: &[]u8, text: &[]u8): bool;`
- `export fn enabled(name: &[]u8, variable: &[]u8): bool;`
