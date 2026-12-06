[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unicode-general-category

> 版本：`1.1.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast lookup of the Unicode General Category property for Unicode scalar values (Unicode 16.0.0) — 1:1 port of crates.io/unicode-general-category

## 安装与导入

```bash
cap add unicode-general-category
```

```cp
import { binarySearchPart1 } from "unicode-general-category";
```

## 核心导出 API

- `export fn binarySearchPart1(codepoint: u32): GeneralCategory;`
- `export fn binarySearchPart2(codepoint: u32): GeneralCategory;`
- `export fn getGeneralCategory(chr: u32): GeneralCategory;`
- `export fn get_general_category(chr: u32): GeneralCategory;`
- `export fn getGeneralCategoryAbbreviation(chr: u32): string;`
- `export fn lookupCategoryRange(codepoint: u32): CategoryRange?;`
