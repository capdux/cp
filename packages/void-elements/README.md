[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# void-elements

> Version: `3.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Array and lookup table of void elements defined by the HTML specification.

## Install & Import

```bash
cap add void-elements
```

```cp
import { isVoidElement } from "void-elements";
```

## Core Exported API

- `export class VoidElements`
- `export fn isVoidElement(tag: &[]u8): bool;`
- `export fn isVoidElementIgnoreCase(tag: &[]u8): bool;`
- `export fn allVoidElements(): &[]&[]u8;`
- `export fn lookup(tag: &[]u8): bool?;`
