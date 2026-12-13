[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fast-csv

> Version: `5.0.8` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

CSV parser and formatter facade backed by cap:csv and cap:fs

## Install & Import

```bash
cap add fast-csv
```

```cp
import { format } from "fast-csv";
```

## Core Exported API

- `export fn format(alloc: std.mem.Allocator, opts: FormatterOptions): CsvFormatterStream;`
- `export fn write(alloc: std.mem.Allocator, rows: &[]&[]&[]u8, opts: FormatterOptions): ![]u8;`
- `export fn writeToStream(alloc: std.mem.Allocator, rows: &[]&[]&[]u8, opts: FormatterOptions): ![]u8;`
- `export fn writeToBuffer(alloc: std.mem.Allocator, rows: &[]&[]&[]u8, opts: FormatterOptions): ![]u8;`
- `export fn writeToString(alloc: std.mem.Allocator, rows: &[]&[]&[]u8, opts: FormatterOptions): ![]u8;`
- `export fn writeToPath(alloc: std.mem.Allocator, path: &[]u8, rows: &[]&[]&[]u8, opts: FormatterOptions): !void;`
- `export fn parse(alloc: std.mem.Allocator, opts: ParserOptions): CsvParserStream;`
- `export fn parseString(alloc: std.mem.Allocator, input: &[]u8, opts: ParserOptions): ![]CsvRow;`
- `export fn parseStream(alloc: std.mem.Allocator, input: &[]u8, opts: ParserOptions): ![]CsvRow;`
- `export fn parseFile(alloc: std.mem.Allocator, path: &[]u8, opts: ParserOptions): ![]CsvRow;`
