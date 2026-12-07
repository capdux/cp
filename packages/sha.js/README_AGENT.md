# sha.js@2.4.12 (Agent Quickref)

> Streaming SHA-0, SHA-1, SHA-224, SHA-256, SHA-384, and SHA-512 hash algorithms | License: (MIT AND BSD-3-Clause)
> Import: `import { ... } from "sha.js";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ShaAlgorithm`

## Functions
- `export fn sha(algorithm: &[]u8): !ShaHash;`
- `export fn digestHex(alloc: std.mem.Allocator, algorithm: &[]u8, data: &[]u8): ![]u8;`
- `export fn isSupported(algorithm: &[]u8): bool;`
