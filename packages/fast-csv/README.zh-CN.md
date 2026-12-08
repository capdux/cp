[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# fast-csv

> 版本：`5.0.8` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

CSV parser and formatter facade backed by cap:csv and cap:fs

## 安装与导入

```bash
cap add fast-csv
```

```cp
import { format } from "fast-csv";
```

## 核心导出 API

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
