[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# linebreak

> 版本：`2.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unicode UAX #14 Line Breaking Algorithm with LineBreaker, pair table, and contextual rules

## 安装与导入

```bash
cap add linebreak
```

```cp
import { isQuoteStart } from "linebreak";
```

## 核心导出 API

- `export fn isQuoteStart(c: u8): bool;`
- `export fn isQuoteEnd(c: u8): bool;`
- `export fn isCombiningException(c: u8): bool;`
- `export fn isHyphenStart(c: u8): bool;`
- `export fn isClosingClass(c: u8): bool;`
- `export fn isAksaraCtx(ctx: CharContext?): bool;`
- `export fn mapClass(c: u8): u8;`
- `export fn mapFirst(c: u8): u8;`
