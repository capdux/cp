[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# dependency-graph

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Simple dependency graph with topological sort and cycle detection.

## Install & Import

```bash
cap add dependency-graph
```

```cp
import { findIndex } from "dependency-graph";
```

## Core Exported API

- `export class DepGraphOptions`
- `export class DfsFrame`
- `export class DepGraph`
- `export fn findIndex(list: &[]&[]u8, target: &[]u8): usize?;`
- `export fn removeFromList(list: &mut std.ArrayListUnmanaged([]const u8), target: &[]u8);`
- `export fn formatCycleError(allocator: std.mem.Allocator, cycle_path: &[]&[]u8): ![]u8;`
