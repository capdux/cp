[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# css-color-keywords

> 版本：`1.0.0` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A dictionary of CSS color keywords and their hex values (pure CP 1:1 port of npm css-color-keywords).

## 安装与导入

```bash
cap add css-color-keywords
```

```cp
import { get } from "css-color-keywords";
```

## 核心导出 API

- `export fn get(name: &[]u8): (&[]u8)?;`
- `export fn getIgnoreCase(name: &[]u8): (&[]u8)?;`
- `export fn has(name: &[]u8): bool;`
- `export fn count(): usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`css-color-keywords@1.0.0`)，许可证：ISC
