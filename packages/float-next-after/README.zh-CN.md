[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# float-next-after

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

IEEE 754 next_after for f32 and f64 — next representable floating-point value toward target (1:1 port of crates.io/float_next_after)

## 安装与导入

```bash
cap add float-next-after
```

```cp
import { isSignPositiveF64 } from "float-next-after";
```

## 核心导出 API

- `export fn isSignPositiveF64(x: f64): bool;`
- `export fn isSignPositiveF32(x: f32): bool;`
- `export fn copySignF64(x: f64, y: f64): f64;`
- `export fn copySignF32(x: f32, y: f32): f32;`
- `export fn shortCircuitF64(x: f64, y: f64): f64?;`
- `export fn shortCircuitF32(x: f32, y: f32): f32?;`
- `export fn nextAfterF64(x: f64, y: f64): f64;`
- `export fn nextAfterF32(x: f32, y: f32): f32;`
- `export fn nextUpF64(x: f64): f64;`
- `export fn nextDownF64(x: f64): f64;`
- `export fn nextUpF32(x: f32): f32;`
- `export fn nextDownF32(x: f32): f32;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`float_next_after@2.0.0`)，许可证：MIT
