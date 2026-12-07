[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# remove-trailing-separator

> 版本：`1.1.0` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Removes separators from the end of the string

## 安装与导入

```bash
cap add remove-trailing-separator
```

```cp
import { isSeparator } from "remove-trailing-separator";
```

## 核心导出 API

- `export fn isSeparator(str: &[]u8, i: usize, is_win: bool): bool;`
- `export fn removeTrailingSeparatorWith(str: &[]u8, is_win: bool): &[]u8;`
- `export fn removeTrailingSeparator(str: &[]u8): &[]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`remove-trailing-separator@1.1.0`)，许可证：ISC
