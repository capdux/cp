[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# rope-sequence

> Version: `1.3.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A persistent sequence data structure represented as a mostly-balanced tree (npm rope-sequence 1:1 port in pure CP)

## Install & Import

```bash
cap add rope-sequence
```

```cp
import { appendNodes } from "rope-sequence";
```

## Core Exported API

- `export enum RopeNodeKind`
- `export class RopeNode`
- `export class RopeSequence`
- `export fn appendNodes(comptime T: type, allocator: std.mem.Allocator, a: &RopeNode<T>, b: &RopeNode<T>): !&RopeNode<T>;`
