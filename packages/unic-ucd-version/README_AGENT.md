# unic-ucd-version@0.9.0 (Agent Quickref)

> UNIC — UCD — Version (Unicode Character Database version constant) — 1:1 port of crates.io/unic-ucd-version | License: MIT/Apache-2.0
> Import: `import { ... } from "unic-ucd-version";` | Full types: `src/index.d.cp`
> Deps: `unic-common`

## Functions
- `export fn unicodeVersion(): UnicodeVersion;`
- `export fn isAtLeast(major: u16, minor: u16, micro: u16): bool;`
- `export fn compareVersion(other: UnicodeVersion): Ordering;`
- `export fn isValidUnicodeVersion(ver: UnicodeVersion): bool;`
- `export fn matchesTuple(major: u16, minor: u16, micro: u16): bool;`
