# console-log@1.1.0 (Agent Quickref)

> Logger adapter formatting records for web/console output with optional CSS styling (crates.io/console_log@1.1.0) | License: MIT OR Apache-2.0
> Import: `import { ... } from "console-log";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum LogLevel`
- `export enum LevelFilter`
- `export enum ConsoleMethod`

## Functions
- `export fn formatPlain(allocator: std.mem.Allocator, record: &LogRecord): !FormattedLog;`
- `export fn formatStyled(allocator: std.mem.Allocator, record: &LogRecord, style: &Style): !FormattedLog;`
