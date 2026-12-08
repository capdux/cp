// Source: crates.io/simple_logger@5.2.0 (https://github.com/borntyping/rust-simple_logger, MIT) | Upstream LOC: 578 -> CP LOC: 621 (107.4%)
//
// A logger that prints all messages with a simple, readable output format.
// Supports module-level overrides, UTC/local/offset timestamps, custom timestamp
// format descriptions, ANSI colored levels, and optional thread labels.

import { eqIgnoreCase, trim } from "cap:ascii";
import { StylePair, RESET, FG_RED, FG_YELLOW, FG_CYAN, FG_MAGENTA } from "ansi-styles";

const std = @import("std");

/// Default ISO-8601 timestamp format with explicit UTC offset.
pub const TIMESTAMP_FORMAT_OFFSET: []const u8 =
    "[year]-[month]-[day]T[hour]:[minute]:[second].[subsecond digits:3][offset_hour sign:mandatory]:[offset_minute]";

/// Default ISO-8601 timestamp format for UTC (`Z`).
pub const TIMESTAMP_FORMAT_UTC: []const u8 =
    "[year]-[month]-[day]T[hour]:[minute]:[second].[subsecond digits:3]Z";

/// Log severity levels matching `log::Level`.
pub enum Level {
    Error,
    Warn,
    Info,
    Debug,
    Trace,

    pub fn toLevelFilter(): LevelFilter {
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
            .Warn => "WARN",
            .Info => "INFO",
            .Debug => "DEBUG",
            .Trace => "TRACE",
        };
    }

    pub fn asPaddedStr(): []const u8 {
        return switch (_) {
            .Error => "ERROR",
            .Warn => "WARN ",
            .Info => "INFO ",
            .Debug => "DEBUG",
            .Trace => "TRACE",
        };
    }
}

/// Log filter thresholds matching `log::LevelFilter`.
pub enum LevelFilter {
    Off,
    Error,
    Warn,
    Info,
    Debug,
    Trace,

    pub fn rank(): u8 {
        return switch (_) {
            .Off => 0,
            .Error => 1,
            .Warn => 2,
            .Info => 3,
            .Debug => 4,
            .Trace => 5,
        };
    }

