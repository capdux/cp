[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# cpubits

> 版本：`0.1.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Compile-time and runtime CPU word-size detection and heuristic 64-bit promotion (16/32/64-bit) — pure CP port of crates.io/cpubits

## 安装与导入

```bash
cap add cpubits
```

```cp
import { comptimeHasArmV7 } from "cpubits";
```

## 核心导出 API

- `export enum CpuBits`
- `export enum TargetArch`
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

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`cpubits@0.1.1`)，许可证：MIT OR Apache-2.0
