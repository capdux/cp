# fast-csv@5.0.8 (Agent Quickref)

> CSV parser and formatter facade backed by cap:csv and cap:fs | License: MIT
> Import: `import { ... } from "fast-csv";` | Full types: `src/index.d.cp`

## Functions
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
