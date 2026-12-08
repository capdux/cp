[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# simple-logger

> 版本：`5.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A logger that prints all messages with a simple, readable output format (1:1 port of crates.io/simple_logger)

## 安装与导入

```bash
cap add simple-logger
```

```cp
import { appendBytes } from "simple-logger";
```

## 核心导出 API

- `export enum Level`
- `export enum LevelFilter`
- `export enum TimestampsKind`
- `export enum SetLoggerStatus`
- `export fn appendBytes(out: []u8, pos: &mut usize, src: &[]u8);`
- `export fn appendByte(out: []u8, pos: &mut usize, b: u8);`
- `export fn appendDigits2(out: []u8, pos: &mut usize, val: u64);`
- `export fn appendDigits3(out: []u8, pos: &mut usize, val: u64);`
- `export fn appendDigits4(out: []u8, pos: &mut usize, val: u64);`
- `export fn nowMillis(): i64;`
- `export fn lookupEnv(name: &[]u8): (&[]u8)?;`
- `export fn decomposeMillis(ts_ms: i64, offset_secs: i64): CivilParts;`
- `export fn formatTimestamp(ts_ms: i64, offset: UtcOffset, fmt: &[]u8, out: []u8): &[]u8;`
- `export fn levelStyle(level: Level): StylePair?;`
- `export fn resetGlobalLoggerForTest();`
- `export fn globalMaxLevel(): LevelFilter;`
- `export fn isGlobalLoggerInitialized(): bool;`
- `export fn init(): SetLoggerStatus;`
- `export fn initUtc(): SetLoggerStatus;`
- `export fn initWithEnv(): SetLoggerStatus;`
- `export fn initWithLevel(level: Level): SetLoggerStatus;`
- `export fn initByEnv();`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`simple_logger@5.2.0`)，许可证：MIT
