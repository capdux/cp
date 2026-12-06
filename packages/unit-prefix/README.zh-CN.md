[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unit-prefix

> 版本：`0.5.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Format numbers with SI decimal and IEC binary unit prefixes (NumberPrefix::decimal, NumberPrefix::binary, Prefix, FromStr) — 1:1 port of crates.io/unit-prefix

## 安装与导入

```bash
cap add unit-prefix
```

```cp
import { prefixUpper } from "unit-prefix";
```

## 核心导出 API

- `export enum Prefix`
- `export enum NumberPrefixKind`
- `export fn prefixUpper(p: Prefix): string;`
- `export fn prefixCaps(p: Prefix): string;`
- `export fn prefixLower(p: Prefix): string;`
- `export fn prefixSymbol(p: Prefix): string;`
- `export fn prefixIsBinary(p: Prefix): bool;`
- `export fn prefixIsDecimal(p: Prefix): bool;`
- `export fn prefixMultiplier(p: Prefix): f64;`
- `export fn isSignNegativeF64(x: f64): bool;`
- `export fn isSignNegativeF32(x: f32): bool;`
- `export fn formatNumberF64(raw_amount: f64, kilo: f64, prefixes: [8]Prefix): NumberPrefix;`
- `export fn formatNumberF32(raw_amount: f32, kilo: f32, prefixes: [8]Prefix): NumberPrefixF32;`
- `export fn isAsciiSpace(b: u8): bool;`
- `export fn isPrefixStartChar(b: u8): bool;`
- `export fn isUnitChar(b: u8): bool;`
- `export fn trimAscii(s: &[]u8): &[]u8;`
- `export fn trimUnits(s: &[]u8): &[]u8;`
- `export fn sliceEq(a: &[]u8, b: string): bool;`
- `export fn parseFloatF64(raw: &[]u8): f64?;`
- `export fn parseNumberPrefix(s: string): NumberPrefixParseResult;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`unit-prefix@0.5.2`)，许可证：MIT
