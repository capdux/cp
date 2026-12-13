[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# crelt

> Version: `1.0.7` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Compact declarative DOM/HTML element node builder

## Install & Import

```bash
cap add crelt
```

```cp
import { add } from "crelt";
```

## Core Exported API

- `export class Attr`
- `export class Element`
- `export class Child`
- `export fn add(alloc: std.mem.Allocator, elt: &mut Element, child: Child): !void;`
- `export fn crelt(alloc: std.mem.Allocator, tag: string, attrs: &[]Attr, children: &[]Child): !&mut Element;`
