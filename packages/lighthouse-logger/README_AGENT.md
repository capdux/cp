# lighthouse-logger@2.0.2 (Agent Quickref)

> Structured Lighthouse logger with level filtering, status/warning events, ANSI helpers, protocol truncation, and timing entries (migrated from npm/lighthouse-logger@2.0.2) | License: Apache-2.0
> Import: `import { ... } from "lighthouse-logger";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum LogLevel`
- `export enum EventKind`

## Functions
- `export fn greenify(allocator: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn redify(allocator: std.mem.Allocator, text: &[]u8): ![]u8;`
