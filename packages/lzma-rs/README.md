[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# lzma-rs

> Version: `0.3.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Pure CP codecs for LZMA, LZMA2, and XZ — 1:1 port of crates.io/lzma-rs

## Install & Import

```bash
cap add lzma-rs
```

```cp
import { lzmaDecompress } from "lzma-rs";
```

## Core Exported API

- `export fn lzmaDecompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn lzmaDecompressWithOptions(allocator: std.mem.Allocator, input: &[]u8, options: &DecompressOptions): []u8 ! Error;`
- `export fn lzmaCompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn lzmaCompressWithOptions(allocator: std.mem.Allocator, input: &[]u8, options: &CompressOptions): []u8 ! Error;`
- `export fn lzma2Decompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn lzma2Compress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn xzDecompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn xzCompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn xzCompressWithCheck(allocator: std.mem.Allocator, input: &[]u8, check_method: CheckMethod): []u8 ! Error;`
