[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# sanitize-html

> Version: `2.18.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Clean up user-submitted HTML, preserving allowlisted elements, attributes, URL schemes, classes, and CSS styles

## Install & Import

```bash
cap add sanitize-html
```

```cp
import { isTagAllowed } from "sanitize-html";
```

## Core Exported API

- `export class Frame`
- `export class ParsedTag`
- `export class ParseTagResult`
- `export fn isTagAllowed(name: &[]u8, options: SanitizeOptions): bool;`
- `export fn findTransform(name: &[]u8, options: SanitizeOptions): TagTransform?;`
- `export fn isAttrAllowedForTag(tag_name: &[]u8, attr_name: &[]u8, attr_val: &[]u8, options: SanitizeOptions): bool;`
- `export fn isUrlAttribute(attr_name: &[]u8, options: SanitizeOptions): bool;`
- `export fn parseTagAt(alloc: std.mem.Allocator, input: &[]u8, start: usize, options: SanitizeOptions): ParseTagResult ! SanitizeError;`
- `export fn findClosingTag(input: &[]u8, start_pos: usize, tag_name: &[]u8): usize?;`
- `export fn sanitizeHtml(alloc: std.mem.Allocator, dirty: &[]u8, options: SanitizeOptions): []u8 ! SanitizeError;`
- `export fn sanitizeHtmlInternal(alloc: std.mem.Allocator, dirty: &[]u8, options: SanitizeOptions, base_depth: usize, iframe_fallback_depth: usize): []u8 ! SanitizeError;`
