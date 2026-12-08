# blake3-wasm@3.0.0 (Agent Quickref)

> BLAKE3 hashing, keyed MAC, and key derivation with streaming API (npm/blake3-wasm@3.0.0) | License: MIT
> Import: `import { ... } from "blake3-wasm";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum DigestEncoding`

## Functions
- `export fn load(): bool;`
- `export fn isLoaded(): bool;`
- `export fn createHash(): NodeHash;`
- `export fn createKeyed(key: &[]u8): !NodeHash;`
- `export fn createDeriveKey(context: &[]u8): NodeHash;`
- `export fn hashInto(input: &[]u8, out: []u8);`
- `export fn hash(allocator: std.mem.Allocator, input: &[]u8, opts: DigestOptions): ![]u8;`
- `export fn hashHex(input: &[]u8): string;`
- `export fn keyedHashInto(key: &[]u8, input: &[]u8, out: []u8): !void;`
- `export fn keyedHash(allocator: std.mem.Allocator, key: &[]u8, input: &[]u8, opts: DigestOptions): ![]u8;`
- `export fn keyedHashHex(key: &[]u8, input: &[]u8): string?;`
- `export fn deriveKeyInto(context: &[]u8, material: &[]u8, out: []u8);`
- `export fn deriveKey(allocator: std.mem.Allocator, context: &[]u8, material: &[]u8, opts: DigestOptions): ![]u8;`
- `export fn encodeHexAlloc(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;`
