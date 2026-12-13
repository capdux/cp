[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ego-tree

> Version: `0.11.1` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Vec-backed ID-tree

## Install & Import

```bash
cap add ego-tree
```

```cp
import { Node } from "ego-tree";
```

## Core Exported API

- `export class NodeId`
- `export class ChildrenSpan`
- `export fn Node(comptime T: type): type;`
- `export fn NodeRef(comptime T: type): type;`
- `export fn NodeMut(comptime T: type): type;`
- `export fn Tree(comptime T: type): type;`
