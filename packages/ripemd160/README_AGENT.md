# ripemd160@2.0.3 (Agent Quickref)

> Streaming RIPEMD-160 cryptographic hash API compatible with npm ripemd160 / hash-base. | License: MIT
> Import: `import { ... } from "ripemd160";` | Full types: `src/index.d.cp`
> Deps: `ripemd`

## Types & Constants
- `export enum InputEncoding`
- `export enum DigestEncoding`

## Functions
- `export fn parseInputEncoding(name: string): InputEncoding ! RipemdError;`
- `export fn parseDigestEncoding(name: string): DigestEncoding ! RipemdError;`
- `export fn createHash(): RIPEMD160;`
- `export fn ripemd160(data: &[]u8): [DIGEST_LEN]u8;`
- `export fn ripemd160Hex(data: &[]u8, out: []u8): []u8 ! RipemdError;`
- `export fn ripemd160Base64(data: &[]u8, out: []u8): []u8 ! RipemdError;`
- `export fn verifyHex(data: &[]u8, expected_hex: string): bool;`
