// Core logging primitives for `fern`: `Level`, `LevelFilter`, `Metadata`,
// `Record`, `SetLoggerError`, and `GlobalLogger` registration.
//
// Mirrors the `log` crate abstractions consumed by `fern` v0.7.1 so `fern`
// works out of the box in pure CP with zero external dependencies.

const std = @import("std");

/// Severity level of an individual log record.
///
/// Ordered from highest severity (`err` = 1) to lowest severity (`trace` = 5),
/// matching `log::Level` semantics where `Level.err < Level.warn < Level.info < Level.debug < Level.trace`.
pub enum Level: u8 {
    /// Designates very serious errors.
    err = 1,
    /// Designates hazardous situations.
    warn = 2,
    /// Designates useful information.
    info = 3,
    /// Designates lower priority information.
    debug = 4,
    /// Designates very low priority, often extremely verbose, information.
    trace = 5,

    /// Return the canonical uppercase string representation (`"ERROR"`, `"WARN"`,
    /// `"INFO"`, `"DEBUG"`, `"TRACE"`).
    pub fn asStr(): []const u8 {
        switch (_) {
            .err => return "ERROR",
            .warn => return "WARN",
            .info => return "INFO",
            .debug => return "DEBUG",
            .trace => return "TRACE",
        }
    }

    /// Return the padded 5-character uppercase string representation.
    pub fn asPaddedStr(): []const u8 {
        switch (_) {
            .err => return "ERROR",
            .warn => return "WARN ",
            .info => return "INFO ",
            .debug => return "DEBUG",
            .trace => return "TRACE",
        }
    }

    /// Return the lowercase string representation.
    pub fn asLowerStr(): []const u8 {
        switch (_) {
            .err => return "error",
            .warn => return "warn",
            .info => return "info",
            .debug => return "debug",
            .trace => return "trace",
        }
    }

    /// Convert this `Level` to its corresponding `LevelFilter`.
    pub fn toLevelFilter(): LevelFilter {
        switch (_) {
            .err => return .err,
            .warn => return .warn,
            .info => return .info,
            .debug => return .debug,
            .trace => return .trace,
        }
    }

    /// Parse a log level name case-insensitively (`"error"`, `"warn"`, `"info"`,
    /// `"debug"`, `"trace"`). Returns `null` for unrecognized strings.
    pub static fn fromStr(input: []const u8): Level? {
        if (std.ascii.eqlIgnoreCase(input, "error") or std.ascii.eqlIgnoreCase(input, "err")) return .err;
        if (std.ascii.eqlIgnoreCase(input, "warn") or std.ascii.eqlIgnoreCase(input, "warning")) return .warn;
        if (std.ascii.eqlIgnoreCase(input, "info")) return .info;
        if (std.ascii.eqlIgnoreCase(input, "debug")) return .debug;
        if (std.ascii.eqlIgnoreCase(input, "trace")) return .trace;
        return null;
    }

    /// Return the numeric rank (1 = err .. 5 = trace).
    pub fn rank(): u8 {
        return @intFromEnum(_);
    }

    /// Compare two levels by verbosity (`err < warn < info < debug < trace`).
    pub fn cmp(other: Level): std.math.Order {
        return std.math.order(_.rank(), other.rank());
    }
}

/// Filter threshold controlling the maximum verbosity accepted by a logger.
///
/// Ordered from `off` (0, disables all logging) through `trace` (5, enables all).
/// A record of `level` is enabled under `filter` iff `level.rank() <= filter.rank()`.
pub enum LevelFilter: u8 {
    /// A level lower than all log levels (disables logging completely).
    off = 0,
    /// Corresponds to the `err` log level.
    err = 1,
    /// Corresponds to the `warn` log level.
    warn = 2,
    /// Corresponds to the `info` log level.
    info = 3,
    /// Corresponds to the `debug` log level.
    debug = 4,
    /// Corresponds to the `trace` log level.
    trace = 5,

