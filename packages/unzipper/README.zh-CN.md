[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unzipper

> 版本：`0.12.5` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Streaming & random-access ZIP archive parser, ZipCrypto decryptor, and extractor (CP port of ZJONSSON/node-unzipper)

## 安装与导入

```bash
cap add unzipper
```

```cp
import { parse } from "unzipper";
```

## 核心导出 API

- `export fn parse(allocator: std.mem.Allocator, data: &[]u8, options: ParseOptions): !ParseResult;`
- `export fn parseOne(allocator: std.mem.Allocator, data: &[]u8, target_path: &[]u8, options: ParseOptions): ![]u8;`
- `export fn appendU16LE(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8), v: u16): !void;`
- `export fn appendU32LE(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8), v: u32): !void;`
- `export fn buildZipBuffer(allocator: std.mem.Allocator, specs: &[]ZipEntrySpec): ![]u8;`
