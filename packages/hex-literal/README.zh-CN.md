[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# hex-literal

> 版本：`1.1.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Compile-time and runtime hexadecimal string literal decoder into byte arrays (migrated from crates.io/hex-literal@1.1.0)

## 安装与导入

```bash
cap add hex-literal
```

```cp
import { nextHexChar } from "hex-literal";
```

## 核心导出 API

- `export enum HexErrorKind`
- `export fn nextHexChar(input: &[]u8, start_pos: usize): !StepResult?;`
- `export fn nextByte(input: &[]u8, pos: usize): !StepResult?;`
- `export fn hexLen(strings: &[]&[]u8): !usize;`
- `export fn hexLenOne(input: &[]u8): !usize;`
- `export fn decodeInto(strings: &[]&[]u8, out: []u8): !usize;`
- `export fn decodeOneInto(input: &[]u8, out: []u8): !usize;`
