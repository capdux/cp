[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# hast-util-parse-selector

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

hast utility to create an element from a simple CSS selector (#id.class1.class2)

## Install & Import

```bash
cap add hast-util-parse-selector
```

```cp
import { parseSelector } from "hast-util-parse-selector";
```

## Core Exported API

- `export class HastProperties`
- `export class HastElement`
- `export fn parseSelector(alloc: std.mem.Allocator, selector: (&[]u8)?, default_tag_name: (&[]u8)?): !HastElement;`
- `export fn parseSelectorDefault(alloc: std.mem.Allocator, selector: (&[]u8)?): !HastElement;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`hast-util-parse-selector@4.0.0`) (https://github.com/syntax-tree/hast-util-parse-selector), License: MIT
