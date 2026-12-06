# unit-prefix@0.5.2 (Agent Quickref)

> Format numbers with SI decimal and IEC binary unit prefixes (NumberPrefix::decimal, NumberPrefix::binary, Prefix, FromStr) — 1:1 port of crates.io/unit-prefix | License: MIT
> Import: `import { ... } from "unit-prefix";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Prefix`
- `export enum NumberPrefixKind`

## Functions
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
