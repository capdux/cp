[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# remove-accents

> 版本：`0.5.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Remove accents/diacritics from strings

## 安装与导入

```bash
cap add remove-accents
```

```cp
import { findMatch } from "remove-accents";
```

## 核心导出 API

- `export fn findMatch(slice: &[]u8): AccentEntry?;`
- `export fn removeAccents(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn remove(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn hasAccents(input: &[]u8): bool;`
- `export fn has(input: &[]u8): bool;`
