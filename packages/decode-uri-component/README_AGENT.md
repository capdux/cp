# decode-uri-component@0.5.1 (Agent Quickref)

> A better decodeURIComponent | License: MIT
> Import: `import { ... } from "decode-uri-component";` | Full types: `src/index.d.cp`

## Functions
- `export fn hexDigit(ch: u8): u8?;`
- `export fn parsePercentByte(input: &[]u8, position: usize): PercentByte?;`
- `export fn utf8SequenceLength(byte: u8): usize;`
- `export fn isContinuationByte(byte: u8): bool;`
- `export fn isValidUtf8Sequence(bytes: &[]u8): bool;`
- `export fn tryDecodeURIComponent(alloc: std.mem.Allocator, input: &[]u8): !([]u8)?;`
- `export fn decode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn customDecodeURIComponent(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn decodeUriComponent(alloc: std.mem.Allocator, encoded_uri: &[]u8): ![]u8;`
