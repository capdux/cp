[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# pretty-env-logger

> Version: `0.6.0` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A logger configured via an environment variable with colored log levels and aligned module targets (1:1 port of crates.io/pretty_env_logger)

## Install & Import

```bash
cap add pretty-env-logger
```

```cp
import { maxTargetWidth } from "pretty-env-logger";
```

## Core Exported API

- `export enum Level`
- `export enum LevelFilter`
- `export class LogRecord`
- `export class StyledLevel`
- `export class ModuleFilter`
- `export enum SetLoggerStatus`
- `export class Builder`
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
## Upstream Source & License

- **Upstream**: `crates.io` (`pretty_env_logger@0.6.0`) (https://github.com/seanmonstar/pretty-env-logger), License: MIT/Apache-2.0
