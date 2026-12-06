# text-table@0.2.0 (Agent Quickref)

> Generate borderless aligned ASCII text tables with left, right, center, and decimal-point alignment and custom stringLength support (npm text-table 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "text-table";` | Full types: `src/index.d.cp`

## Functions
- `export fn defaultStringLength(s: string): usize;`
- `export fn dotindex(c: string): usize;`
- `export fn containsDot(c: string): bool;`
- `export fn measureLen(s: string, custom_fn: StringLengthFn?): usize;`
- `export fn getAlign(align_spec: &[]u8, ix: usize): u8;`
- `export fn isAsciiSpace(ch: u8): bool;`
- `export fn appendSpaces(buf: &mut std.ArrayList(u8), allocator: std.mem.Allocator, count: usize): !void;`
- `export fn table(allocator: std.mem.Allocator, rows: &[]&[]string, opts: Options): ![]u8;`
