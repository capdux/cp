[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unicode-general-category

> Version: `1.1.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fast lookup of the Unicode General Category property for Unicode scalar values (Unicode 16.0.0) — 1:1 port of crates.io/unicode-general-category

## Install & Import

```bash
cap add unicode-general-category
```

```cp
import { binarySearchPart1 } from "unicode-general-category";
```

## Core Exported API

- `export fn binarySearchPart1(codepoint: u32): GeneralCategory;`
- `export fn binarySearchPart2(codepoint: u32): GeneralCategory;`
- `export fn getGeneralCategory(chr: u32): GeneralCategory;`
- `export fn get_general_category(chr: u32): GeneralCategory;`
- `export fn getGeneralCategoryAbbreviation(chr: u32): string;`
- `export fn lookupCategoryRange(codepoint: u32): CategoryRange?;`
