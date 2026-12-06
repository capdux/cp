# unicode-general-category@1.1.0 (Agent Quickref)

> Fast lookup of the Unicode General Category property for Unicode scalar values (Unicode 16.0.0) — 1:1 port of crates.io/unicode-general-category | License: Apache-2.0
> Import: `import { ... } from "unicode-general-category";` | Full types: `src/index.d.cp`

## Functions
- `export fn binarySearchPart1(codepoint: u32): GeneralCategory;`
- `export fn binarySearchPart2(codepoint: u32): GeneralCategory;`
- `export fn getGeneralCategory(chr: u32): GeneralCategory;`
- `export fn get_general_category(chr: u32): GeneralCategory;`
- `export fn getGeneralCategoryAbbreviation(chr: u32): string;`
- `export fn lookupCategoryRange(codepoint: u32): CategoryRange?;`
