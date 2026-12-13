[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# randexp

> Version: `0.7.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Create random strings that match a given regular expression.

## Install & Import

```bash
cap add randexp
```

```cp
import { flipCase } from "randexp";
```

## Core Exported API

- `export class CharRange`
- `export class GroupStore`
- `export class RandExp`
- `export fn flipCase(ch: u8): u8;`
- `export fn addShorthand(set: &mut CharRange, esc: u8): bool;`
- `export fn decodeEscape(pat: string, idx: &mut usize): u8;`
- `export fn randexp(alloc: std.mem.Allocator, pattern: string, flags: string): ![]u8;`
