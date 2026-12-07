[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# split-on-first

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Split a string on the first occurrence of a given separator (pure CP 1:1 port of npm split-on-first).

## 安装与导入

```bash
cap add split-on-first
```

```cp
import { splitOnFirst } from "split-on-first";
```

## 核心导出 API

- `export fn splitOnFirst(input: &[]u8, separator: &[]u8): SplitPair?;`
- `export fn splitOnFirstRegex(input: &[]u8, pattern: &[]u8): SplitPair?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`split-on-first@4.0.0`)，许可证：MIT
