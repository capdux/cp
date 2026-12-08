# as-slice@0.2.1 (Agent Quickref)

> Generic AsSlice and AsMutSlice slice view adapters for arrays, slices, and pointers in CP (1:1 port of crates.io/as-slice) | License: MIT OR Apache-2.0
> Import: `import { ... } from "as-slice";` | Full types: `src/index.d.cp`

## Functions
- `export fn Element(comptime T: type): type;`
- `export fn isSliceable(comptime T: type): bool;`
- `export fn isMutSliceable(comptime T: type): bool;`
- `export fn asSlice(value: auto): &[]Element(@TypeOf(value));`
- `export fn asMutSlice(value: auto): []Element(@TypeOf(value));`
