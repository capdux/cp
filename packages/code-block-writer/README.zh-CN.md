[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# code-block-writer

> 版本：`13.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A simple code writer that assists with formatting and visualizing blocks of code (npm code-block-writer 1:1 port in pure CP)

## 安装与导入

```bash
cap add code-block-writer
```

```cp
import { isCharToHandle } from "code-block-writer";
```

## 核心导出 API

- `export fn isCharToHandle(ch: u8): bool;`
- `export fn escapeForWithinString(allocator: std.mem.Allocator, str: &[]u8, quote_kind: u8): ![]u8;`
- `export fn getStringFromStrOrFunc(direct_text: (&[]u8)?, provider: StrProviderFn?): &[]u8;`
- `export fn isRegExStart(current_char: u8, past_char: u8?, past_past_char: u8?): bool;`
- `export fn getIndentationText(allocator: std.mem.Allocator, use_tabs: bool, number_spaces: usize): ![]u8;`
- `export fn getSpacesAndTabsCount(str: &[]u8): SpacesAndTabsCount;`
- `export fn isOnlySpacesOrTabs(str: &[]u8): bool;`
