[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# nice-try

> 版本：`5.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Tries to execute a function and discards any error that occurs

## 安装与导入

```bash
cap add nice-try
```

```cp
import { niceTry } from "nice-try";
```

## 核心导出 API

- `export fn niceTry(comptime T: type, func: &() => T ! AnyErr): T?;`
- `export fn niceTryWith(comptime A: type, comptime T: type, arg: A, func: &(A) => T ! AnyErr): T?;`
- `export fn niceTryOr(comptime T: type, func: &() => T ! AnyErr, fallback: T): T;`
- `export fn niceTryOrWith(comptime A: type, comptime T: type, arg: A, func: &(A) => T ! AnyErr, fallback: T): T;`
- `export fn niceTryVoid(func: &() => void ! AnyErr): bool;`
