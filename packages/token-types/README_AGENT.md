# token-types@6.2.0 (Agent Quickref)

> Typed binary token readers and writers (INT8..64, UINT8..64, Float16/32/64/80 LE/BE, StringType, AnsiStringType, Uint8ArrayType, IgnoreType) (npm token-types 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "token-types";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum StringEncoding`

## Functions
- `export fn decodeFloat80(sign_exp: u16, significand: u64): f64;`
- `export fn encodeFloat80(value: f64): struct { sign_exp: u16, significand: u64 };`
- `export fn parseEncoding(label: &[]u8): StringEncoding;`
