# concat-stream@2.0.0 (Agent Quickref)

> Writable stream that concatenates strings, byte buffers, uint8arrays, arrays, or objects into a single result | License: MIT
> Import: `import { ... } from "concat-stream";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Encoding`
- `export enum ChunkKind`

## Functions
- `export fn parseEncoding(raw: (&[]u8)?): Encoding;`
- `export fn stringConcat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]u8;`
- `export fn bufferConcat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]u8;`
- `export fn u8Concat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]u8;`
- `export fn arrayConcat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]&[]u8;`
