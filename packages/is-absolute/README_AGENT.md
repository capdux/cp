# is-absolute@1.0.0 (Agent Quickref)

> POSIX and Windows absolute, relative, and UNC path checker in pure CP (port of jonschlinkert/is-absolute) | License: MIT
> Import: `import { ... } from "is-absolute";` | Full types: `src/index.d.cp`

## Functions
- `export fn posix(fp: &[]u8): bool;`
- `export fn isUnc(fp: &[]u8): bool;`
- `export fn isRelative(fp: &[]u8): bool;`
- `export fn isRelativePosix(fp: &[]u8): bool;`
- `export fn win32(fp: &[]u8): bool;`
- `export fn isAbsolute(fp: &[]u8): bool;`
