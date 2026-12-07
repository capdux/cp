# camelize@1.0.1 (Agent Quickref)

> Recursively transform key strings to camel-case (pure CP 1:1 port of npm camelize). | License: MIT
> Import: `import { ... } from "camelize";` | Full types: `src/index.d.cp`

## Functions
- `export fn isWordChar(c: u8): bool;`
- `export fn camelCase(alloc: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn walk(alloc: std.mem.Allocator, val: std.json.Value): !std.json.Value;`
- `export fn camelize(alloc: std.mem.Allocator, val: std.json.Value): !std.json.Value;`
