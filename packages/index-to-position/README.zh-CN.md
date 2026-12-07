[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# index-to-position

> 版本：`1.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Convert a string index to its line and column position

## 安装与导入

```bash
cap add index-to-position
```

```cp
import { getOffsets } from "index-to-position";
```

## 核心导出 API

- `export fn getOffsets(options: Options): Offsets;`
- `export fn getPosition(text: &[]u8, textIndex: usize, options: Options): Position;`
- `export fn indexToPosition(text: &[]u8, textIndex: i64, options: Options): Position ! IndexToPositionError;`
