[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# pulldown-cmark-escape

> 版本：`0.11.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

An escape library for HTML created in the pulldown-cmark project — 1:1 port of crates.io/pulldown-cmark-escape

## 安装与导入

```bash
cap add pulldown-cmark-escape
```

```cp
import { createHtmlEscapeTable } from "pulldown-cmark-escape";
```

## 核心导出 API

- `export fn createHtmlEscapeTable(body: bool): [256]u8;`
- `export fn escapeHref(w: auto, s: &[]u8): !void;`
- `export fn escapeHtml(w: auto, s: &[]u8): !void;`
- `export fn escapeHtmlBodyText(w: auto, s: &[]u8): !void;`
- `export fn escapeHtmlScalar(w: auto, s: &[]u8, table: &[256]u8): !void;`
- `export fn createSimdLookup(): [16]u8;`
- `export fn computeSpecialMask(bytes: &[]u8, offset: usize): u16;`
- `export fn escapeHtmlSimd(w: auto, s: &[]u8, table: &[256]u8): !void;`
- `export fn escapeHrefToString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn escapeHtmlToString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn escapeHtmlBodyTextToString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
