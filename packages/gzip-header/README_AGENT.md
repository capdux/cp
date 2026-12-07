# gzip-header@1.1.0 (Agent Quickref)

> Decode and encode gzip headers with a CRC-32 reader wrapper — 1:1 port of crates.io/gzip-header | License: MIT OR Apache-2.0
> Import: `import { ... } from "gzip-header";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum FileSystemType`
- `export enum ExtraFlags`

## Functions
- `export fn defaultHostOs(): FileSystemType;`
- `export fn optSliceEql(a: (&[]u8)?, b: (&[]u8)?): bool;`
- `export fn readLeU16(r: auto): !u16;`
- `export fn readGzHeader(alloc: std.mem.Allocator, r: auto): !GzHeader;`
- `export fn readGzHeaderFromSlice(alloc: std.mem.Allocator, data: &[]u8): !GzHeader;`
