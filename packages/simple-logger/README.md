[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# simple-logger

> Version: `5.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A logger that prints all messages with a simple, readable output format (1:1 port of crates.io/simple_logger)

## Install & Import

```bash
cap add simple-logger
```

```cp
import { appendBytes } from "simple-logger";
```

## Core Exported API

- `export enum Level`
- `export enum LevelFilter`
- `export class UtcOffset`
- `export enum TimestampsKind`
- `export class Metadata`
- `export class Record`
- `export class ModuleLevel`
- `export enum SetLoggerStatus`
- `export class CivilParts`
- `export class SimpleLogger`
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
## Upstream Source & License

- **Upstream**: `crates.io` (`simple_logger@5.2.0`) (https://github.com/borntyping/rust-simple_logger), License: MIT
