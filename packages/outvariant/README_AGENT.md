# outvariant@1.4.3 (Agent Quickref)

> Type-safe implementation of invariant with positionals (npm outvariant 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "outvariant";` | Full types: `src/index.d.cp`

## Functions
- `export fn isObjectTagString(s: &[]u8): bool;`
- `export fn formatJsonString(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn positionalAsString(allocator: std.mem.Allocator, positional: Positional): ![]u8;`
- `export fn positionalAsNumber(allocator: std.mem.Allocator, positional: Positional): ![]u8;`
- `export fn positionalAsJson(allocator: std.mem.Allocator, positional: Positional): ![]u8;`
- `export fn serializePositional(allocator: std.mem.Allocator, positional: Positional, flag: u8): ![]u8;`
- `export fn isPositionalFlag(ch: u8): bool;`
- `export fn format(allocator: std.mem.Allocator, message: &[]u8, positionals: &[]Positional): ![]u8;`
- `export fn cleanErrorStack(allocator: std.mem.Allocator, stack: &[]u8): ![]u8;`
- `export fn invariantCheck(allocator: std.mem.Allocator, predicate: bool, message: &[]u8, positionals: &[]Positional): !InvariantError?;`
- `export fn invariant(allocator: std.mem.Allocator, predicate: bool, message: &[]u8, positionals: &[]Positional, out_err: (&mut InvariantError)??): void ! OutvariantError;`
- `export fn invariantAs(allocator: std.mem.Allocator, factory: CustomErrorFactory, predicate: bool, message: &[]u8, positionals: &[]Positional, out_err: (&mut CustomInvariantError)??): void ! AnyErr;`
