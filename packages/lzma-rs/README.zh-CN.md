[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# lzma-rs

> 版本：`0.3.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Pure CP codecs for LZMA, LZMA2, and XZ — 1:1 port of crates.io/lzma-rs

## 安装与导入

```bash
cap add lzma-rs
```

```cp
import { lzmaDecompress } from "lzma-rs";
```

## 核心导出 API

- `export fn lzmaDecompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn lzmaDecompressWithOptions(allocator: std.mem.Allocator, input: &[]u8, options: &DecompressOptions): []u8 ! Error;`
- `export fn lzmaCompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn lzmaCompressWithOptions(allocator: std.mem.Allocator, input: &[]u8, options: &CompressOptions): []u8 ! Error;`
- `export fn lzma2Decompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn lzma2Compress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn xzDecompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn xzCompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn xzCompressWithCheck(allocator: std.mem.Allocator, input: &[]u8, check_method: CheckMethod): []u8 ! Error;`
