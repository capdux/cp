# format@1.0.1 (Agent Quickref)

> printf-like string formatting (%s, %d, %i, %f, %j, %o, %b, %c, %x, %X, %%) with precision and extra args | License: MIT
> Import: `import { ... } from "format";` | Full types: `src/index.d.cp`

## Functions
- `export fn argAsInt(arg: FormatArg): i64;`
- `export fn argAsFloat(arg: FormatArg): f64;`
- `export fn appendArgStr(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: FormatArg): !void;`
- `export fn appendArgJson(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: FormatArg): !void;`
- `export fn appendFixedFloat(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), raw: f64, prec: usize, leading_zero: bool): !void;`
- `export fn format(alloc: std.mem.Allocator, fmt: &[]u8, args: &[]FormatArg): ![]u8;`
- `export fn vsprintf(alloc: std.mem.Allocator, fmt: &[]u8, args: &[]FormatArg): ![]u8;`
