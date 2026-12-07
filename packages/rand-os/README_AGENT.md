# rand-os@0.2.2 (Agent Quickref)

> Interface to the random number generator of the operating system (OsRng) | License: MIT OR Apache-2.0
> Import: `import { ... } from "rand-os";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum OsRngErrorKind`

## Functions
- `export fn getrandom(dest: []u8): OsRngError?;`
- `export fn nextU32ViaFill(rng: &mut OsRng): u32;`
- `export fn nextU64ViaFill(rng: &mut OsRng): u64;`
