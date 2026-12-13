[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ascii-canvas

> Version: `4.0.0` | License: `Apache-2.0/MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Simple canvas for drawing box-drawing lines and ANSI-styled text with shifted/styled views in pure CP (ported 1:1 from Rust ascii-canvas 4.0.0)

## Install & Import

```bash
cap add ascii-canvas
```

```cp
import { ansiFgCode } from "ascii-canvas";
```

## Core Exported API

- `export enum TermColor`
- `export enum TermAttr`
- `export class AnsiTerminal`
- `export class Style`
- `export class StyleCursor`
- `export class Range`
- `export class Point`
- `export class Row`
- `export class AsciiCanvas`
- `export class ShiftedView`
- `export class StyleView`
- `export fn ansiFgCode(color: TermColor): &[]u8;`
- `export fn ansiBgCode(color: TermColor): &[]u8;`
- `export fn ansiAttrCode(a: TermAttr): &[]u8;`
- `export fn boxCharForDirs(dirs: u8): u21;`
- `export fn dirsForBoxChar(ch: u21): u8?;`
- `export fn addDirs(old_ch: u21, new_dirs: u8): u21;`
