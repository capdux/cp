# crypto-random-string@6.0.0 (Agent Quickref)

> Generate a cryptographically strong random string (npm crypto-random-string 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "crypto-random-string";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum RandomStringType`

## Functions
- `export fn fillWithRandomBytes(buf: []u8);`
- `export fn parseTypeName(name: &[]u8): RandomStringType?;`
- `export fn generateForCustomCharacters(alloc: std.mem.Allocator, length: usize, raw_chars: &[]u8): ![]u8;`
- `export fn cryptoRandomString(alloc: std.mem.Allocator, opts: Options): ![]u8;`
