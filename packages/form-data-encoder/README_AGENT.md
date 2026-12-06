# form-data-encoder@4.1.0 (Agent Quickref)

> Spec-compliant RFC 7578 multipart/form-data encoder (npm form-data-encoder 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "form-data-encoder";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum FormValueKind`

## Functions
- `export fn createBoundary(seed: u64): [16]u8;`
- `export fn createDefaultBoundary(allocator: std.mem.Allocator, seed: u64): ![]u8;`
- `export fn escapeName(allocator: std.mem.Allocator, name: &[]u8): ![]u8;`
- `export fn normalizeValue(allocator: std.mem.Allocator, value: &[]u8): ![]u8;`
- `export fn chunk(value: &[]u8): ChunkIterator;`
- `export fn isFile(value: FormValue): bool;`
- `export fn isFormData(form: FormData?): bool;`
- `export fn eqlIgnoreCase(a: &[]u8, b: &[]u8): bool;`
- `export fn freeChunks(allocator: std.mem.Allocator, chunks: [][]u8);`
