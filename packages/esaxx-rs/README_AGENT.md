# esaxx-rs@0.1.10 (Agent Quickref)

> Enhanced suffix array (SA-IS + Kasai/Karkkainen PLCP + suffix tree) for frequent substring extraction — 1:1 pure CP port of crates.io/esaxx-rs | License: Apache-2.0
> Import: `import { ... } from "esaxx-rs";` | Full types: `src/index.d.cp`

## Functions
- `export fn decodeUtf8Codepoints(allocator: std.mem.Allocator, input: &[]u8): ![]u32;`
- `export fn encodeUtf8Codepoints(allocator: std.mem.Allocator, chars: &[]u32): ![]u8;`
- `export fn suffixFromCodepoints(allocator: std.mem.Allocator, input_chars: &[]u32): !Suffix;`
- `export fn suffixRs(allocator: std.mem.Allocator, text: &[]u8): !Suffix;`
- `export fn suffix(allocator: std.mem.Allocator, text: &[]u8): !Suffix;`
