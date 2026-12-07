# hmac-drbg@1.0.1 (Agent Quickref)

> Deterministic random bit generator (HMAC-DRBG, NIST SP 800-90A) in pure CP | License: MIT
> Import: `import { ... } from "hmac-drbg";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Encoding`

## Functions
- `export fn hmacStrength(alg: HashAlg): usize;`
- `export fn hexNibble(c: u8): !u8;`
- `export fn decodeInput(alloc: std.mem.Allocator, data: &[]u8, enc: Encoding): ![]u8;`
