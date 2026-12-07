# upper-case@3.0.0 (Agent Quickref)

> Transform into upper case string | License: MIT
> Import: `import { ... } from "upper-case";` | Full types: `src/index.d.cp`

## Functions
- `export fn startsWithAt(s: string, pos: usize, prefix: string): bool;`
- `export fn upperCodepoint(cp: u32): u32;`
- `export fn upperCase(allocator: std.mem.Allocator, str: string): ![]u8;`
- `export fn localeUpperCase(allocator: std.mem.Allocator, str: string, locale: string): ![]u8;`
