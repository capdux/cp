[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# color-support

> 版本：`1.1.3` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A module which will endeavor to guess your terminal's level of color support.

## 安装与导入

```bash
cap add color-support
```

```cp
import { isTruthy } from "color-support";
```

## 核心导出 API

- `export fn isTruthy(val: (&[]u8)?): bool;`
- `export fn isLegacyITermVersion(ver: &[]u8): bool;`
- `export fn startsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;`
- `export fn containsIgnoreCase(haystack: &[]u8, needle: &[]u8): bool;`
- `export fn matchesBasicTerm(term: &[]u8): bool;`
- `export fn hasNone(options: ColorSupportOptions): ColorSupportResult?;`
- `export fn hasBasic(): ColorSupportResult;`
- `export fn has256(): ColorSupportResult;`
- `export fn has16m(): ColorSupportResult;`
- `export fn browserColorSupport(options: ColorSupportOptions): ColorSupportResult?;`
- `export fn colorSupport(options: ColorSupportOptions): ColorSupportResult?;`
