[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# atomic-polyfill

> 版本：`1.0.3` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Portable atomic polyfill types (AtomicBool, AtomicInt, AtomicPtr, Ordering, fence) in pure CP (1:1 port of crates.io/atomic-polyfill)

## 安装与导入

```bash
cap add atomic-polyfill
```

```cp
import { CompareExchangeResult } from "atomic-polyfill";
```

## 核心导出 API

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
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`atomic-polyfill@1.0.3`)，许可证：MIT OR Apache-2.0
