# color-support@1.1.3 (Agent Quickref)

> A module which will endeavor to guess your terminal's level of color support. | License: ISC
> Import: `import { ... } from "color-support";` | Full types: `src/index.d.cp`

## Functions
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
