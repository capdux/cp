[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# boolean

> 版本：`3.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

boolean converts lots of things to boolean.

## 安装与导入

```bash
cap add boolean
```

```cp
import { booleanStr } from "boolean";
```

## 核心导出 API

- `export fn booleanStr(value: &[]u8): bool;`
- `export fn isBooleanableStr(value: &[]u8): bool;`
- `export fn boolean(value: BoolInput): bool;`
- `export fn isBooleanable(value: BoolInput): bool;`