    pub fn max(other: LevelFilter): LevelFilter {
        return if (_.rank() >= other.rank()) _ else other;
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

/// Static UTC offset (hours, minutes, seconds), matching `time::UtcOffset`.
pub struct UtcOffset {
    hours: i8 = 0;
    minutes: i8 = 0;
    seconds: i8 = 0;

    pub static fn utc(): UtcOffset {
        return UtcOffset{ hours: 0, minutes: 0, seconds: 0 };
    }

    pub static fn fromHms(h: i8, m: i8, s: i8): UtcOffset? {
        if (h < -23 || h > 23) return null;
        if (m < -59 || m > 59) return null;
        if (s < -59 || s > 59) return null;
        return UtcOffset{ hours: h, minutes: m, seconds: s };
    }

    pub fn wholeSeconds(): i64 {
        return (_.hours as i64) * 3600 + (_.minutes as i64) * 60 + (_.seconds as i64);
    }

    pub fn isNegative(): bool {
        return _.wholeSeconds() < 0;
    }
}

/// Controls how timestamps are displayed in log lines.
pub enum TimestampsKind {
    None,
    Local,
    Utc,
    UtcOffset,
}

/// Metadata attached to a log record (`log::Metadata`).
pub struct Metadata {
    level: Level;
    target: []const u8;
}

/// A single log record (`log::Record`).
pub struct Record {
    metadata: Metadata;
    module_path: ([]const u8)? = null;
    args: []const u8;
    thread_name: ([]const u8)? = null;
    timestamp_ms: i64 = 0;

    pub fn level(): Level {
        return _.metadata.level;
    }

    pub fn target(): []const u8 {
        return _.metadata.target;
    }
}

/// Per-module log level override entry.
pub struct ModuleLevel {
    name: []const u8;
    level: LevelFilter;
}

/// Result status returned by `SimpleLogger.init()` and `init*()` shortcuts.
pub enum SetLoggerStatus {
    Ok,
    AlreadyInitialized,
}

/// Broken-down UTC/offset calendar date-time.
struct CivilParts {
    year: u64;
    month: u64;
    day: u64;
    hour: u64;
    minute: u64;
    second: u64;
    millis: u64;
}

fn appendBytes(out: []u8, pos: *usize, src: []const u8) {
    const avail = if (pos.* < out.len) out.len - pos.* else 0;
    const n = if (src.len < avail) src.len else avail;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out[pos.* + i] = src[i];
    }
    pos.* += n;
}

fn appendByte(out: []u8, pos: *usize, b: u8) {
    if (pos.* < out.len) {
        out[pos.*] = b;
        pos.* += 1;
    }
}

fn appendDigits2(out: []u8, pos: *usize, val: u64) {
    appendByte(out, pos, '0' + ((val / 10) % 10) as u8);
    appendByte(out, pos, '0' + (val % 10) as u8);
}

fn appendDigits3(out: []u8, pos: *usize, val: u64) {
    appendByte(out, pos, '0' + ((val / 100) % 10) as u8);
    appendByte(out, pos, '0' + ((val / 10) % 10) as u8);
    appendByte(out, pos, '0' + (val % 10) as u8);
}

fn appendDigits4(out: []u8, pos: *usize, val: u64) {
    appendByte(out, pos, '0' + ((val / 1000) % 10) as u8);
    appendByte(out, pos, '0' + ((val / 100) % 10) as u8);
    appendByte(out, pos, '0' + ((val / 10) % 10) as u8);
    appendByte(out, pos, '0' + (val % 10) as u8);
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
    while (i < name.len) : (i += 1) {
        zbuf[i] = name[i];
    }
    zbuf[name.len] = 0;
    const raw = std.c.getenv(zbuf[0..name.len :0].ptr) ?? return null;
    return std.mem.span(raw);
}

fn decomposeMillis(ts_ms: i64, offset_secs: i64): CivilParts {
    const adjusted_ms = ts_ms + offset_secs * 1000;
    const clamped: u64 = if (adjusted_ms < 0) 0 else adjusted_ms as u64;
    const total_secs: u64 = clamped / 1000;
    const millis: u64 = clamped % 1000;
    const second: u64 = total_secs % 60;
    const minute: u64 = (total_secs / 60) % 60;
    const hour: u64 = (total_secs / 3600) % 24;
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
    return CivilParts{
        year: y as u64,
        month: month,
        day: day,
        hour: hour,
        minute: minute,
        second: second,
        millis: millis,
    };
}

/// Formats a timestamp using a `time`-crate format description template.
pub fn formatTimestamp(ts_ms: i64, offset: UtcOffset, fmt: []const u8, out: []u8): []const u8 {
    const parts = decomposeMillis(ts_ms, offset.wholeSeconds());
    const off_total = offset.wholeSeconds();
    const abs_off: u64 = if (off_total < 0) (-off_total) as u64 else off_total as u64;
    const off_h: u64 = abs_off / 3600;
    const off_m: u64 = (abs_off % 3600) / 60;

    let pos: usize = 0;
    let i: usize = 0;
    while (i < fmt.len) {
        if (fmt[i] == '[') {
            if (close_rel := std.mem.indexOfScalar(u8, fmt[i + 1 ..], ']')) {
                const tok = fmt[i + 1 .. i + 1 + close_rel];
                if (std.mem.eql(u8, tok, "year")) {
                    appendDigits4(out, &pos, parts.year);
                } else if (std.mem.eql(u8, tok, "month")) {
                    appendDigits2(out, &pos, parts.month);
                } else if (std.mem.eql(u8, tok, "day")) {
                    appendDigits2(out, &pos, parts.day);
                } else if (std.mem.eql(u8, tok, "hour")) {
                    appendDigits2(out, &pos, parts.hour);
                } else if (std.mem.eql(u8, tok, "minute")) {
                    appendDigits2(out, &pos, parts.minute);
                } else if (std.mem.eql(u8, tok, "second")) {
                    appendDigits2(out, &pos, parts.second);
                } else if (std.mem.startsWith(u8, tok, "subsecond")) {
                    appendDigits3(out, &pos, parts.millis);
                } else if (std.mem.startsWith(u8, tok, "offset_hour")) {
                    appendByte(out, &pos, if (off_total < 0) '-' else '+');
                    appendDigits2(out, &pos, off_h);
                } else if (std.mem.startsWith(u8, tok, "offset_minute")) {
                    appendDigits2(out, &pos, off_m);
                } else {
                    appendBytes(out, &pos, fmt[i .. i + 2 + close_rel]);
                }
                i += close_rel + 2;
                continue;
            }
        }
        appendByte(out, &pos, fmt[i]);
        i += 1;
    }
    return out[0..pos];
}

fn levelStyle(level: Level): StylePair? {
    return switch (level) {
        .Error => FG_RED,
        .Warn => FG_YELLOW,
        .Info => FG_CYAN,
        .Debug => FG_MAGENTA,
        .Trace => null,
    };
}

let GLOBAL_INITIALIZED: bool = false;
let GLOBAL_MAX_LEVEL: LevelFilter = LevelFilter.Off;
let GLOBAL_LOGGER: SimpleLogger = SimpleLogger.new();

/// Resets the global logger state (for unit testing).
pub fn resetGlobalLoggerForTest() {
    GLOBAL_INITIALIZED = false;
    GLOBAL_MAX_LEVEL = LevelFilter.Off;
    GLOBAL_LOGGER = SimpleLogger.new();
}

/// Returns the configured global maximum log level.
pub fn globalMaxLevel(): LevelFilter {
    return GLOBAL_MAX_LEVEL;
}

/// Returns whether the global logger has been initialized.
pub fn isGlobalLoggerInitialized(): bool {
    return GLOBAL_INITIALIZED;
}

/// Implements `Log` and a set of simple builder methods for configuration.
pub struct SimpleLogger {
    /// The default logging level.
    default_level: LevelFilter = LevelFilter.Trace;

