# elliptic@6.6.1 (Agent Quickref)

> Fast elliptic-curve cryptography in pure CP (ECDSA, ECDH, EdDSA, secp256k1, NIST P-192/P-224/P-256/P-384/P-521, Curve25519, Ed25519) | License: MIT
> Import: `import { ... } from "elliptic";` | Full types: `src/index.d.cp`

## Functions
- `export fn ec(curve_name: string): !EC;`
- `export fn eddsa(curve_name: string): !EdDSA;`
- `export fn rand(alloc: std.mem.Allocator, len: usize): ![]u8;`
