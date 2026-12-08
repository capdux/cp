# simple-logger@5.2.0 (Agent Quickref)

> A logger that prints all messages with a simple, readable output format (1:1 port of crates.io/simple_logger) | License: MIT
> Import: `import { ... } from "simple-logger";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Level`
- `export enum LevelFilter`
- `export enum TimestampsKind`
- `export enum SetLoggerStatus`

## Functions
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
