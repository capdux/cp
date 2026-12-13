[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# expand-template

> Version: `2.0.3` | License: `(MIT OR WTFPL)` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Expand placeholders in a template string

## Install & Import

```bash
cap add expand-template
```

```cp
import { isWhitespace } from "expand-template";
```

## Core Exported API

- `export class ExpandOptions`
- `export class TemplateValue`
- `export class TemplateExpander`
- `export fn isWhitespace(ch: u8): bool;`
- `export fn replacePlaceholder(alloc: std.mem.Allocator, input: &[]u8, left: &[]u8, right: &[]u8, key: &[]u8, value: &[]u8): ![]u8;`
- `export fn createExpander(opts: ExpandOptions?): TemplateExpander;`
- `export fn expandTemplate(alloc: std.mem.Allocator, template: &[]u8, values: &[]TemplateValue, opts: ExpandOptions?): ![]u8;`