    /// Per-module logging level overrides, kept sorted from most-specific
    /// (longest prefix) to least-specific (shortest prefix).
    module_levels: [64]ModuleLevel = undefined;
    module_count: usize = 0;

    /// Whether to include thread names (and IDs) in log lines.
    threads: bool = false;

    /// Controls how timestamps are displayed.
    timestamps: TimestampsKind = TimestampsKind.Utc;
    utc_offset: UtcOffset = UtcOffset.utc();
    timestamps_format: ([]const u8)? = null;

    /// Whether to use ANSI color output.
    colors: bool = true;

    /// Whether to write to stderr instead of stdout.
    use_stderr: bool = false;

    /// Creates a new `SimpleLogger` with default level `LevelFilter.Trace`,
    /// UTC timestamps, colors enabled, and threads disabled.
    pub static fn new(): SimpleLogger {
        return SimpleLogger{};
    }

    /// Alias for `SimpleLogger.new()`.
    pub static fn default(): SimpleLogger {
        return SimpleLogger.new();
    }

    /// Deprecated in favor of `env()`. Starts at `Error` then applies `RUST_LOG`.
    pub static fn fromEnv(): SimpleLogger {
        let l = SimpleLogger.new();
        * = l.withLevel(LevelFilter.Error);
        * = l.env();
        return l;
    }

    /// Reads the `RUST_LOG` environment variable and updates `default_level`
    /// if it parses as a valid `LevelFilter`.
    pub fn env(*_): *SimpleLogger {
        if (val := lookupEnv("RUST_LOG")) {
            if (lvl := LevelFilter.fromStr(val)) {
                _.default_level = lvl;
            }
        }
        return _;
    }

    /// Sets the default log level.
    pub fn withLevel(*_, level: LevelFilter): *SimpleLogger {
        _.default_level = level;
        return _;
    }