    /// Return the canonical uppercase string representation.
    pub fn asStr(): []const u8 {
        switch (_) {
            .off => return "OFF",
            .err => return "ERROR",
            .warn => return "WARN",
            .info => return "INFO",
            .debug => return "DEBUG",
            .trace => return "TRACE",
        }
    }

    /// Parse a `LevelFilter` name case-insensitively (`"off"`, `"error"`,
    /// `"warn"`, `"info"`, `"debug"`, `"trace"`).
    pub static fn fromStr(input: []const u8): LevelFilter? {
        if (std.ascii.eqlIgnoreCase(input, "off")) return .off;
        if (lvl := Level.fromStr(input)) return lvl.toLevelFilter();
        return null;
    }

    /// Return the numeric rank (0 = off .. 5 = trace).
    pub fn rank(): u8 {
        return @intFromEnum(_);
    }

    /// Returns `true` if `level` passes this `LevelFilter` threshold.
    pub fn allows(level: Level): bool {
        return level.rank() <= _.rank();
    }

    /// Return the more verbose of two `LevelFilter` values.
    pub fn maxWith(other: LevelFilter): LevelFilter {
        if (other.rank() > _.rank()) return other;
        return _;
    }

    /// Return the less verbose of two `LevelFilter` values.
    pub fn minWith(other: LevelFilter): LevelFilter {
        if (other.rank() < _.rank()) return other;
        return _;
    }

    /// Convert to a `Level`, returning `null` for `.off`.
    pub fn toLevel(): Level? {
        switch (_) {
            .off => return null,
            .err => return .err,
            .warn => return .warn,
            .info => return .info,
            .debug => return .debug,
            .trace => return .trace,
        }
    }

    /// Compare two `LevelFilter` values by verbosity rank.
    pub fn cmp(other: LevelFilter): std.math.Order {
        return std.math.order(_.rank(), other.rank());
    }
}

/// Metadata describing a log message without its formatted payload.
///
/// Passed to `Dispatch::filter` predicates and `enabled` checks.
pub struct Metadata {
    /// Severity level of the message.
    level: Level,
    /// Target module path (e.g. `"hyper::http::h1"` or `"app::server"`).
    target: []const u8,

    /// Construct a `Metadata` value.
    pub static fn init(level: Level, target: []const u8): Metadata {
        return Metadata {
            level: level,
            target: target,
        };
    }

    /// Return the verbosity level.
    pub fn getLevel(): Level {
        return _.level;
    }

    /// Return the target module name.
    pub fn getTarget(): []const u8 {
        return _.target;
    }

    /// Returns `true` if two `Metadata` values have equal level and target.
    pub fn eql(other: Metadata): bool {
        return _.level == other.level and std.mem.eql(u8, _.target, other.target);
    }
}

/// A complete log event passed through a `fern` dispatch tree.
///
/// Mirrors `log::Record`: carries `metadata`, the message payload (`body`),
/// and optional source location fields (`module_path`, `file`, `line`).
pub struct Record {
    /// Associated level and target metadata.
    metadata: Metadata,
    /// Formatted message text.
    body: []const u8,
    /// Optional module path where the log was emitted.
    module_path: ([]const u8)? = null,
    /// Optional source file path.
    file: ([]const u8)? = null,
    /// Optional source line number.
    line: u32? = null,

    /// Construct a `Record` with level, target, and message body.
    pub static fn init(lvl: Level, tgt: []const u8, body: []const u8): Record {
        return Record {
            metadata: Metadata.init(lvl, tgt),
            body: body,
            module_path: null,
            file: null,
            line: null,
        };
    }

    /// Construct a `Record` with full source location metadata.
    pub static fn initFull(
        lvl: Level,
        tgt: []const u8,
        body: []const u8,
        module_path: ([]const u8)?,
        file: ([]const u8)?,
        line: u32?,
    ): Record {
        return Record {
            metadata: Metadata.init(lvl, tgt),
            body: body,
            module_path: module_path,
            file: file,
            line: line,
        };
    }

