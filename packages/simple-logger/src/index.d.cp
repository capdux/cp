// Type definitions for CP

import { eqIgnoreCase, trim } from "cap:ascii";
import { StylePair, RESET, FG_RED, FG_YELLOW, FG_CYAN, FG_MAGENTA } from "ansi-styles";
export enum Level {
    Error,
    Warn,
    Info,
    Debug,
    Trace
}

export enum LevelFilter {
    Off,
    Error,
    Warn,
    Info,
    Debug,
    Trace
}

export class UtcOffset {
    hours: i8,
    minutes: i8,
    seconds: i8,
    fn utc(): UtcOffset;
    fn fromHms(h: i8, m: i8, s: i8): UtcOffset?;
    fn wholeSeconds(): i64;
    fn isNegative(): bool;
}

export enum TimestampsKind {
    None,
    Local,
    Utc,
    UtcOffset
}

export class Metadata {
    level: Level,
    target: &[]u8,
}

export class Record {
    metadata: Metadata,
    module_path: (&[]u8)?,
    args: &[]u8,
    thread_name: (&[]u8)?,
    timestamp_ms: i64,
    fn level(): Level;
    fn target(): &[]u8;
}

export class ModuleLevel {
    name: &[]u8,
    level: LevelFilter,
}

export enum SetLoggerStatus {
    Ok,
    AlreadyInitialized
}

export class CivilParts {
    year: u64,
    month: u64,
    day: u64,
    hour: u64,
    minute: u64,
    second: u64,
    millis: u64,
}

export fn appendBytes(out: []u8, pos: &mut usize, src: &[]u8);
export fn appendByte(out: []u8, pos: &mut usize, b: u8);
export fn appendDigits2(out: []u8, pos: &mut usize, val: u64);
export fn appendDigits3(out: []u8, pos: &mut usize, val: u64);
export fn appendDigits4(out: []u8, pos: &mut usize, val: u64);
export fn nowMillis(): i64;
export fn lookupEnv(name: &[]u8): (&[]u8)?;
export fn decomposeMillis(ts_ms: i64, offset_secs: i64): CivilParts;
export fn formatTimestamp(ts_ms: i64, offset: UtcOffset, fmt: &[]u8, out: []u8): &[]u8;
export fn levelStyle(level: Level): StylePair?;
export fn resetGlobalLoggerForTest();
export fn globalMaxLevel(): LevelFilter;
export fn isGlobalLoggerInitialized(): bool;
export class SimpleLogger {
    default_level: LevelFilter,
    module_levels: [64]ModuleLevel,
    module_count: usize,
    threads: bool,
    timestamps: TimestampsKind,
    utc_offset: UtcOffset,
    timestamps_format: (&[]u8)?,
    colors: bool,
    use_stderr: bool,
    fn new(): SimpleLogger;
    fn default(): SimpleLogger;
    fn fromEnv(): SimpleLogger;
    fn env(_: auto): &mut SimpleLogger;
    fn withLevel(_: auto, level: LevelFilter): &mut SimpleLogger;
    fn sortModuleLevels(_: auto);
    fn withModuleLevel(_: auto, target: &[]u8, level: LevelFilter): &mut SimpleLogger;
    fn withTargetLevels(_: auto, entries: &[]ModuleLevel): &mut SimpleLogger;
    fn withThreads(_: auto, enable: bool): &mut SimpleLogger;
    fn withTimestamps(_: auto, enable: bool): &mut SimpleLogger;
    fn withTimestampFormat(_: auto, fmt: &[]u8): &mut SimpleLogger;
    fn withoutTimestamps(_: auto): &mut SimpleLogger;
    fn withLocalTimestamps(_: auto): &mut SimpleLogger;
    fn withUtcTimestamps(_: auto): &mut SimpleLogger;
    fn withUtcOffset(_: auto, offset: UtcOffset): &mut SimpleLogger;
    fn withColors(_: auto, enable: bool): &mut SimpleLogger;
    fn withStderr(_: auto, enable: bool): &mut SimpleLogger;
    fn maxLevel(): LevelFilter;
    fn enabled(metadata: Metadata): bool;
    fn formatRecord(record: Record, out: []u8): &[]u8;
    fn log(record: Record);
    fn flush();
    fn init(_: auto): SetLoggerStatus;
}

export fn init(): SetLoggerStatus;
export fn initUtc(): SetLoggerStatus;
export fn initWithEnv(): SetLoggerStatus;
export fn initWithLevel(level: Level): SetLoggerStatus;
export fn initByEnv();
