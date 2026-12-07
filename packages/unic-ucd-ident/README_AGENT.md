# unic-ucd-ident@0.9.0 (Agent Quickref)

> UNIC — UCD — Identifier Properties (XID_Start, XID_Continue, ID_Start, ID_Continue, Pattern_Syntax, Pattern_White_Space) | License: MIT/Apache-2.0
> Import: `import { ... } from "unic-ucd-ident";` | Full types: `src/index.d.cp`
> Deps: `unic-char-property`, `unic-char-range`, `unic-ucd-version`, `unicode-id`, `unicode-xid`

## Functions
- `export fn PredicateBinaryProperty(comptime abbr: &[]u8, comptime long: &[]u8, comptime human: &[]u8, comptime pred: (u32) => bool): type;`
- `export fn xidStartPred(ch: u32): bool;`
- `export fn xidContinuePred(ch: u32): bool;`
- `export fn isXidStart(ch: u32): bool;`
- `export fn isXidContinue(ch: u32): bool;`
- `export fn idStartPred(ch: u32): bool;`
- `export fn idContinuePred(ch: u32): bool;`
- `export fn isIdStart(ch: u32): bool;`
- `export fn isIdContinue(ch: u32): bool;`
- `export fn isPatternSyntax(ch: u32): bool;`
- `export fn isPatternWhitespace(ch: u32): bool;`
