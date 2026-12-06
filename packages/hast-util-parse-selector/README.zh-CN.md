[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# hast-util-parse-selector

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

hast utility to create an element from a simple CSS selector (#id.class1.class2)

## 安装与导入

```bash
cap add hast-util-parse-selector
```

```cp
import { parseSelector } from "hast-util-parse-selector";
```

## 核心导出 API

- `export fn parseSelector(alloc: std.mem.Allocator, selector: (&[]u8)?, default_tag_name: (&[]u8)?): !HastElement;`
- `export fn parseSelectorDefault(alloc: std.mem.Allocator, selector: (&[]u8)?): !HastElement;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`hast-util-parse-selector@4.0.0`)（https://github.com/syntax-tree/hast-util-parse-selector），许可证：MIT
