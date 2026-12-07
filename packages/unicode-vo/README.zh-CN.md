[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unicode-vo

> 版本：`0.1.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unicode UAX #50 Vertical_Orientation property lookup table and char_orientation for CP

## 安装与导入

```bash
cap add unicode-vo
```

```cp
import { char_orientation } from "unicode-vo";
```

## 核心导出 API

- `export enum Orientation`
- `export fn char_orientation(c: u32): Orientation;`
- `export fn charOrientation(c: u32): Orientation;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`unicode-vo@0.1.0`)，许可证：MIT/Apache-2.0
