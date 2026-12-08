[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# multiversion-no-op

> 版本：`1.0.0` | 许可证：`Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

No-op multiversion target dispatcher stub in pure CP (1:1 port of crates.io/multiversion_no_op)

## 安装与导入

```bash
cap add multiversion-no-op
```

```cp
import { dispatch } from "multiversion-no-op";
```

## 核心导出 API

- `export fn dispatch(comptime R: type, ctx: auto, func: &(@TypeOf(ctx)) => R): R;`
- `export fn multiversion(comptime R: type, targets: &[]TargetSpec, ctx: auto, func: &(@TypeOf(ctx)) => R): R;`
- `export fn selectedTarget(): TargetSpec;`
- `export fn isDynamicDispatchActive(): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`multiversion_no_op@1.0.0`)，许可证：Apache-2.0 OR MIT
