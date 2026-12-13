[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-regexp

> Version: `3.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Check if a value is a regular expression (npm is-regexp@3.1.0 1:1 port in pure CP)

## Install & Import

```bash
cap add is-regexp
```

```cp
import { isRegexpTag } from "is-regexp";
```

## Core Exported API

- `export enum ValueKind`
- `export class ValueTag`
- `export fn isRegexpTag(tag: &[]u8): bool;`
- `export fn isRegexp(value: ValueTag): bool;`
- `export fn isRegexpLiteral(input: &[]u8): bool;`
