# uint8array-extras@1.6.0 (Agent Quickref)

> Useful utilities for working with Uint8Array byte slices (npm uint8array-extras 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "uint8array-extras";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Uint8ArrayError`
- `export enum ByteSourceKind`

## Functions
- `export fn isUint8Array(value: ByteSource): bool;`
- `export fn isArrayBuffer(value: ByteSource): bool;`
- `export fn isUint8ArrayOrArrayBuffer(value: ByteSource): bool;`
- `export fn assertUint8Array(value: ByteSource): !void;`
- `export fn assertUint8ArrayOrArrayBuffer(value: ByteSource): !void;`
- `export fn toUint8Array(value: ByteSource): !&[]u8;`
- `export fn concatUint8Arrays(allocator: std.mem.Allocator, arrays: &[]&[]u8, totalLength: usize?): ![]u8;`
- `export fn areUint8ArraysEqual(a: &[]u8, b: &[]u8): bool;`
- `export fn compareUint8Arrays(a: &[]u8, b: &[]u8): i8;`
- `export fn uint8ArrayToString(allocator: std.mem.Allocator, array: &[]u8): ![]u8;`
- `export fn stringToUint8Array(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn buildBase64DecLut(): [256]u8;`
- `export fn uint8ArrayToBase64(allocator: std.mem.Allocator, array: &[]u8, options: Base64Options): ![]u8;`
- `export fn base64ToUint8Array(allocator: std.mem.Allocator, base64String: &[]u8): ![]u8;`
- `export fn stringToBase64(allocator: std.mem.Allocator, str: &[]u8, options: Base64Options): ![]u8;`
- `export fn base64ToString(allocator: std.mem.Allocator, base64String: &[]u8): ![]u8;`
- `export fn buildByteToHexLut(): [256][2]u8;`
- `export fn buildHexToDecLut(): [256]u8;`
- `export fn uint8ArrayToHex(allocator: std.mem.Allocator, array: &[]u8): ![]u8;`
- `export fn hexToUint8Array(allocator: std.mem.Allocator, hexString: &[]u8): ![]u8;`
- `export fn getUintBE(view: &[]u8): u64?;`
- `export fn indexOf(array: &[]u8, value: &[]u8): isize;`
- `export fn includes(array: &[]u8, value: &[]u8): bool;`
