[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# expand-template

> 版本：`2.0.3` | 许可证：`(MIT OR WTFPL)` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Expand placeholders in a template string

## 安装与导入

```bash
cap add expand-template
```

```cp
import { isWhitespace } from "expand-template";
```

## 核心导出 API

- `export fn isWhitespace(ch: u8): bool;`
- `export fn replacePlaceholder(alloc: std.mem.Allocator, input: &[]u8, left: &[]u8, right: &[]u8, key: &[]u8, value: &[]u8): ![]u8;`
- `export fn createExpander(opts: ExpandOptions?): TemplateExpander;`
- `export fn expandTemplate(alloc: std.mem.Allocator, template: &[]u8, values: &[]TemplateValue, opts: ExpandOptions?): ![]u8;`