    fn sortModuleLevels(*_) {
        // Insertion sort descending by target name length (most specific first)
        let i: usize = 1;
        while (i < _.module_count) : (i += 1) {
            const key = _.module_levels[i];
            let j: usize = i;
            while (j > 0 && _.module_levels[j - 1].name.len < key.name.len) {
                _.module_levels[j] = _.module_levels[j - 1];
                j -= 1;
            }
            _.module_levels[j] = key;
        }
    }

    /// Overrides the log level for a specific module and all its sub-modules.
    pub fn withModuleLevel(*_, target: []const u8, level: LevelFilter): *SimpleLogger {
        if (_.module_count < 64) {
            _.module_levels[_.module_count] = ModuleLevel{ name: target, level: level };
            _.module_count += 1;
            _.sortModuleLevels();
        }
        return _;
    }

    /// Replaces all module overrides from a slice of `ModuleLevel` entries.
    pub fn withTargetLevels(*_, entries: []const ModuleLevel): *SimpleLogger {
        _.module_count = 0;
        let i: usize = 0;
        while (i < entries.len && _.module_count < 64) : (i += 1) {
            _.module_levels[_.module_count] = entries[i];
            _.module_count += 1;
        }
        _.sortModuleLevels();
        return _;
    }

    /// Controls whether thread names are printed.
    pub fn withThreads(*_, enable: bool): *SimpleLogger {
        _.threads = enable;
        return _;
    }

    /// Controls whether timestamps are printed (true = Local, false = None).
    pub fn withTimestamps(*_, enable: bool): *SimpleLogger {
        _.timestamps = if (enable) TimestampsKind.Local else TimestampsKind.None;
        return _;
    }

    /// Controls the format description used for timestamps.
    pub fn withTimestampFormat(*_, fmt: []const u8): *SimpleLogger {
        _.timestamps_format = fmt;
        return _;
    }

    /// Disables timestamps.
    pub fn withoutTimestamps(*_): *SimpleLogger {
        _.timestamps = TimestampsKind.None;
        return _;
    }

    /// Displays timestamps using the local timezone.
    pub fn withLocalTimestamps(*_): *SimpleLogger {
        _.timestamps = TimestampsKind.Local;
        return _;
    }

    /// Displays timestamps using UTC.
    pub fn withUtcTimestamps(*_): *SimpleLogger {
        _.timestamps = TimestampsKind.Utc;
        return _;
    }

    /// Displays timestamps using a static UTC offset.
    pub fn withUtcOffset(*_, offset: UtcOffset): *SimpleLogger {
        _.timestamps = TimestampsKind.UtcOffset;
        _.utc_offset = offset;
        return _;
    }

    /// Controls whether ANSI colors are enabled.
    pub fn withColors(*_, enable: bool): *SimpleLogger {
        _.colors = enable;
        return _;
    }

    /// Controls whether output goes to stderr instead of stdout.
    pub fn withStderr(*_, enable: bool): *SimpleLogger {
        _.use_stderr = enable;
        return _;
    }

    /// Returns the maximum enabled `LevelFilter` across default and module overrides.
    pub fn maxLevel(): LevelFilter {
        let best = _.default_level;
        let i: usize = 0;
        while (i < _.module_count) : (i += 1) {
            best = best.max(_.module_levels[i].level);
        }
        return best;
    }

    /// Returns true if a log record with `metadata` passes level filtering.
    pub fn enabled(metadata: Metadata): bool {
        let effective = _.default_level;
        let i: usize = 0;
        while (i < _.module_count) : (i += 1) {
            if (std.mem.startsWith(u8, metadata.target, _.module_levels[i].name)) {
                effective = _.module_levels[i].level;
                break;
            }
        }
        return metadata.level.toLevelFilter().rank() <= effective.rank();
    }

