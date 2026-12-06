[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# uint8array-extras

> 版本：`1.6.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Useful utilities for working with Uint8Array byte slices (npm uint8array-extras 1:1 port in pure CP)

## 安装与导入

```bash
cap add uint8array-extras
```

```cp
import { isUint8Array } from "uint8array-extras";
```

## 核心导出 API

- `export enum Uint8ArrayError`
- `export enum ByteSourceKind`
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

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`uint8array-extras@1.6.0`)，许可证：MIT
