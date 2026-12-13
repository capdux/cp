[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# stdin-discarder

> Version: `0.3.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Reference-counted stdin input discarder that preserves Ctrl+C (ETX) SIGINT handling (migrated from npm/stdin-discarder@0.3.2)

## Install & Import

```bash
cap add stdin-discarder
```

```cp
import { example } from "stdin-discarder";
```

## Core Exported API

- `export class StdinState`
- `export class StdinDiscarder`
