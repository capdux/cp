[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-property

> 版本：`1.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Tests if a JSON property can be accessed using . syntax

## 安装与导入

```bash
cap add is-property
```

```cp
import { inRanges } from "is-property";
```

## 核心导出 API

- `export fn inRanges(cp: u21, ranges: &[]CodeRange): bool;`
- `export fn isIdentifierStart(cp: u21): bool;`
- `export fn isIdentifierPart(cp: u21): bool;`
- `export fn isProperty(str: &[]u8): bool;`
