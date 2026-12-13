[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# pulldown-cmark-escape

> Version: `0.11.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

An escape library for HTML created in the pulldown-cmark project — 1:1 port of crates.io/pulldown-cmark-escape

## Install & Import

```bash
cap add pulldown-cmark-escape
```

```cp
import { createHtmlEscapeTable } from "pulldown-cmark-escape";
```

## Core Exported API

- `export class StringWriter`
- `export class IoWriter`
- `export class FmtWriter`
- `export fn createHtmlEscapeTable(body: bool): [256]u8;`
- `export fn escapeHref(w: auto, s: &[]u8): !void;`
- `export fn escapeHtml(w: auto, s: &[]u8): !void;`
- `export fn escapeHtmlBodyText(w: auto, s: &[]u8): !void;`
- `export fn escapeHtmlScalar(w: auto, s: &[]u8, table: &[256]u8): !void;`
- `export fn createSimdLookup(): [16]u8;`
- `export fn computeSpecialMask(bytes: &[]u8, offset: usize): u16;`
- `export fn escapeHtmlSimd(w: auto, s: &[]u8, table: &[256]u8): !void;`
- `export fn escapeHrefToString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn escapeHtmlToString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn escapeHtmlBodyTextToString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
