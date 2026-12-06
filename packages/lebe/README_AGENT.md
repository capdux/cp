# lebe@0.5.3 (Agent Quickref)

> Tiny, dead simple, high performance endianness conversions with a generic API — 1:1 port of crates.io/lebe | License: BSD-3-Clause
> Import: `import { ... } from "lebe";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Endianness`

## Functions
- `export fn isLittleEndian(): bool;`
- `export fn isBigEndian(): bool;`
- `export fn nativeEndianness(): Endianness;`
- `export fn swapBytesU8(v: u8): u8;`
- `export fn swapBytesI8(v: i8): i8;`
- `export fn swapBytesU16(v: u16): u16;`
- `export fn swapBytesI16(v: i16): i16;`
- `export fn swapBytesU32(v: u32): u32;`
- `export fn swapBytesI32(v: i32): i32;`
- `export fn swapBytesU64(v: u64): u64;`
- `export fn swapBytesI64(v: i64): i64;`
- `export fn swapBytesU128(v: u128): u128;`
- `export fn swapBytesI128(v: i128): i128;`
- `export fn swapBytesF32(v: f32): f32;`
- `export fn swapBytesF64(v: f64): f64;`
- `export fn u16ToLe(v: u16): u16;`
- `export fn u16ToBe(v: u16): u16;`
- `export fn u16FromLe(v: u16): u16;`
- `export fn u16FromBe(v: u16): u16;`
- `export fn i16ToLe(v: i16): i16;`
- `export fn i16ToBe(v: i16): i16;`
- `export fn i16FromLe(v: i16): i16;`
- `export fn i16FromBe(v: i16): i16;`
- `export fn u32ToLe(v: u32): u32;`
- *(+59 more in `src/index.d.cp`)*
