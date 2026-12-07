# md5@2.3.0 (Agent Quickref)

> MD5 hex, bytes, and binary string hashing for strings and buffers backed by cap:crypto | License: BSD-3-Clause
> Import: `import { ... } from "md5";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Encoding`
- `export enum Md5Error`

## Functions
- `export fn bytesToHex(digest: [16]u8): [32]u8;`
- `export fn hexNibble(c: u8): u8?;`
- `export fn hexToBytes(hex: &[]u8): ![16]u8;`
- `export fn digestToWords(digest: [16]u8): [4]u32;`
- `export fn md5Bytes(data: &[]u8): [16]u8;`
- `export fn md5Hex(data: &[]u8): [32]u8;`
- `export fn md5Words(data: &[]u8): [4]u32;`
- `export fn md5(allocator: std.mem.Allocator, data: &[]u8): ![]u8;`
- `export fn decodeBinaryLatin1(allocator: std.mem.Allocator, data: &[]u8): ![]u8;`
- `export fn md5WithOptions(allocator: std.mem.Allocator, data: &[]u8, options: Md5Options): ![]u8;`
- `export fn verify(data: &[]u8, expectedHex: &[]u8): bool;`
- `export fn md5Chunks(allocator: std.mem.Allocator, chunks: &[]&[]u8): ![]u8;`
