[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# astral-regex

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unicode astral plane (U+10000..U+10FFFF) and UTF-16 surrogate pair detector/extractor — 1:1 port of npm/astral-regex

## 安装与导入

```bash
cap add astral-regex
```

```cp
import { isAstralCodePoint } from "astral-regex";
```

## 核心导出 API

- `export fn isAstralCodePoint(cp: u32): bool;`
- `export fn isHighSurrogate(unit: u16): bool;`
- `export fn isLowSurrogate(unit: u16): bool;`
- `export fn isSurrogatePair(high: u16, low: u16): bool;`
- `export fn decodeSurrogatePair(high: u16, low: u16): u21?;`
- `export fn encodeSurrogatePair(cp: u21): [2]u16?;`
- `export fn decodeAstralUtf8At(input: &[]u8, pos: usize): u21?;`
- `export fn astralRegex(options: Options): AstralRegex;`
- `export fn hasAstral(input: &[]u8): bool;`
- `export fn isExactAstral(input: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`astral-regex@2.0.0`)，许可证：MIT
