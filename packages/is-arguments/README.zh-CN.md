[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-arguments

> 版本：`1.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Is this an arguments object? It's a harder question than you think.

## 安装与导入

```bash
cap add is-arguments
```

```cp
import { isStandardArguments } from "is-arguments";
```

## 核心导出 API

- `export fn isStandardArguments(val: ObjectValue, supports_to_string_tag: bool): bool;`
- `export fn isLegacyArguments(val: ObjectValue, supports_to_string_tag: bool): bool;`
- `export fn isArguments(val: ObjectValue): bool;`
