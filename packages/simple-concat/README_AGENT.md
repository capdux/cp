# simple-concat@1.0.1 (Agent Quickref)

> Super-minimalist version of concat-stream. Less than 15 lines! (npm simple-concat 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "simple-concat";` | Full types: `src/index.d.cp`

## Functions
- `export fn concatChunks(allocator: std.mem.Allocator, chunks: &[]&[]u8): []u8 ! SimpleConcatError;`
- `export fn concat(allocator: std.mem.Allocator, chunks: &[]&[]u8): []u8 ! SimpleConcatError;`
