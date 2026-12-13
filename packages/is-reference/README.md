[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-reference

> Version: `3.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Determine whether an AST node is a reference. (npm is-reference 1:1 port in pure CP)

## Install & Import

```bash
cap add is-reference
```

```cp
import { isReference } from "is-reference";
```

## Core Exported API

- `export enum NodeType`
- `export class Node`
- `export fn isReference(node: &Node, parent: (&Node)?): bool;`
