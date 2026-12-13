[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# js-beautify

> Version: `2.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Beautifier for JavaScript, CSS, and HTML with unpackers in pure CP

## Install & Import

```bash
cap add js-beautify
```

```cp
import { beautify } from "js-beautify";
```

## Core Exported API

- `export fn beautify(allocator: std.mem.Allocator, source_text: &[]u8, options: JsOptions): ![]u8;`
- `export fn js(allocator: std.mem.Allocator, source_text: &[]u8, options: JsOptions): ![]u8;`
- `export fn css(allocator: std.mem.Allocator, source_text: &[]u8, options: CssOptions): ![]u8;`
- `export fn html(allocator: std.mem.Allocator, source_text: &[]u8, options: HtmlOptions): ![]u8;`
- `export fn js_beautify(allocator: std.mem.Allocator, source_text: &[]u8, options: JsOptions): ![]u8;`
- `export fn css_beautify(allocator: std.mem.Allocator, source_text: &[]u8, options: CssOptions): ![]u8;`
- `export fn html_beautify(allocator: std.mem.Allocator, source_text: &[]u8, options: HtmlOptions): ![]u8;`