    /// Return the severity level of this record.
    pub fn level(): Level {
        return _.metadata.level;
    }

    /// Return the target string of this record.
    pub fn target(): []const u8 {
        return _.metadata.target;
    }

    /// Return the message body string.
    pub fn args(): []const u8 {
        return _.body;
    }

    /// Return the `Metadata` header of this record.
    pub fn getMetadata(): Metadata {
        return _.metadata;
    }

    /// Return the optional module path.
    pub fn modulePath(): ([]const u8)? {
        return _.module_path;
    }

    /// Return the optional source file name.
    pub fn fileName(): ([]const u8)? {
        return _.file;
    }

    /// Return the optional source line number.
    pub fn lineNumber(): u32? {
        return _.line;
    }

    /// Return a shallow clone of this record with its message body replaced
    /// by `new_body` (used when `FormatCallback.finish` forwards a formatted
    /// message to child outputs).
    pub fn withBody(new_body: []const u8): Record {
        return Record {
            metadata: _.metadata,
            body: new_body,
            module_path: _.module_path,
            file: _.file,
            line: _.line,
        };
    }
}

/// Error returned when attempting to set the global logger more than once.
pub error SetLoggerError {
    /// A global logger has already been initialized.
    LoggerAlreadySet,
}

/// Type-erased vtable for a global or custom logger backend (mirrors `dyn log::Log`).
pub struct LogVTable {
    ctx: *anyopaque,
    enabled_fn: *const fn (*anyopaque, Metadata) bool,
    log_fn: *const fn (*anyopaque, Record) void,
    flush_fn: *const fn (*anyopaque) void,

    pub fn enabled(meta: Metadata): bool {
        return _.enabled_fn(_.ctx, meta);
    }

    pub fn log(record: Record) {
        _.log_fn(_.ctx, record);
    }

    pub fn flush() {
        _.flush_fn(_.ctx);
    }
}

/// Process-wide global logger slot mirroring the `log` crate's global state.
///
/// Used by `Dispatch.apply()`. Tests can reset it via `resetGlobalLogger()`.
let global_logger_slot: LogVTable? = null;
let global_max_level: LevelFilter = .off;

/// Install a global logger and maximum level filter.
/// Returns `SetLoggerError.LoggerAlreadySet` if a global logger is already active.
pub fn setGlobalLogger(logger: LogVTable, max_lvl: LevelFilter): !void {
    if (global_logger_slot != null) {
        return SetLoggerError.LoggerAlreadySet;
    }
    global_logger_slot = logger;
    global_max_level = max_lvl;
}

/// Reset the global logger slot (useful in test suites to isolate tests).
pub fn resetGlobalLogger() {
    global_logger_slot = null;
    global_max_level = .off;
}

/// Return the currently configured global maximum `LevelFilter`.
pub fn maxLevel(): LevelFilter {
    return global_max_level;
}

/// Update the global maximum `LevelFilter`.
pub fn setMaxLevel(lvl: LevelFilter) {
    global_max_level = lvl;
}

/// Returns `true` if a global logger is currently installed.
pub fn hasGlobalLogger(): bool {
    return global_logger_slot != null;
}

/// Query whether the global logger accepts `meta`.
pub fn globalEnabled(meta: Metadata): bool {
    if (!global_max_level.allows(meta.level)) return false;
    if (logger := global_logger_slot) {
        return logger.enabled(meta);
    }
    return false;
}

/// Emit `record` to the currently installed global logger, if any.
pub fn logGlobal(record: Record) {
    if (!global_max_level.allows(record.level())) return;
    if (logger := global_logger_slot) {
        logger.log(record);
    }
}

/// Flush the currently installed global logger, if any.
pub fn flushGlobal() {
    if (logger := global_logger_slot) {
        logger.flush();
    }
}
