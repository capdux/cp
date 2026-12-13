[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# escape-goat

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Escape a string for use in HTML or the inverse

## Install & Import

```bash
cap add escape-goat
```

```cp
import { htmlEscape } from "escape-goat";
```

## Core Exported API

- `export fn htmlEscape(allocator: std.mem.Allocator, input: string): ![]u8;`
- `export fn htmlUnescape(allocator: std.mem.Allocator, input: string): ![]u8;`
- `export fn renderTemplate(allocator: std.mem.Allocator, strings: &[]string, values: &[]string, escape: bool): ![]u8;`
- `export fn htmlEscapeTemplate(allocator: std.mem.Allocator, strings: &[]string, values: &[]string): ![]u8;`
- `export fn htmlUnescapeTemplate(allocator: std.mem.Allocator, strings: &[]string, values: &[]string): ![]u8;`
