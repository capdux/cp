# aliasable@0.1.3 (Agent Quickref)

> Basic aliasable (non-Unique) pointer, Box, Vec, and String types — 1:1 port of crates.io/aliasable | License: MIT
> Import: `import { ... } from "aliasable";` | Full types: `src/index.d.cp`

## Functions
- `export fn Pin(comptime P: type): type;`
- `export fn AliasableMut(comptime T: type): type;`
- `export fn UniqueBox(comptime T: type): type;`
- `export fn AliasableBox(comptime T: type): type;`
- `export fn UniqueVec(comptime T: type): type;`
- `export fn AliasableVec(comptime T: type): type;`
- `export fn isStableDeref(comptime T: type): bool;`
- `export fn isAliasableDeref(comptime T: type): bool;`
