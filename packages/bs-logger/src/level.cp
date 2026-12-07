// Log levels, ranges, and level parsing (bs-logger@0.2.6)
const std = @import("std");

pub const LEVEL_TRACE: i32 = 10;
pub const LEVEL_DEBUG: i32 = 20;
pub const LEVEL_INFO: i32 = 30;
pub const LEVEL_WARN: i32 = 40;
pub const LEVEL_ERROR: i32 = 50;
pub const LEVEL_FATAL: i32 = 60;
pub const LEVEL_MIN: i32 = -2147483648;
pub const LEVEL_MAX: i32 = 2147483647;

pub struct LogLevels {
    pub const trace: i32 = LEVEL_TRACE;
    pub const debug: i32 = LEVEL_DEBUG;
    pub const info: i32 = LEVEL_INFO;
    pub const warn: i32 = LEVEL_WARN;
    pub const err: i32 = LEVEL_ERROR;
    pub const fatal: i32 = LEVEL_FATAL;
    pub const lower: i32 = LEVEL_TRACE;
    pub const higher: i32 = LEVEL_FATAL;
}

pub const LogLevelNames: [6]string = ["trace", "debug", "info", "warn", "error", "fatal"];
pub const LogLevelValues: [6]i32 = [10, 20, 30, 40, 50, 60];

pub struct LogLevelScaleEntry {
    from: i32,
    next: i32,
    name: string,

    pub fn matches(level: i32): bool {
        if (_.from == LEVEL_MIN) return level < _.next;
        if (_.next == LEVEL_MAX) return level >= _.from;
        return level >= _.from && level < _.next;
    }
}

pub const LogLevelsScale: [6]LogLevelScaleEntry = [
    LogLevelScaleEntry { from: LEVEL_MIN, next: 20, name: "trace" },
    LogLevelScaleEntry { from: 20, next: 30, name: "debug" },
    LogLevelScaleEntry { from: 30, next: 40, name: "info" },
    LogLevelScaleEntry { from: 40, next: 50, name: "warn" },
    LogLevelScaleEntry { from: 50, next: 60, name: "error" },
    LogLevelScaleEntry { from: 60, next: LEVEL_MAX, name: "fatal" },
];

pub fn logLevelNameFor(level: i32?): string {
    if (lv := level) {
        for (entry of LogLevelsScale) {
            if (entry.matches(lv)) return entry.name;
        }
    }
    return LogLevelNames[0];
}

pub fn logLevelUpperFor(level: i32?): string {
    const name = logLevelNameFor(level);
    if (std.mem.eql(u8, name, "trace")) return "TRACE";
    if (std.mem.eql(u8, name, "debug")) return "DEBUG";
    if (std.mem.eql(u8, name, "info")) return "INFO";
    if (std.mem.eql(u8, name, "warn")) return "WARN";
    if (std.mem.eql(u8, name, "error")) return "ERROR";
    return "FATAL";
}

fn eqIgnoreCase(a: string, b: string): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        const ca = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}

pub fn parseLogLevel(raw: string): i32? {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0) return null;
    if (eqIgnoreCase(s, "trace") || eqIgnoreCase(s, "lower")) return LEVEL_TRACE;
    if (eqIgnoreCase(s, "debug")) return LEVEL_DEBUG;
    if (eqIgnoreCase(s, "info")) return LEVEL_INFO;
    if (eqIgnoreCase(s, "warn")) return LEVEL_WARN;
    if (eqIgnoreCase(s, "error")) return LEVEL_ERROR;
    if (eqIgnoreCase(s, "fatal") || eqIgnoreCase(s, "higher")) return LEVEL_FATAL;
    let val: i32 = 0;
    for (c of s) {
        if (c < '0' || c > '9') return null;
        val = val * 10 + ((c - '0') as i32);
    }
    return val;
}
