[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# uid

> 版本：`2.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A tiny and fast utility to randomize unique IDs of fixed length (default, secure, and single modes).

## 安装与导入

```bash
cap add uid
```

```cp
import { byteToHex } from "uid";
```

## 核心导出 API

- `export fn byteToHex(b: u8): [2]u8;`
- `export fn uid(alloc: std.mem.Allocator, len: u64): ![]u8;`
- `export fn uidSecure(alloc: std.mem.Allocator, len: u64): ![]u8;`
- `export fn uidSingle(alloc: std.mem.Allocator, len: u64): ![]u8;`
