[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ruzstd

> 版本：`0.9.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Pure CP implementation of Zstandard (RFC 8878) compression and decompression — port of crates.io/ruzstd

## 安装与导入

```bash
cap add ruzstd
```

```cp
import { compress } from "ruzstd";
```

## 核心导出 API

- `export fn compress(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn decompress(alloc: std.mem.Allocator, compressed: &[]u8): ![]u8;`
