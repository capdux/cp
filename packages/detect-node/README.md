[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# detect-node

> Version: `2.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Detect Node.JS (as opposite to browser environment) (reliable) (npm detect-node 1:1 port in pure CP)

## Install & Import

```bash
cap add detect-node
```

```cp
import { detectCompileTimeNode } from "detect-node";
```

## Core Exported API

- `export class RuntimeInfo`
- `export fn detectCompileTimeNode(): bool;`
- `export fn detectNodeFromTag(objectTag: &[]u8): bool;`
- `export fn detectNodeFromEnv(hasProcess: bool, processTag: (&[]u8)?): bool;`
- `export fn detectNode(): bool;`
- `export fn detectBrowserEntry(): bool;`
