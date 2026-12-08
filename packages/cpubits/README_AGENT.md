# cpubits@0.1.1 (Agent Quickref)

> Compile-time and runtime CPU word-size detection and heuristic 64-bit promotion (16/32/64-bit) — pure CP port of crates.io/cpubits | License: MIT OR Apache-2.0
> Import: `import { ... } from "cpubits";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum CpuBits`
- `export enum TargetArch`

## Functions
- `export fn comptimeHasArmV7(): bool;`
- `export fn comptimeEnable64Bit(): bool;`
- `export fn detectCurrentBits(): CpuBits;`
- `export fn is16Bit(): bool;`
- `export fn is32Bit(): bool;`
- `export fn is64Bit(): bool;`
- `export fn select3(comptime T: type, bits: CpuBits, v16: T, v32: T, v64: T): T;`
- `export fn selectCurrent(comptime T: type, v16: T, v32: T, v64: T): T;`
- `export fn select16Or32Vs64(comptime T: type, bits: CpuBits, v16_or_32: T, v64: T): T;`
- `export fn select16Vs32Or64(comptime T: type, bits: CpuBits, v16: T, v32_or_64: T): T;`
- `export fn selectOnly(comptime T: type, bits: CpuBits, target_bits: CpuBits, value: T): T?;`
- `export fn CfgBranch(comptime T: type): type;`
- `export fn cfgIfSelect(comptime T: type, branches: &[]CfgBranch(T), fallback: T): T;`
- `export fn selectForProfile(comptime T: type, profile: TargetProfile, v16: T, v32: T, v64: T): T ! CpuBitsError;`
