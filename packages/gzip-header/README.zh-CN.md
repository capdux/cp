[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# gzip-header

> 版本：`1.1.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Decode and encode gzip headers with a CRC-32 reader wrapper — 1:1 port of crates.io/gzip-header

## 安装与导入

```bash
cap add gzip-header
```

```cp
import { defaultHostOs } from "gzip-header";
```

## 核心导出 API

- `export enum FileSystemType`
- `export enum ExtraFlags`
- `export fn defaultHostOs(): FileSystemType;`
- `export fn optSliceEql(a: (&[]u8)?, b: (&[]u8)?): bool;`
- `export fn readLeU16(r: auto): !u16;`
- `export fn readGzHeader(alloc: std.mem.Allocator, r: auto): !GzHeader;`
- `export fn readGzHeaderFromSlice(alloc: std.mem.Allocator, data: &[]u8): !GzHeader;`
