[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# js-levenshtein

> 版本：`1.1.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast Levenshtein distance calculation (4-column unrolled Myers/Wagner-Fischer)

## 安装与导入

```bash
cap add js-levenshtein
```

```cp
import { minStep } from "js-levenshtein";
```

## 核心导出 API

- `export fn minStep(d0: usize, d1: usize, d2: usize, bx: usize, ay: usize): usize;`
- `export fn levenshtein(alloc: std.mem.Allocator, a_in: &[]u8, b_in: &[]u8): !usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`js-levenshtein@1.1.6`)，许可证：MIT
