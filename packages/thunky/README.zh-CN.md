[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# thunky

> 版本：`1.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Delay the evaluation of a paramless function and cache the result with error-retry

## 安装与导入

```bash
cap add thunky
```

```cp
import { Thunk } from "thunky";
```

## 核心导出 API

- `export enum ThunkState`
- `export fn Thunk(comptime Ctx: type, comptime T: type): type;`
