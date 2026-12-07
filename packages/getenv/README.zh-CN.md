[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# getenv

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Get and typecast environment variables

## 安装与导入

```bash
cap add getenv
```

```cp
import { readProcessEnv } from "getenv";
```

## 核心导出 API

- `export fn readProcessEnv(var_name: string): string?;`
- `export fn parseInt(value: string): i64 ! GetEnvError;`
- `export fn parseFloat(value: string): f64 ! GetEnvError;`
- `export fn parseBool(value: string): bool ! GetEnvError;`
- `export fn parseBoolish(value: string): bool ! GetEnvError;`
- `export fn convertValue(value_type: ValueType, value: string): TypedValue ! GetEnvError;`
