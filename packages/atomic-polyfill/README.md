[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# atomic-polyfill

> Version: `1.0.3` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Portable atomic polyfill types (AtomicBool, AtomicInt, AtomicPtr, Ordering, fence) in pure CP (1:1 port of crates.io/atomic-polyfill)

## Install & Import

```bash
cap add atomic-polyfill
```

```cp
import { CompareExchangeResult } from "atomic-polyfill";
```

## Core Exported API

- `export class AtomicBool`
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

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`atomic-polyfill@1.0.3`) (https://github.com/embassy-rs/atomic-polyfill), License: MIT OR Apache-2.0
