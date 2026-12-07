[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unicode-normalization-alignments

> 版本：`0.1.12` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unicode character composition and decomposition (NFC, NFD, NFKC, NFKD, Stream-Safe) with character alignment tracking.

## 安装与导入

```bash
cap add unicode-normalization-alignments
```

```cp
import { appendUtf8 } from "unicode-normalization-alignments";
```

## 核心导出 API

- `export fn appendUtf8(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u21): !void;`
- `export fn nfd(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn nfkd(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn nfc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn nfkc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn streamSafe(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn nfcAligned(allocator: std.mem.Allocator, s: &[]u8): ![]AlignedChar;`
- `export fn nfdAligned(allocator: std.mem.Allocator, s: &[]u8): ![]AlignedChar;`
