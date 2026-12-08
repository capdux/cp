# atomic-polyfill@1.0.3 (Agent Quickref)

> Portable atomic polyfill types (AtomicBool, AtomicInt, AtomicPtr, Ordering, fence) in pure CP (1:1 port of crates.io/atomic-polyfill) | License: MIT OR Apache-2.0
> Import: `import { ... } from "atomic-polyfill";` | Full types: `src/index.d.cp`

## Functions
- `export fn CompareExchangeResult(comptime T: type): type;`
- `export fn fence(order: Ordering);`
- `export fn compilerFence(order: Ordering);`
- `export fn spinLoopHint();`
- `export fn AtomicInt(comptime T: type): type;`
- `export fn AtomicPtr(comptime T: type): type;`
- `export fn atomicBitSetU32(target: &mut AtomicU32, bit_index: u5, order: Ordering): bool;`
- `export fn atomicBitClearU32(target: &mut AtomicU32, bit_index: u5, order: Ordering): bool;`
- `export fn atomicBitToggleU32(target: &mut AtomicU32, bit_index: u5, order: Ordering): bool;`
- `export fn atomicSaturatingAddU32(target: &mut AtomicU32, delta: u32): u32;`
- `export fn atomicSaturatingSubU32(target: &mut AtomicU32, delta: u32): u32;`
- `export fn atomicAcquireFlag(flag: &mut AtomicBool): bool;`
- `export fn atomicReleaseFlag(flag: &mut AtomicBool);`
