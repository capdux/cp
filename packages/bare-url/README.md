[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# bare-url

> Version: `2.7.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

WHATWG URL and URLSearchParams implementation for Bare / CP

## Install & Import

```bash
cap add bare-url
```

```cp
import { parse } from "bare-url";
```

## Core Exported API

- `export fn parse(allocator: std.mem.Allocator, input: &[]u8, base: (&[]u8)?): BareURL?;`
- `export fn canParse(allocator: std.mem.Allocator, input: &[]u8, base: (&[]u8)?): bool;`
- `export fn format(allocator: std.mem.Allocator, parts: UrlFormatParts): ![]u8;`
