[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# emojis-list

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Complete list of 3075 standard Unicode emoji sequences with lookup utilities

## Install & Import

```bash
cap add emojis-list
```

```cp
import { len } from "emojis-list";
```

## Core Exported API

- `export fn len(): usize;`
- `export fn get(index: usize): string?;`
- `export fn indexOf(emoji: string): usize?;`
- `export fn isEmoji(s: string): bool;`
- `export fn countMatchingPrefix(prefix: string): usize;`
