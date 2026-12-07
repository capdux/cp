[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# run-async

> 版本：`4.0.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Utility method to run a function either synchronously or asynchronously using a callback or deferred result (npm run-async 1:1 port in pure CP)

## 安装与导入

```bash
cap add run-async
```

```cp
import { isPromise } from "run-async";
```

## 核心导出 API

- `export enum OutcomeKind`
- `export enum WarningKind`
- `export fn isPromise(obj: Deferred?): bool;`
- `export fn runAsyncInto(ctx: &mut RunContext, func: TaskFn, args: &[]&[]u8);`
- `export fn runAsync(func: TaskFn, args: &[]&[]u8, cb: CompletionCb?, proxy_property: &[]u8): RunContext;`
- `export fn runAsyncCb(func: CbTaskFn, args: &[]&[]u8, expected_arity: usize, cb: CompletionCb?): RunContext;`
