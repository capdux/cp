# crypt@0.0.2 (Agent Quickref)

> Utility functions for hashing and cryptography (rotl, rotr, endian, bytesToWords, wordsToBytes, bytesToHex, hexToBytes, bytesToBase64, base64ToBytes) — pure CP port of npm/crypt | License: BSD-3-Clause
> Import: `import { ... } from "crypt";` | Full types: `src/index.d.cp`

## Functions
- `export fn rotl(n: u32, b: u5): u32;`
- `export fn rotr(n: u32, b: u5): u32;`
- `export fn endian(n: u32): u32;`
- `export fn endianWords(words: []u32);`
- `export fn randomBytes(allocator: std.mem.Allocator, n: usize): ![]u8;`
- `export fn bytesToWords(allocator: std.mem.Allocator, bytes: &[]u8): ![]u32;`
- `export fn wordsToBytes(allocator: std.mem.Allocator, words: &[]u32): ![]u8;`
- `export fn bytesToHex(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn hexToBytes(allocator: std.mem.Allocator, hex: &[]u8): ![]u8;`
- `export fn bytesToBase64(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn base64ToBytes(allocator: std.mem.Allocator, b64: &[]u8): ![]u8;`
