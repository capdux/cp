# twoway@0.2.2 (Agent Quickref)

> Fast O(n) time / O(1) space Two-Way substring & byte-slice search (find_bytes, rfind_bytes, find_str, rfind_str, SIMD fast-path, BMH, StrSearcher) for CP | License: MIT/Apache-2.0
> Import: `import { ... } from "twoway";` | Full types: `src/index.d.cp`

## Functions
- `export fn find_bytes(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn find_str(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn rfind_bytes(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn rfind_str(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn findBytes(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn rfindBytes(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn findStr(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn rfindStr(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn containsBytes(text: &[]u8, pattern: &[]u8): bool;`
- `export fn containsStr(text: &[]u8, pattern: &[]u8): bool;`
- `export fn isPrefixOf(pattern: &[]u8, text: &[]u8): bool;`
- `export fn isSuffixOf(pattern: &[]u8, text: &[]u8): bool;`
- `export fn countMatches(text: &[]u8, pattern: &[]u8): usize;`
- `export fn findBytesPureTwoWay(text: &[]u8, pattern: &[]u8): usize?;`
