# path-root-regex@0.1.2 (Agent Quickref)

> Regular expression for getting the root of a posix or windows filepath. | License: MIT
> Import: `import { ... } from "path-root-regex";` | Full types: `src/index.d.cp`

## Functions
- `export fn isSlash(c: u8): bool;`
- `export fn pathRootRegex(): &[]u8;`
- `export fn matchPathRoot(filepath: &[]u8): PathRootMatch;`
- `export fn execPathRoot(filepath: &[]u8): &[]u8;`
