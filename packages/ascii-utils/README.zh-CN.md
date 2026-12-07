[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ascii-utils

> 版本：`0.9.3` | 许可证：`MPL-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

ASCII character classification, control-character table, and printable validation utilities (1:1 port of crates.io/ascii_utils, backed by cap:ascii)

## 安装与导入

```bash
cap add ascii-utils
```

```cp
import { checkAsciiPrintable } from "ascii-utils";
```

## 核心导出 API

- `export fn checkAsciiPrintable(name: &[]u8): AsciiError?;`
- `export fn isAscii(s: &[]u8): bool;`
- `export fn isAlnum(b: u8): bool;`
- `export fn isHexDigit(b: u8): bool;`
- `export fn trimStart(s: &[]u8): &[]u8;`
- `export fn trimEnd(s: &[]u8): &[]u8;`
- `export fn trim(s: &[]u8): &[]u8;`
- `export fn toLowerByte(b: u8): u8;`
- `export fn toUpperByte(b: u8): u8;`
- `export fn toLower(s: &[]u8, out: []u8): usize;`
- `export fn toUpper(s: &[]u8, out: []u8): usize;`
- `export fn eqIgnoreCase(a: &[]u8, b: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`ascii_utils@0.9.3`)，许可证：MPL-2.0
