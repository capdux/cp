[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# abab

> 版本：`2.0.6` | 许可证：`BSD-3-Clause` | 类型声明：[src/index.d.cp](./src/index.d.cp)

WHATWG spec-compliant implementations of window.atob and window.btoa.

## 安装与导入

```bash
cap add abab
```

```cp
import { atobLookup } from "abab";
```

## 核心导出 API

- `export fn atobLookup(chr: u8): u8?;`
- `export fn btoaLookup(index: usize): u8?;`
- `export fn isAsciiWhitespace(c: u8): bool;`
- `export fn isBase64Char(c: u8): bool;`
- `export fn atob(allocator: std.mem.Allocator, data: &[]u8): !([]u8)?;`
- `export fn btoaBytes(allocator: std.mem.Allocator, data: &[]u8): ![]u8;`
- `export fn btoaCodePoints(allocator: std.mem.Allocator, codepoints: &[]u21): !([]u8)?;`
- `export fn btoa(allocator: std.mem.Allocator, s: &[]u8): !([]u8)?;`
