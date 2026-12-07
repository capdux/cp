# unicode-normalization-alignments@0.1.12 (Agent Quickref)

> Unicode character composition and decomposition (NFC, NFD, NFKC, NFKD, Stream-Safe) with character alignment tracking. | License: MIT/Apache-2.0
> Import: `import { ... } from "unicode-normalization-alignments";` | Full types: `src/index.d.cp`

## Functions
- `export fn appendUtf8(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u21): !void;`
- `export fn nfd(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn nfkd(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn nfc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn nfkc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn streamSafe(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn nfcAligned(allocator: std.mem.Allocator, s: &[]u8): ![]AlignedChar;`
- `export fn nfdAligned(allocator: std.mem.Allocator, s: &[]u8): ![]AlignedChar;`
