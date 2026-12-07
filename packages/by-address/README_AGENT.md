# by-address@1.2.1 (Agent Quickref)

> Wrapper types for comparing, ordering, and hashing pointers by address rather than value | License: MIT OR Apache-2.0
> Import: `import { ... } from "by-address";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Order`

## Functions
- `export fn isFatPointerType(comptime T: type): bool;`
- `export fn rawAddr(val: auto): usize;`
- `export fn rawFatLen(val: auto): usize;`
- `export fn cmpUsize(a: usize, b: usize): Order;`
- `export fn hashFat(address: usize, length: usize): u64;`
- `export fn hashThin(address: usize): u64;`
- `export fn ptrEq(a: auto, b: auto): bool;`
- `export fn thinPtrEq(a: auto, b: auto): bool;`
- `export fn ptrCmp(a: auto, b: auto): Order;`
- `export fn thinPtrCmp(a: auto, b: auto): Order;`
- `export fn ByAddress(comptime T: type): type;`
- `export fn ByThinAddress(comptime T: type): type;`
- `export fn byAddress(val: auto): ByAddress(@TypeOf(val));`
- `export fn byThinAddress(val: auto): ByThinAddress(@TypeOf(val));`
- `export fn ByAddressContext(comptime T: type): type;`
- `export fn ByThinAddressContext(comptime T: type): type;`
- `export fn ByAddressHashMap(comptime K: type, comptime V: type): type;`
- `export fn ByThinAddressHashMap(comptime K: type, comptime V: type): type;`
