[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# kuler

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Color your terminal using CSS/hex color codes — 1:1 port of npm/kuler

## Install & Import

```bash
cap add kuler
```

```cp
import { hexDigit } from "kuler";
```

## Core Exported API

- `export class Kuler`
- `export fn hexDigit(ch: u8): u8;`
- `export fn parseHexByte(hi: u8, lo: u8): u8;`
- `export fn parseHex(color: &[]u8): [3]u8;`
- `export fn ansiCode(r: f64, g: f64, b: f64): u8;`
- `export fn rgbToAnsi(r: u8, g: u8, b: u8): u8;`
- `export fn kuler(text: &[]u8): Kuler;`
- `export fn kulerStyle(allocator: std.mem.Allocator, text: &[]u8, color: &[]u8): ![]u8;`
