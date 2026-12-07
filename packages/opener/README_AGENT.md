# opener@1.5.2 (Agent Quickref)

> Cross-platform command builder to open files and URLs using the OS default application (migrated from npm/opener@1.5.2) | License: WTFPL OR MIT
> Import: `import { ... } from "opener";` | Full types: `src/index.d.cp`

## Functions
- `export fn detectPlatform(options: OpenerOptions): &[]u8;`
- `export fn escapeWindowsArg(allocator: std.mem.Allocator, value: &[]u8): ![]u8;`
- `export fn buildCommand(allocator: std.mem.Allocator, raw_args: &[]&[]u8, options: OpenerOptions): !OpenerCommand;`
