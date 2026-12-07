# path-root@0.1.1 (Agent Quickref)

> Get the root of a posix or windows filepath. | License: MIT
> Import: `import { ... } from "path-root";` | Full types: `src/index.d.cp`

## Functions
- `export fn pathRoot(filepath: &[]u8): &[]u8;`
- `export fn pathRootOpt(filepath: (&[]u8)?): !&[]u8;`
- `export fn pathRootParts(filepath: &[]u8): PathRootMatch;`
- `export fn hasPathRoot(filepath: &[]u8): bool;`