    /// Formats a `Record` into `out` following `simple_logger`'s exact layout:
    /// `{timestamp}{level_string} [{target}{thread}] {args}`
    pub fn formatRecord(record: Record, out: []u8): []const u8 {
        if (!_.enabled(record.metadata)) return out[0..0];

        let pos: usize = 0;
        let ts_buf: [64]u8 = undefined;

        switch (_.timestamps) {
            .None => {},
            .Utc => {
                const ts_val = if (record.timestamp_ms != 0) record.timestamp_ms else nowMillis();
                const fmt = _.timestamps_format ?? TIMESTAMP_FORMAT_UTC;
                const ts = formatTimestamp(ts_val, UtcOffset.utc(), fmt, ts_buf[0..]);
                appendBytes(out, &pos, ts);
                appendByte(out, &pos, ' ');
            },
            .Local => {
                const ts_val = if (record.timestamp_ms != 0) record.timestamp_ms else nowMillis();
                const fmt = _.timestamps_format ?? TIMESTAMP_FORMAT_OFFSET;
                const ts = formatTimestamp(ts_val, _.utc_offset, fmt, ts_buf[0..]);
                appendBytes(out, &pos, ts);
                appendByte(out, &pos, ' ');
            },
            .UtcOffset => {
                const ts_val = if (record.timestamp_ms != 0) record.timestamp_ms else nowMillis();
                const fmt = _.timestamps_format ?? TIMESTAMP_FORMAT_OFFSET;
                const ts = formatTimestamp(ts_val, _.utc_offset, fmt, ts_buf[0..]);
                appendBytes(out, &pos, ts);
                appendByte(out, &pos, ' ');
            },
        }

        const lvl_str = record.level().asPaddedStr();
        if (_.colors) {
            if (st := levelStyle(record.level())) {
                appendBytes(out, &pos, st.open);
                appendBytes(out, &pos, lvl_str);
                appendBytes(out, &pos, RESET.open);
            } else {
                appendBytes(out, &pos, lvl_str);
            }
        } else {
            appendBytes(out, &pos, lvl_str);
        }

        const target = if (record.target().len > 0) record.target() else (record.module_path ?? "");
        appendBytes(out, &pos, " [");
        appendBytes(out, &pos, target);
        if (_.threads) {
            appendByte(out, &pos, '@');
            appendBytes(out, &pos, record.thread_name ?? "?");
        }
        appendBytes(out, &pos, "] ");
        appendBytes(out, &pos, record.args);
        return out[0..pos];
    }

    /// Formats and writes the log record if enabled.
    pub fn log(record: Record) {
        if (!_.enabled(record.metadata)) return;
        let buf: [1024]u8 = undefined;
        const line = _.formatRecord(record, buf[0..]);
        if (line.len == 0) return;
        const fd: std.posix.fd_t = if (_.use_stderr) 2 else 1;
        * = std.os.linux.write(fd, line.ptr, line.len);
        const nl: [1]u8 = ['\n'];
        * = std.os.linux.write(fd, &nl[0], 1);
    }

    /// Flushes any buffered records (no-op, matching upstream `SimpleLogger`).
    pub fn flush() {}

    /// Installs this logger as the global logger.
    pub fn init(*_): SetLoggerStatus {
        if (GLOBAL_INITIALIZED) return SetLoggerStatus.AlreadyInitialized;
        GLOBAL_MAX_LEVEL = _.maxLevel();
        GLOBAL_LOGGER = _.*;
        GLOBAL_INITIALIZED = true;
        return SetLoggerStatus.Ok;
    }
}

/// Initialises the logger with its default configuration.
pub fn init(): SetLoggerStatus {
    let l = SimpleLogger.new();
    return l.init();
}

/// Initialises the logger with UTC timestamps.
pub fn initUtc(): SetLoggerStatus {
    let l = SimpleLogger.new();
    * = l.withUtcTimestamps();
    return l.init();
}

/// Initialises the logger with the `RUST_LOG` environment variable.
pub fn initWithEnv(): SetLoggerStatus {
    let l = SimpleLogger.new();
    * = l.env();
    return l.init();
}

/// Initialises the logger with a specific log level.
pub fn initWithLevel(level: Level): SetLoggerStatus {
    let l = SimpleLogger.new();
    * = l.withLevel(level.toLevelFilter());
    return l.init();
}

/// Deprecated shortcut equivalent to `initWithEnv()`.
pub fn initByEnv() {
    * = initWithEnv();
}
