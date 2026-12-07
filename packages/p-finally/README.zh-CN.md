[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# p-finally

> 版本：`3.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Cleanup combinator helper for result/error paths — pure CP port of sindresorhus/p-finally

## 安装与导入

```bash
cap add p-finally
```

```cp
import { pFinally } from "p-finally";
```

## 核心导出 API

- `export fn pFinally(comptime T: type, result: !T, onFinally: (&() => void)?): !T;`
- `export fn pFinallyCtx(comptime T: type, comptime Ctx: type, result: !T, ctx: Ctx, onFinally: &(Ctx) => void): !T;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`p-finally@3.0.0`)，许可证：MIT
