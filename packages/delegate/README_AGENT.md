# delegate@0.13.5 (Agent Quickref)

> Method, field, trait UFCS, associated const, async, and enum match delegation macro engine (CP port of crates.io/delegate) | License: MIT OR Apache-2.0
> Import: `import { ... } from "delegate";` | Full types: `src/index.d.cp`

## Functions
- `export fn validateSegmentKeyword(raw_header: &[]u8): !&[]u8;`
- `export fn delegate(allocator: std.mem.Allocator, segments: &[]DelegatedSegment): ![]u8;`
- `export fn totalDelegatedMethods(segments: &[]DelegatedSegment): usize;`
- `export fn extractOuterAttributes(allocator: std.mem.Allocator, src: &[]u8): !struct { attrs: [][]const u8, rest: []const u8 };`
