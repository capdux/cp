# hex-literal@1.1.0 (Agent Quickref)

> Compile-time and runtime hexadecimal string literal decoder into byte arrays (migrated from crates.io/hex-literal@1.1.0) | License: MIT OR Apache-2.0
> Import: `import { ... } from "hex-literal";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum HexErrorKind`

## Functions
- `export fn nextHexChar(input: &[]u8, start_pos: usize): !StepResult?;`
- `export fn nextByte(input: &[]u8, pos: usize): !StepResult?;`
- `export fn hexLen(strings: &[]&[]u8): !usize;`
- `export fn hexLenOne(input: &[]u8): !usize;`
- `export fn decodeInto(strings: &[]&[]u8, out: []u8): !usize;`
- `export fn decodeOneInto(input: &[]u8, out: []u8): !usize;`
