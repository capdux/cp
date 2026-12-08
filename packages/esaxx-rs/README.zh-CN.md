[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# esaxx-rs

> 版本：`0.1.10` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Enhanced suffix array (SA-IS + Kasai/Karkkainen PLCP + suffix tree) for frequent substring extraction — 1:1 pure CP port of crates.io/esaxx-rs

## 安装与导入

```bash
cap add esaxx-rs
```

```cp
import { decodeUtf8Codepoints } from "esaxx-rs";
```

## 核心导出 API

- `export fn decodeUtf8Codepoints(allocator: std.mem.Allocator, input: &[]u8): ![]u32;`
- `export fn encodeUtf8Codepoints(allocator: std.mem.Allocator, chars: &[]u32): ![]u8;`
- `export fn suffixFromCodepoints(allocator: std.mem.Allocator, input_chars: &[]u32): !Suffix;`
- `export fn suffixRs(allocator: std.mem.Allocator, text: &[]u8): !Suffix;`
- `export fn suffix(allocator: std.mem.Allocator, text: &[]u8): !Suffix;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`esaxx-rs@0.1.10`)，许可证：Apache-2.0
