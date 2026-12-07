# is-executable@1.0.6 (Agent Quickref)

> Check if a path is an executable file — 1:1 port of crates.io/is_executable | License: MIT OR Apache-2.0
> Import: `import { ... } from "is-executable";` | Full types: `src/index.d.cp`

## Functions
- `export fn is_executable(path: &[]u8): bool;`
- `export fn isExecutable(path: &[]u8): bool;`
- `export fn unixIsExecutable(path: &[]u8): bool;`
- `export fn pathExtension(path: &[]u8): (&[]u8)?;`
- `export fn matchesPathext(path: &[]u8, pathext: &[]u8): bool;`
- `export fn isValidWindowsBinaryType(binary_type: u32): bool;`
- `export fn windowsIsExecutable(path: &[]u8): bool;`
- `export fn wasmIsExecutable(_path: &[]u8): bool;`
