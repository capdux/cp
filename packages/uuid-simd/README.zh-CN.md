[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# uuid-simd

> 版本：`0.8.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

SIMD-accelerated UUID parsing and formatting (simple, hyphenated, braced GUID, URN) — 1:1 port of crates.io/uuid-simd

## 安装与导入

```bash
cap add uuid-simd
```

```cp
import { stripUrnPrefixOk } from "uuid-simd";
```

## 核心导出 API

- `export fn stripUrnPrefixOk(src: &[]u8): bool;`
- `export fn parse(src: &[]u8): ParseResult;`
- `export fn parseSimple(src: &[]u8): ParseResult;`
- `export fn parse_simple(src: &[]u8): ParseResult;`
- `export fn parseHyphenated(src: &[]u8): ParseResult;`
- `export fn parse_hyphenated(src: &[]u8): ParseResult;`
- `export fn formatSimple(src: [16]u8, case: AsciiCase): [32]u8;`
- `export fn format_simple(src: [16]u8, case: AsciiCase): [32]u8;`
- `export fn formatHyphenated(src: [16]u8, case: AsciiCase): [36]u8;`
- `export fn format_hyphenated(src: [16]u8, case: AsciiCase): [36]u8;`
- `export fn bytesMatchStr(buf: &[]u8, expected: string): bool;`
