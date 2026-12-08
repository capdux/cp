[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# test-log

> 版本：`0.2.21` | 许可证：`Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Test runner logging & tracing initialization wrapper in pure CP (1:1 port of crates.io/test-log)

## 安装与导入

```bash
cap add test-log
```

```cp
import { initTestLogging } from "test-log";
```

## 核心导出 API

- `export fn initTestLogging(cfg: TestLogConfig): bool;`
- `export fn resetTestLogging();`
- `export fn activeLevel(): LogLevel;`
- `export fn isInitialized(): bool;`
- `export fn runWithLogging(comptime R: type, cfg: TestLogConfig, ctx: auto, test_fn: &(@TypeOf(ctx)) => R): R;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`test-log@0.2.21`)，许可证：Apache-2.0 OR MIT
