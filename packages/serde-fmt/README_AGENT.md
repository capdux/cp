# serde-fmt@1.1.0 (Agent Quickref)

> Lightweight Debug/Display formatter for structured and serializable values — 1:1 port of crates.io/serde_fmt | License: Apache-2.0 OR MIT
> Import: `import { ... } from "serde-fmt";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum FmtError`

## Functions
- `export fn ToDebug(comptime T: type): type;`
- `export fn toDebug(v: auto): ToDebug(@TypeOf(v));`
- `export fn toWriter(v: auto, out: &mut FmtBuffer): !void;`
- `export fn toString(allocator: std.mem.Allocator, v: auto): ![]u8;`
- `export fn toStringPretty(allocator: std.mem.Allocator, v: auto): ![]u8;`
- `export fn shortTypeName(full: &[]u8): &[]u8;`
