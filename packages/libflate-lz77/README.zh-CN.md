[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# libflate-lz77

> 版本：`2.3.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

LZ77 encoder and decoder for libflate — 1:1 port of crates.io/libflate_lz77

## 安装与导入

```bash
cap add libflate-lz77
```

```cp
import { rleDecode } from "libflate-lz77";
```

## 核心导出 API

- `export enum CompressionLevel`
- `export fn rleDecode(allocator: std.mem.Allocator, buffer: &mut std.ArrayList(u8), distance: usize, length: usize): !void;`
