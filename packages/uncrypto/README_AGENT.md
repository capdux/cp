# uncrypto@0.1.3 (Agent Quickref)

> Universal WebCrypto-compatible API (getRandomValues, randomUUID, subtle digest/HMAC) reusing built-in cap:crypto (migrated from npm/uncrypto@0.1.3) | License: MIT
> Import: `import { ... } from "uncrypto";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum DigestAlgorithm`

## Functions
- `export fn parseAlgorithm(name: &[]u8): !DigestAlgorithm;`
- `export fn getRandomValues(out: []u8): []u8;`
- `export fn randomUUID(): &[]u8;`
- `export fn subtleDigest(allocator: std.mem.Allocator, algo_name: &[]u8, data: &[]u8): ![]u8;`
- `export fn subtleSignHmac(allocator: std.mem.Allocator, hash_name: &[]u8, key: &[]u8, data: &[]u8): ![]u8;`
- `export fn subtleVerifyHmac(allocator: std.mem.Allocator, hash_name: &[]u8, key: &[]u8, signature: &[]u8, data: &[]u8): !bool;`
