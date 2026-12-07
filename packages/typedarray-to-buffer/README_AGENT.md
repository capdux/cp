# typedarray-to-buffer@4.0.0 (Agent Quickref)

> Convert a typed array to a Buffer without a copy (npm typedarray-to-buffer 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "typedarray-to-buffer";` | Full types: `src/index.d.cp`

## Functions
- `export fn typedarrayToBuffer(view: TypedArrayView): []u8;`
- `export fn sliceToBuffer(comptime T: type, arr: []T): []u8;`
- `export fn constSliceToBuffer(comptime T: type, arr: &[]T): &[]u8;`
