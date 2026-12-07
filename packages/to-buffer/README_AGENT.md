# to-buffer@1.2.2 (Agent Quickref)

> Convert a string, byte slice, numeric array, or view into an owned byte buffer with encoding support | License: MIT
> Import: `import { ... } from "to-buffer";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Encoding`

## Functions
- `export fn hexVal(c: u8): u8?;`
- `export fn fromString(allocator: std.mem.Allocator, data: &[]u8, encoding: Encoding): []u8 ! ToBufferError;`
- `export fn fromNumberArray(allocator: std.mem.Allocator, items: &[]f64): []u8 ! ToBufferError;`
- `export fn toBuffer(allocator: std.mem.Allocator, input: BufferInput, encoding: Encoding): []u8 ! ToBufferError;`
