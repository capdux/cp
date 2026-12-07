[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# swap-case

> 版本：`3.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Transform a string by swapping every character from upper to lower case, or lower to upper case.

## 安装与导入

```bash
cap add swap-case
```

```cp
import { swapCaseCodepoint } from "swap-case";
```

## 核心导出 API

- `export fn swapCaseCodepoint(cp: u32): u32;`
- `export fn swapCase(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`swap-case@3.0.3`)，许可证：MIT
