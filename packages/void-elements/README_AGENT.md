# void-elements@3.1.0 (Agent Quickref)

> Array and lookup table of void elements defined by the HTML specification. | License: MIT
> Import: `import { ... } from "void-elements";` | Full types: `src/index.d.cp`

## Functions
- `export fn isVoidElement(tag: &[]u8): bool;`
- `export fn isVoidElementIgnoreCase(tag: &[]u8): bool;`
- `export fn allVoidElements(): &[]&[]u8;`
- `export fn lookup(tag: &[]u8): bool?;`
