[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fast-decode-uri-component

> Version: `1.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fast and safe decodeURIComponent

## Install & Import

```bash
cap add fast-decode-uri-component
```

```cp
import { hexCodeToInt } from "fast-decode-uri-component";
```

## Core Exported API

- `export fn hexCodeToInt(c: u8, shift: u3): u8;`
- `export fn findPercent(uri: &[]u8, start: usize): usize?;`
- `export fn decodeURIComponent(allocator: std.mem.Allocator, uri: &[]u8): !([]u8)?;`
- `export fn fastDecodeURIComponent(allocator: std.mem.Allocator, uri: &[]u8): !([]u8)?;`
