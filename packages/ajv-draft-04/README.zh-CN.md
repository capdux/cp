[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ajv-draft-04

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Ajv JSON Schema Draft-04 validator with id schemaId and boolean exclusiveMinimum/exclusiveMaximum (npm/ajv-draft-04@1.0.0)

## 安装与导入

```bash
cap add ajv-draft-04
```

```cp
import { checkMaximum } from "ajv-draft-04";
```

## 核心导出 API

- `export fn checkMaximum(value: f64, limit: f64, exclusive: bool): LimitCheckResult;`
- `export fn checkMinimum(value: f64, limit: f64, exclusive: bool): LimitCheckResult;`
- `export fn jsonNumber(v: std.json.Value): f64?;`
- `export fn matchesJsonType(v: std.json.Value, expected: &[]u8): bool;`
