# invariant@2.2.4 (Agent Quickref)

> A way to provide descriptive errors in development but generic errors in production with sprintf-style %s formatting (npm invariant 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "invariant";` | Full types: `src/index.d.cp`

## Functions
- `export fn setProduction(prod: bool);`
- `export fn isProduction(): bool;`
- `export fn formatMessage(allocator: std.mem.Allocator, format: string, args: &[]string): ![]u8;`
- `export fn formatMessageBuf(buf: []u8, format: string, args: &[]string): usize;`
- `export fn checkWithEnv(allocator: std.mem.Allocator, condition: bool, format: string?, args: &[]string, is_prod: bool): !Violation?;`
- `export fn check(allocator: std.mem.Allocator, condition: bool, format: string?, args: &[]string): !Violation?;`
- `export fn invariant(condition: bool, format: string?, args: &[]string): !void;`
- `export fn check6(allocator: std.mem.Allocator, condition: bool, format: string?, a: string?, b: string?, c: string?, d: string?, e: string?, f: string?): !Violation?;`
