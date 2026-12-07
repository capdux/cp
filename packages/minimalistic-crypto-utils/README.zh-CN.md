[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# minimalistic-crypto-utils

> 版本：`1.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Minimalistic tools for JS crypto modules

## 安装与导入

```bash
cap add minimalistic-crypto-utils
```

```cp
import { toArrayBytes } from "minimalistic-crypto-utils";
```

## 核心导出 API

- `export fn toArrayBytes(alloc: std.mem.Allocator, msg: &[]u8): ![]u8;`
- `export fn toArray(alloc: std.mem.Allocator, msg: &[]u8, enc: (&[]u8)?): ![]u8;`
- `export fn zero2(alloc: std.mem.Allocator, word: &[]u8): ![]u8;`
- `export fn toHex(alloc: std.mem.Allocator, msg: &[]u8): ![]u8;`
- `export fn encode(alloc: std.mem.Allocator, arr: &[]u8, enc: (&[]u8)?): ![]u8;`
