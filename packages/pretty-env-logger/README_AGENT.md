# pretty-env-logger@0.6.0 (Agent Quickref)

> A logger configured via an environment variable with colored log levels and aligned module targets (1:1 port of crates.io/pretty_env_logger) | License: MIT/Apache-2.0
> Import: `import { ... } from "pretty-env-logger";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Level`
- `export enum LevelFilter`
- `export enum SetLoggerStatus`

## Functions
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
