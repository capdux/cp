# pino-pretty@13.2.0 (Agent Quickref)

> Prettifier for Pino NDJSON logs with ANSI colorization, timestamp formatting, custom levels, key filtering, single-line mode, and error stack formatting | License: MIT
> Import: `import { ... } from "pino-pretty";` | Full types: `src/index.d.cp`

## Functions
- `export fn prettyFactory(allocator: std.mem.Allocator, options: PrettyOptions): !PrettyFactory;`
- `export fn prettyFactoryDeinit(factory: &mut PrettyFactory, allocator: std.mem.Allocator);`
- `export fn extractNumericLevel(logObj: &std.json.ObjectMap, ctx: &PrettyContext, allocator: std.mem.Allocator): !i64?;`
- `export fn isScalarJson(val: std.json.Value): bool;`
- `export fn prettyLine(allocator: std.mem.Allocator, factory: &PrettyFactory, inputLine: string): !string?;`
- `export fn prettyStream(allocator: std.mem.Allocator, factory: &PrettyFactory, ndjsonInput: string): !string;`
- `export fn build(allocator: std.mem.Allocator, options: PrettyOptions): !PrettyFactory;`
