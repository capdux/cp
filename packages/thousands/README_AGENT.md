# thousands@0.2.0 (Agent Quickref)

> Numeric thousands separator formatter (Separable, Policies, SeparatorPolicy, comma/dot/space/underscore/hex/Indian grouping) — 1:1 port of crates.io/thousands | License: MIT OR Apache-2.0
> Import: `import { ... } from "thousands";` | Full types: `src/index.d.cp`

## Functions
- `export fn lenNotMatching(s: &[]u8, digits: &[]u32): usize;`
- `export fn lenAndCountMatching(s: &[]u8, digits: &[]u32): MatchResult;`
- `export fn findSpan(s: &[]u8, digits: &[]u32): DigitSpan;`
- `export fn formatByPolicy(alloc: std.mem.Allocator, s: &[]u8, policy: SeparatorPolicy): ![]u8;`
- `export fn separateByPolicy(alloc: std.mem.Allocator, s: &[]u8, policy: SeparatorPolicy): ![]u8;`
- `export fn separateWithCommas(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn separateWithSpaces(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn separateWithDots(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn separateWithUnderscores(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn separateI64(alloc: std.mem.Allocator, n: i64, policy: SeparatorPolicy): ![]u8;`
- `export fn separateU64(alloc: std.mem.Allocator, n: u64, policy: SeparatorPolicy): ![]u8;`
- `export fn separateF64(alloc: std.mem.Allocator, n: f64, policy: SeparatorPolicy): ![]u8;`
