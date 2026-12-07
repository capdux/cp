[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# standard-as-callback

> 版本：`2.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Bridge Result/Promise-style outcomes to Node-style (err, value) callbacks with spread and error normalization (migrated from npm/standard-as-callback@2.1.0)

## 安装与导入

```bash
cap add standard-as-callback
```

```cp
import { Outcome } from "standard-as-callback";
```

## 核心导出 API

- `export fn Outcome(comptime T: type): type;`
- `export fn normalizeReason(reason: &[]u8): &[]u8;`
- `export fn asCallback(comptime T: type, outcome: Outcome(T), nodeback: (&((&[]u8)?, T?) => void)?, _: Options): Outcome(T);`
- `export fn asCallbackWithCtx(comptime T: type, comptime Ctx: type, outcome: Outcome(T), ctx: Ctx, nodeback: (&(Ctx, (&[]u8)?, T?) => !void)?): !Outcome(T);`
- `export fn asCallbackSpread(comptime T: type, outcome: Outcome([]const T), nodeback: (&((&[]u8)?, &[]T) => void)?, options: Options): Outcome([]const T);`
