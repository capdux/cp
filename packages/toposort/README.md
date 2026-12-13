[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# toposort

> Version: `2.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Topological sort of directed acyclic graphs (like dependency lists)

## Install & Import

```bash
cap add toposort
```

```cp
import { toposort } from "toposort";
```

## Core Exported API

- `export class Edge`
- `export fn toposort(allocator: std.mem.Allocator, edges: &[]Edge): []&[]u8 ! ToposortError;`
- `export fn array(allocator: std.mem.Allocator, nodes: &[]&[]u8, edges: &[]Edge): []&[]u8 ! ToposortError;`
- `export fn visit(node: &[]u8, idx: usize, cursor: &mut usize, sorted: []&[]u8, visited: []bool, nodes_hash: &std.StringHashMap(usize), outgoing_edges: &std.StringHashMap(std.ArrayList([]const u8)), predecessors: &mut std.StringHashMap(void)): void ! ToposortError;`
- `export fn uniqueNodes(allocator: std.mem.Allocator, edges: &[]Edge): !&[]&[]u8;`
