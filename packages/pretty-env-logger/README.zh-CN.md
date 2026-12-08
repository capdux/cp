[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# pretty-env-logger

> 版本：`0.6.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A logger configured via an environment variable with colored log levels and aligned module targets (1:1 port of crates.io/pretty_env_logger)

## 安装与导入

```bash
cap add pretty-env-logger
```

```cp
import { maxTargetWidth } from "pretty-env-logger";
```

## 核心导出 API

- `export enum Level`
- `export enum LevelFilter`
- `export enum SetLoggerStatus`
- `export fn maxTargetWidth(target: &[]u8): usize;`
- `export fn resetMaxTargetWidth();`
- `export fn resetGlobalLoggerForTest();`
- `export fn coloredLevel(level: Level): StyledLevel;`
- `export fn appendBytes(out: []u8, pos: &mut usize, src: &[]u8);`
- `export fn nowMillis(): i64;`
- `export fn lookupEnv(name: &[]u8): (&[]u8)?;`
- `export fn formatTimestampMillis(ts_ms: i64, out: []u8): &[]u8;`
- `export fn formattedBuilder(): Builder;`
- `export fn formattedTimedBuilder(): Builder;`
- `export fn tryInitCustomEnv(env_var_name: &[]u8): SetLoggerStatus;`
- `export fn tryInitTimedCustomEnv(env_var_name: &[]u8): SetLoggerStatus;`
- `export fn tryInit(): SetLoggerStatus;`
- `export fn tryInitTimed(): SetLoggerStatus;`
- `export fn init();`
- `export fn initTimed();`
- `export fn initCustomEnv(env_var_name: &[]u8);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`pretty_env_logger@0.6.0`)，许可证：MIT/Apache-2.0
