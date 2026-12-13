[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# has-unicode

> Version: `2.0.1` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Try to guess if your terminal supports unicode

## Install & Import

```bash
cap add has-unicode
```

```cp
import { getEnv } from "has-unicode";
```

## Core Exported API

- `export fn getEnv(name: [:0:const]u8): (&[]u8)?;`
- `export fn hasUnicodeWithEnv(is_win: bool, lc_all: (&[]u8)?, lc_ctype: (&[]u8)?, lang: (&[]u8)?): bool;`
- `export fn hasUnicode(): bool;`
