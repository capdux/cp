[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# vscode-languageserver-textdocument

> 版本：`1.0.16` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A simple text document implementation for LSP servers (npm vscode-languageserver-textdocument@1.0.16 1:1 port in pure CP)

## 安装与导入

```bash
cap add vscode-languageserver-textdocument
```

```cp
import { isEOL } from "vscode-languageserver-textdocument";
```

## 核心导出 API

- `export fn isEOL(ch: u8): bool;`
- `export fn getWellformedRange(range: Range): Range;`
- `export fn getWellformedEdit(text_edit: TextEdit): TextEdit;`
- `export fn computeLineOffsets(allocator: std.mem.Allocator, text: &[]u8, is_at_line_start: bool, text_offset: usize): !std.ArrayListUnmanaged(usize);`
- `export fn compareTextEdits(a: TextEdit, b: TextEdit): i64;`
- `export fn mergeSortEdits(allocator: std.mem.Allocator, data: []TextEdit): !void;`
