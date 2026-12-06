[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# token-types

> 版本：`6.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Typed binary token readers and writers (INT8..64, UINT8..64, Float16/32/64/80 LE/BE, StringType, AnsiStringType, Uint8ArrayType, IgnoreType) (npm token-types 1:1 port in pure CP)

## 安装与导入

```bash
cap add token-types
```

```cp
import { decodeFloat80 } from "token-types";
```

## 核心导出 API

- `export enum StringEncoding`
- `export fn decodeFloat80(sign_exp: u16, significand: u64): f64;`
- `export fn encodeFloat80(value: f64): struct { sign_exp: u16, significand: u64 };`
- `export fn parseEncoding(label: &[]u8): StringEncoding;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`token-types@6.2.0`)，许可证：MIT
