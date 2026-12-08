// Source: crates.io/pretty_env_logger@0.6.0 (https://github.com/seanmonstar/pretty-env-logger, MIT/Apache-2.0) | Upstream LOC: 233 -> CP LOC: 270 (115.9%)
//
// A logger configured via an environment variable with colored log levels,
// bold aligned module targets, and optional millisecond timestamps.

import { eqIgnoreCase, trim } from "cap:ascii";
import { StylePair, BOLD, RESET, FG_RED, FG_GREEN, FG_YELLOW, FG_BLUE, FG_MAGENTA } from "ansi-styles";

const std = @import("std");

pub enum Level {
    Error,
    Warn,
    Info,
    Debug,
    Trace,

    pub fn toFilter(): LevelFilter {
        return switch (_) {
            .Error => LevelFilter.Error,
            .Warn => LevelFilter.Warn,
            .Info => LevelFilter.Info,
            .Debug => LevelFilter.Debug,
            .Trace => LevelFilter.Trace,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Error => "ERROR",
            .Warn => "WARN ",
            .Info => "INFO ",
            .Debug => "DEBUG",
            .Trace => "TRACE",
        };
    }
}

pub enum LevelFilter {
    Off,
    Error,
    Warn,
    Info,
    Debug,
    Trace,

    pub fn rank(): u8 {
        return switch (_) {
            .Off => 0, .Error => 1, .Warn => 2, .Info => 3, .Debug => 4, .Trace => 5,
        };
    }

    pub static fn fromStr(s: []const u8): LevelFilter? {
        const t = trim(s);
        if (eqIgnoreCase(t, "off")) return LevelFilter.Off;
        if (eqIgnoreCase(t, "error")) return LevelFilter.Error;
        if (eqIgnoreCase(t, "warn")) return LevelFilter.Warn;
        if (eqIgnoreCase(t, "info")) return LevelFilter.Info;
        if (eqIgnoreCase(t, "debug")) return LevelFilter.Debug;
        if (eqIgnoreCase(t, "trace")) return LevelFilter.Trace;
        return null;
    }
}

pub struct LogRecord {
    level: Level;
    target: []const u8;
    args: []const u8;
    timestamp_ms: i64 = 0;
}

pub struct StyledLevel {
    style: StylePair;
    label: []const u8;
}

pub struct ModuleFilter {
    target: []const u8;
    level: LevelFilter;
}

pub enum SetLoggerStatus { Ok, AlreadyInitialized }

let MAX_MODULE_WIDTH: usize = 0;
let GLOBAL_INITIALIZED: bool = false;
let GLOBAL_BUILDER: Builder = Builder.new();

pub fn maxTargetWidth(target: []const u8): usize {
    if (MAX_MODULE_WIDTH < target.len) {
        MAX_MODULE_WIDTH = target.len;
        return target.len;
    }
    return MAX_MODULE_WIDTH;
}

pub fn resetMaxTargetWidth() { MAX_MODULE_WIDTH = 0; }

pub fn resetGlobalLoggerForTest() {
    GLOBAL_INITIALIZED = false;
    GLOBAL_BUILDER = Builder.new();
    MAX_MODULE_WIDTH = 0;
}

pub fn coloredLevel(level: Level): StyledLevel {
    return switch (level) {
        .Trace => StyledLevel{ style: FG_MAGENTA, label: "TRACE" },
        .Debug => StyledLevel{ style: FG_BLUE, label: "DEBUG" },
        .Info => StyledLevel{ style: FG_GREEN, label: "INFO " },
        .Warn => StyledLevel{ style: FG_YELLOW, label: "WARN " },
        .Error => StyledLevel{ style: FG_RED, label: "ERROR" },
    };
}

fn appendBytes(out: []u8, pos: *usize, src: []const u8) {
    const avail = if (pos.* < out.len) out.len - pos.* else 0;
    const n = if (src.len < avail) src.len else avail;
    let i: usize = 0;
    while (i < n) : (i += 1) { out[pos.* + i] = src[i]; }
    pos.* += n;
}

fn nowMillis(): i64 {
    let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
    * = std.os.linux.clock_gettime(.REALTIME, &ts);
    return (ts.sec as i64) * 1000 + @divTrunc(ts.nsec as i64, 1_000_000);
}

fn lookupEnv(name: []const u8): ([]const u8)? {
    if (name.len == 0 || name.len >= 255) return null;
    let zbuf: [256]u8 = undefined;
    let i: usize = 0;
    while (i < name.len) : (i += 1) { zbuf[i] = name[i]; }
    zbuf[name.len] = 0;
    const raw = std.c.getenv(zbuf[0..name.len :0].ptr) ?? return null;
    return std.mem.span(raw);
}

pub fn formatTimestampMillis(ts_ms: i64, out: []u8): []const u8 {
    const clamped: u64 = if (ts_ms < 0) 0 else ts_ms as u64;
    const total_secs: u64 = clamped / 1000;
    const z: i64 = (total_secs / 86400) as i64 + 719468;
    const era: i64 = @divFloor(z, 146097);
    const doe: u64 = (z - era * 146097) as u64;
    const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let y: i64 = yoe as i64 + era * 400;
    const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const mp: u64 = (5 * doy + 2) / 153;
    const day: u64 = doy - (153 * mp + 2) / 5 + 1;
    const month: u64 = if (mp < 10) mp + 3 else mp - 9;
    if (month <= 2) y += 1;
    return std.fmt.bufPrint(out, "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}Z", .{
        y as u64, month, day, (total_secs / 3600) % 24, (total_secs / 60) % 60, total_secs % 60, clamped % 1000,
    }) catch out[0..0];
}

