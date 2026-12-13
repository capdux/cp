[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# d3-dsv

> Version: `3.0.2` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A parser and formatter for delimiter-separated values, such as CSV and TSV (npm d3-dsv 1:1 port in pure CP)

## Install & Import

```bash
cap add d3-dsv
```

```cp
import { pad } from "d3-dsv";
```

## Core Exported API

- `export class DsvField`
- `export class DsvRow`
- `export class DsvTable`
- `export class DsvRows`
- `export class IsoDate`
- `export class DsvFormat`
- `export class AutoField`
- `export fn pad(allocator: std.mem.Allocator, value: i64, width: usize): ![]u8;`
- `export fn formatYear(allocator: std.mem.Allocator, year: i32): ![]u8;`
- `export fn formatDate(allocator: std.mem.Allocator, date: IsoDate): ![]u8;`
- `export fn inferColumns(allocator: std.mem.Allocator, rows: &[]DsvRow): ![]&[]u8;`
- `export fn unescapeQuotes(allocator: std.mem.Allocator, slice: &[]u8): ![]u8;`
- `export fn dsvFormat(delimiter: u8): DsvFormat;`
- `export fn csvParse(allocator: std.mem.Allocator, text: &[]u8): !DsvTable;`
- `export fn csvParseRows(allocator: std.mem.Allocator, text: &[]u8): !DsvRows;`
- `export fn csvFormat(allocator: std.mem.Allocator, rows: &[]DsvRow, columns: (&[]&[]u8)?): ![]u8;`
- `export fn csvFormatBody(allocator: std.mem.Allocator, rows: &[]DsvRow, columns: (&[]&[]u8)?): ![]u8;`
- `export fn csvFormatRows(allocator: std.mem.Allocator, rows: &[]&[]&[]u8): ![]u8;`
- `export fn csvFormatRow(allocator: std.mem.Allocator, row: &[]&[]u8): ![]u8;`
- `export fn csvFormatValue(allocator: std.mem.Allocator, value: (&[]u8)?): ![]u8;`
- `export fn tsvParse(allocator: std.mem.Allocator, text: &[]u8): !DsvTable;`
- `export fn tsvParseRows(allocator: std.mem.Allocator, text: &[]u8): !DsvRows;`
- `export fn tsvFormat(allocator: std.mem.Allocator, rows: &[]DsvRow, columns: (&[]&[]u8)?): ![]u8;`
- `export fn tsvFormatBody(allocator: std.mem.Allocator, rows: &[]DsvRow, columns: (&[]&[]u8)?): ![]u8;`
- `export fn tsvFormatRows(allocator: std.mem.Allocator, rows: &[]&[]&[]u8): ![]u8;`
- `export fn tsvFormatRow(allocator: std.mem.Allocator, row: &[]&[]u8): ![]u8;`
- `export fn tsvFormatValue(allocator: std.mem.Allocator, value: (&[]u8)?): ![]u8;`
- `export fn parseDigits(s: &[]u8): i32?;`
- `export fn parseIsoDate(s: &[]u8): IsoDate?;`
- `export fn autoTypeValue(raw: &[]u8): AutoValue;`
- `export fn autoType(allocator: std.mem.Allocator, row: DsvRow): ![]AutoField;`
