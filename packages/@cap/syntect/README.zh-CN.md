[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/syntect

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

syntect native Rust TextMate syntax highlighting engine C-ABI bindings for CP

## 安装与导入

```bash
cap add @cap/syntect
```

```cp
import { version } from "@cap/syntect";
```

## 核心导出 API

- `export error SyntectError { HighlightFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn highlightHtml(alloc: std.mem.Allocator, code: &[]u8, ext: &[]u8, theme: &[]u8): ![]u8;`
- `export fn listThemes(alloc: std.mem.Allocator): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`syntect@5.3.0`)（https://github.com/trishume/syntect），许可证：MIT
