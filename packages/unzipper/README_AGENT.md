# unzipper@0.12.5 (Agent Quickref)

> Streaming & random-access ZIP archive parser, ZipCrypto decryptor, and extractor (CP port of ZJONSSON/node-unzipper) | License: MIT
> Import: `import { ... } from "unzipper";` | Full types: `src/index.d.cp`

## Functions
- `export fn parse(allocator: std.mem.Allocator, data: &[]u8, options: ParseOptions): !ParseResult;`
- `export fn parseOne(allocator: std.mem.Allocator, data: &[]u8, target_path: &[]u8, options: ParseOptions): ![]u8;`
- `export fn appendU16LE(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8), v: u16): !void;`
- `export fn appendU32LE(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8), v: u32): !void;`
- `export fn buildZipBuffer(allocator: std.mem.Allocator, specs: &[]ZipEntrySpec): ![]u8;`
