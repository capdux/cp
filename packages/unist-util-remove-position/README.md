[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unist-util-remove-position

> Version: `5.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

unist utility to remove positional info from a syntax tree

## Install & Import

```bash
cap add unist-util-remove-position
```

```cp
import { removeNodePosition } from "unist-util-remove-position";
```

## Core Exported API

- `export class Point`
- `export class Position`
- `export class Options`
- `export class UnistNode`
- `export class UnistTree`
- `export fn removeNodePosition(node: &mut UnistNode, options: Options?);`
- `export fn removePositionAt(tree: &mut UnistTree, root_idx: u32, options: Options?): !void;`
- `export fn removePosition(tree: &mut UnistTree, options: Options?): !void;`
