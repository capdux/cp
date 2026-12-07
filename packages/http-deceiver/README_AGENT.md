# http-deceiver@1.2.7 (Agent Quickref)

> HTTP/1.1 request & response header/chunk packet emitter and parser deceiver | License: MIT
> Import: `import { ... } from "http-deceiver";` | Full types: `src/index.d.cp`

## Functions
- `export fn methodToCode(method: &[]u8): u8?;`
- `export fn codeToMethod(code: u8): (&[]u8)?;`
- `export fn isWordChar(c: u8): bool;`
- `export fn containsUpgradeToken(val: &[]u8): bool;`
- `export fn isUpgradeRequest(method: &[]u8, headers: &[]HeaderPair): bool;`
- `export fn toHeaderList(allocator: std.mem.Allocator, headers: &[]HeaderPair): !&[]&[]u8;`
