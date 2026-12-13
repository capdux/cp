[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-network-error

> Version: `1.3.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Check if a value is a fetch network error across Chrome, Firefox, Safari, Node/Undici, Bun, Deno, and Cloudflare Workers

## Install & Import

```bash
cap add is-network-error
```

```cp
import { isNetworkError } from "is-network-error";
```

## Core Exported API

- `export class ErrorInfo`
- `export fn isNetworkError(err: ErrorInfo): bool;`
