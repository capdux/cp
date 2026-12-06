# string-argv@0.4.0 (Agent Quickref)

> Parses a string into an argument array to mimic process.argv (bash-compatible quoting) | License: MIT
> Import: `import { ... } from "string-argv";` | Full types: `src/index.d.cp`

## Functions
- `export fn isWhitespaceByte(ch: u8): bool;`
- `export fn parseArgsStringToArgv(alloc: std.mem.Allocator, value: &[]u8, env: (&[]u8)?, file: (&[]u8)?): !ArgvResult;`
- `export fn stringArgv(alloc: std.mem.Allocator, value: &[]u8): !ArgvResult;`
- `export fn parseArgsStringToArgvWithEscapes(alloc: std.mem.Allocator, value: &[]u8, env: (&[]u8)?, file: (&[]u8)?): !ArgvResult;`
