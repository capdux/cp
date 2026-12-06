[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# uncased

> 版本：`0.9.10` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Case-preserving, ASCII case-insensitive string types (UncasedStr, Uncased, AsUncased) — 1:1 port of crates.io/uncased

## 安装与导入

```bash
cap add uncased
```

```cp
import { toAsciiLowercaseByte } from "uncased";
```

## 核心导出 API

- `export enum Ordering`
- `export enum UncasedStorage`
- `export fn toAsciiLowercaseByte(b: u8): u8;`
- `export fn toAsciiUppercaseByte(b: u8): u8;`
- `export fn eqBytesIgnoreAsciiCase(a: &[]u8, b: &[]u8): bool;`
- `export fn cmpBytesIgnoreAsciiCase(a: &[]u8, b: &[]u8): Ordering;`
- `export fn hashBytesIgnoreAsciiCase(bytes: &[]u8): u64;`
- `export fn eq(s1: string, s2: string): bool;`
- `export fn serializeUncasedStr(s: UncasedStr): string;`
- `export fn deserializeUncasedStr(s: string): UncasedStr;`
- `export fn serializeUncased(s: Uncased): string;`
- `export fn deserializeUncased(s: string): Uncased;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`uncased@0.9.10`)，许可证：MIT OR Apache-2.0
