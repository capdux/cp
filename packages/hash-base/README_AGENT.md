# hash-base@3.1.2 (Agent Quickref)

> Abstract base class for hash-streams with block buffering and 128-bit bit-length tracking | License: MIT
> Import: `import { ... } from "hash-base";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Encoding`

## Functions
- `export fn toBuffer(alloc: std.mem.Allocator, data: &[]u8, encoding: Encoding): []u8 ! HashBaseError;`
- `export fn encodeDigest(alloc: std.mem.Allocator, raw: &[]u8, encoding: Encoding): []u8 ! HashBaseError;`
- `export fn decodeHexNibble(c: u8): u8?;`
