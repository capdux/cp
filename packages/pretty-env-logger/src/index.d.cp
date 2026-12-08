// Type definitions for CP

import { eqIgnoreCase, trim } from "cap:ascii";
import { StylePair, BOLD, RESET, FG_RED, FG_GREEN, FG_YELLOW, FG_BLUE, FG_MAGENTA } from "ansi-styles";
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

export class LogRecord {
    level: Level,
    target: &[]u8,
    args: &[]u8,
    timestamp_ms: i64,
}

export class StyledLevel {
    style: StylePair,
    label: &[]u8,
}

export class ModuleFilter {
    target: &[]u8,
    level: LevelFilter,
}

export enum SetLoggerStatus {
    Ok,
    AlreadyInitialized
}

export fn maxTargetWidth(target: &[]u8): usize;
export fn resetMaxTargetWidth();
export fn resetGlobalLoggerForTest();
export fn coloredLevel(level: Level): StyledLevel;
export fn appendBytes(out: []u8, pos: &mut usize, src: &[]u8);
export fn nowMillis(): i64;
export fn lookupEnv(name: &[]u8): (&[]u8)?;
export fn formatTimestampMillis(ts_ms: i64, out: []u8): &[]u8;
export class Builder {
    default_level: LevelFilter,
    timed: bool,
    use_colors: bool,
    module_filters: [32]ModuleFilter,
    module_count: usize,
    fn new(): Builder;
    fn filterLevel(_: auto, level: LevelFilter): &mut Builder;
    fn filterModule(_: auto, target: &[]u8, level: LevelFilter): &mut Builder;
    fn parseFilters(_: auto, spec: &[]u8): &mut Builder;
    fn enabled(level: Level, target: &[]u8): bool;
    fn formatRecord(record: LogRecord, out: []u8): &[]u8;
    fn tryInit(): SetLoggerStatus;
}

export fn formattedBuilder(): Builder;
export fn formattedTimedBuilder(): Builder;
export fn tryInitCustomEnv(env_var_name: &[]u8): SetLoggerStatus;
export fn tryInitTimedCustomEnv(env_var_name: &[]u8): SetLoggerStatus;
export fn tryInit(): SetLoggerStatus;
export fn tryInitTimed(): SetLoggerStatus;
export fn init();
export fn initTimed();
export fn initCustomEnv(env_var_name: &[]u8);