pub struct Builder {
    default_level: LevelFilter = LevelFilter.Error;
    timed: bool = false;
    use_colors: bool = true;
    module_filters: [32]ModuleFilter = undefined;
    module_count: usize = 0;

    pub static fn new(): Builder { return Builder{}; }
    pub fn filterLevel(*_, level: LevelFilter): *Builder { _.default_level = level; return _; }

    pub fn filterModule(*_, target: []const u8, level: LevelFilter): *Builder {
        if (_.module_count < 32) {
            _.module_filters[_.module_count] = ModuleFilter{ target: target, level: level };
            _.module_count += 1;
        }
        return _;
    }

    pub fn parseFilters(*_, spec: []const u8): *Builder {
        let start: usize = 0;
        let i: usize = 0;
        while (i <= spec.len) : (i += 1) {
            if (i == spec.len || spec[i] == ',') {
                const part = trim(spec[start..i]);
                if (part.len > 0) {
                    if (eq_idx := std.mem.indexOfScalar(u8, part, '=')) {
                        if (lvl := LevelFilter.fromStr(trim(part[eq_idx + 1 ..]))) {
                            * = _.filterModule(trim(part[0..eq_idx]), lvl);
                        }
                    } else if (lvl := LevelFilter.fromStr(part)) {
                        _.default_level = lvl;
                    } else {
                        * = _.filterModule(part, LevelFilter.Trace);
                    }
                }
                start = i + 1;
            }
        }
        return _;
    }

    pub fn enabled(level: Level, target: []const u8): bool {
        let best_len: usize = 0;
        let matched = false;
        let eff_level = _.default_level;
        let i: usize = 0;
        while (i < _.module_count) : (i += 1) {
            const mf = _.module_filters[i];
            if (std.mem.startsWith(u8, target, mf.target) && (!matched || mf.target.len >= best_len)) {
                best_len = mf.target.len;
                eff_level = mf.level;
                matched = true;
            }
        }
        return level.toFilter().rank() <= eff_level.rank();
    }

    pub fn formatRecord(record: LogRecord, out: []u8): []const u8 {
        let pos: usize = 0;
        const max_w = maxTargetWidth(record.target);
        const styled = coloredLevel(record.level);
        let ts_buf: [32]u8 = undefined;
        appendBytes(out, &pos, " ");
        if (_.timed) {
            const ts_val = if (record.timestamp_ms != 0) record.timestamp_ms else nowMillis();
            appendBytes(out, &pos, formatTimestampMillis(ts_val, ts_buf[0..]));
            appendBytes(out, &pos, " ");
        }
        if (_.use_colors) {
            appendBytes(out, &pos, styled.style.open);
            appendBytes(out, &pos, styled.label);
            appendBytes(out, &pos, RESET.open);
        } else {
            appendBytes(out, &pos, styled.label);
        }
        appendBytes(out, &pos, " ");
        if (_.use_colors) appendBytes(out, &pos, BOLD.open);
        appendBytes(out, &pos, record.target);
        let pad: usize = record.target.len;
        while (pad < max_w) : (pad += 1) { appendBytes(out, &pos, " "); }
        if (_.use_colors) appendBytes(out, &pos, RESET.open);
        appendBytes(out, &pos, " > ");
        appendBytes(out, &pos, record.args);
        appendBytes(out, &pos, "\n");
        return out[0..pos];
    }

    pub fn tryInit(): SetLoggerStatus {
        if (GLOBAL_INITIALIZED) return SetLoggerStatus.AlreadyInitialized;
        GLOBAL_BUILDER = _;
        GLOBAL_INITIALIZED = true;
        return SetLoggerStatus.Ok;
    }
}

pub fn formattedBuilder(): Builder { return Builder{ timed: false }; }
pub fn formattedTimedBuilder(): Builder { return Builder{ timed: true }; }

pub fn tryInitCustomEnv(env_var_name: []const u8): SetLoggerStatus {
    let builder = formattedBuilder();
    if (s := lookupEnv(env_var_name)) { * = builder.parseFilters(s); }
    return builder.tryInit();
}

pub fn tryInitTimedCustomEnv(env_var_name: []const u8): SetLoggerStatus {
    let builder = formattedTimedBuilder();
    if (s := lookupEnv(env_var_name)) { * = builder.parseFilters(s); }
    return builder.tryInit();
}

pub fn tryInit(): SetLoggerStatus { return tryInitCustomEnv("RUST_LOG"); }
pub fn tryInitTimed(): SetLoggerStatus { return tryInitTimedCustomEnv("RUST_LOG"); }
pub fn init() { * = tryInit(); }
pub fn initTimed() { * = tryInitTimed(); }
pub fn initCustomEnv(env_var_name: []const u8) { * = tryInitCustomEnv(env_var_name); }
