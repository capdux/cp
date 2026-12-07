# is-wsl@0.4.0 (Agent Quickref)

> Detect if the process is running inside Windows Subsystem for Linux (WSL) | License: MIT
> Import: `import { ... } from "is-wsl";` | Full types: `src/index.d.cp`

## Functions
- `export fn containsMicrosoft(text: &[]u8): bool;`
- `export fn getOsRelease(alloc: std.mem.Allocator): ![]u8;`
- `export fn procVersionIncludesMicrosoft(): bool;`
- `export fn isWslFrom(is_linux: bool, os_release: (&[]u8)?, proc_version: (&[]u8)?, in_docker: bool): bool;`
- `export fn isWsl(): bool;`
- `export fn computeIsWsl(): bool;`
