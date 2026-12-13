[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ssf

> Version: `0.11.2` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Format data using Excel/Spreadsheet Number Format (SSF) rules

## Install & Import

```bash
cap add ssf
```

```cp
import { defaultMap } from "ssf";
```

## Core Exported API

- `export class FormatTable`
- `export class ChosenFmt`
- `export class Token`
- `export fn defaultMap(idx: usize): usize;`
- `export fn defaultStr(idx: usize): (&[]u8)?;`
- `export fn splitFmt(allocator: std.mem.Allocator, fmt: &[]u8): ![]&[]u8;`
- `export fn checkCondition(v: f64, section: &[]u8): bool?;`
- `export fn chooseFmt(allocator: std.mem.Allocator, f: &[]u8, v: Value): !ChosenFmt;`
- `export fn evalFmt(allocator: std.mem.Allocator, fmt: &[]u8, v: Value, opts: Options, flen: usize): ![]u8;`
- `export fn generalFmt(allocator: std.mem.Allocator, v: Value): ![]u8;`
- `export fn format(allocator: std.mem.Allocator, fmt: &[]u8, v: Value, opts: Options): ![]u8;`
- `export fn formatId(allocator: std.mem.Allocator, table: &FormatTable, fmtId: usize, v: Value, opts: Options): ![]u8;`
