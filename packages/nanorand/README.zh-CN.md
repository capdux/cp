[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# nanorand

> 版本：`0.8.0` | 许可证：`Zlib` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast, zero-dependency random number generation (WyRand, Pcg64, ChaCha8/12/20, BufferedRng, Rng trait, generateRange, shuffle, fillBytes) — 1:1 port of crates.io/nanorand

## 安装与导入

```bash
cap add nanorand
```

```cp
import { nextEntropyWord } from "nanorand";
```

## 核心导出 API

- `export enum BoundKind`
- `export fn nextEntropyWord(): u64;`
- `export fn seedSystemEntropy(seed: u64);`
- `export fn systemEntropy(out: []u8);`
- `export fn rdseedEntropy(out: []u8): usize?;`
- `export fn backupEntropy(out: []u8);`
- `export fn u64ToNeBytes(v: u64): [8]u8;`
- `export fn u64FromNeBytes(b: &[]u8): u64;`
- `export fn u32ToNeBytes(v: u32): [4]u8;`
- `export fn u32FromNeBytes(b: &[]u8): u32;`
- `export fn u16FromNeBytes(b: &[]u8): u16;`
- `export fn u128FromNeBytes(b: &[]u8): u128;`
- `export fn rotl32(v: u32, shift: u5): u32;`
- `export fn satAddU64(a: u64, b: u64): u64;`
- `export fn satSubU64(a: u64, b: u64): u64;`
- `export fn satAddI64(a: i64, b: i64): i64;`
- `export fn satSubI64(a: i64, b: i64): i64;`
- `export fn chachaQuarterRound(state: []u32, a: usize, b: usize, c: usize, d: usize);`
- `export fn chachaPack(unpacked: &[]u8, idx: usize): u32;`
- `export fn chachaBlock(input: [16]u32, rounds: u8): [16]u32;`
- `export fn chachaInit(key: [32]u8, ctr: [8]u8, nonce: [8]u8): [16]u32;`
- `export fn chachaIncrementCounter(state: []u32): bool;`
- `export fn tlsRng(): TlsWyRand;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`nanorand@0.8.0`)，许可证：Zlib
