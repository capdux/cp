[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# promise-retry

> 版本：`2.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Retries a function that returns a result/error with exponential backoff — pure CP port of IndigoUnited/node-promise-retry

## 安装与导入

```bash
cap add promise-retry
```

```cp
import { AttemptOutcome } from "promise-retry";
```

## 核心导出 API

- `export fn AttemptOutcome(comptime T: type): type;`
- `export fn RetryResult(comptime T: type): type;`
- `export fn isRetryError(code: &[]u8): bool;`
- `export fn promiseRetry(comptime T: type, comptime Ctx: type, options: RetryOptions, ctx: Ctx, attempt_fn: &(Ctx, u32) => AttemptOutcome(T)): RetryResult(T);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`promise-retry@2.0.1`)，许可证：MIT
