// Log levels, filter levels, error types, and static max-level helpers for slog.
const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

/// Official logging level names indexed by `FilterLevel.asUsize()`.
pub const LOG_LEVEL_NAMES: [7][]const u8 = [
    "OFF",
    "CRITICAL",
    "ERROR",
    "WARN",
    "INFO",
    "DEBUG",
    "TRACE",
];

/// Official 4-character short logging level names indexed by `FilterLevel.asUsize()`.
pub const LOG_LEVEL_SHORT_NAMES: [7][]const u8 = [
    "OFF ",
    "CRIT",
    "ERRO",
    "WARN",
    "INFO",
    "DEBG",
    "TRCE",
];

/// Official logging severity levels (ordered from most critical = 1 to most verbose = 6).
pub enum Level {
    critical,
    err,
    warning,
    info,
    debug,
    trace,

    /// Convert to numeric severity matching upstream `slog::Level::as_usize` (1..=6).
    pub fn asUsize(): usize {
        if (_ == Level.critical) { return 1; }
        if (_ == Level.err) { return 2; }
        if (_ == Level.warning) { return 3; }
        if (_ == Level.info) { return 4; }
        if (_ == Level.debug) { return 5; }
        return 6;
    }

    /// Convert numeric severity (1..=6) back to `Level`, or `null` if out of range.
    pub static fn fromUsize(u: usize): Level? {
        if (u == 1) { return Level.critical; }
        if (u == 2) { return Level.err; }
        if (u == 3) { return Level.warning; }
        if (u == 4) { return Level.info; }
        if (u == 5) { return Level.debug; }
        if (u == 6) { return Level.trace; }
        return null;
    }

    /// Full canonical string name (`"CRITICAL"`, `"ERROR"`, `"WARN"`, `"INFO"`, `"DEBUG"`, `"TRACE"`).
    pub fn asStr(): []const u8 {
        return LOG_LEVEL_NAMES[_.asUsize()];
    }

    /// 4-character short name (`"CRIT"`, `"ERRO"`, `"WARN"`, `"INFO"`, `"DEBG"`, `"TRCE"`).
    pub fn asShortStr(): []const u8 {
        return LOG_LEVEL_SHORT_NAMES[_.asUsize()];
    }

    /// Parse a level name (case-insensitive, supporting short, full, and numeric forms).
    pub static fn fromStr(s: []const u8): Level? {
        if (eqIgnoreCase(s, "critical") || eqIgnoreCase(s, "crit") || eqIgnoreCase(s, "c") || std.mem.eql(u8, s, "1")) {
            return Level.critical;
        }
        if (eqIgnoreCase(s, "error") || eqIgnoreCase(s, "erro") || eqIgnoreCase(s, "err") || eqIgnoreCase(s, "e") || std.mem.eql(u8, s, "2")) {
            return Level.err;
        }
        if (eqIgnoreCase(s, "warning") || eqIgnoreCase(s, "warn") || eqIgnoreCase(s, "w") || std.mem.eql(u8, s, "3")) {
            return Level.warning;
        }
        if (eqIgnoreCase(s, "info") || eqIgnoreCase(s, "i") || std.mem.eql(u8, s, "4")) {
            return Level.info;
        }
        if (eqIgnoreCase(s, "debug") || eqIgnoreCase(s, "debg") || eqIgnoreCase(s, "d") || std.mem.eql(u8, s, "5")) {
            return Level.debug;
        }
        if (eqIgnoreCase(s, "trace") || eqIgnoreCase(s, "trce") || eqIgnoreCase(s, "t") || std.mem.eql(u8, s, "6")) {
            return Level.trace;
        }
        return null;
    }

    /// Returns `true` if `self` is at least as critical (less or equal verbosity) as `other`.
    /// E.g., `Level.err.isAtLeast(Level.info) == true`.
    pub fn isAtLeast(other: Level): bool {
        return _.asUsize() <= other.asUsize();
    }

    /// Compare two levels by verbosity (`critical < err < warning < info < debug < trace`).
    pub fn cmp(other: Level): i8 {
        const a = _.asUsize();
        const b = other.asUsize();
        if (a < b) { return -1; }
        if (a > b) { return 1; }
        return 0;
    }

    /// Convert this `Level` into the corresponding `FilterLevel`.
    pub fn toFilterLevel(): FilterLevel {
        if (_ == Level.critical) { return FilterLevel.critical; }
        if (_ == Level.err) { return FilterLevel.err; }
        if (_ == Level.warning) { return FilterLevel.warning; }
        if (_ == Level.info) { return FilterLevel.info; }
        if (_ == Level.debug) { return FilterLevel.debug; }
        return FilterLevel.trace;
    }

    /// Next more verbose level (or `null` if already `trace`).
    pub fn nextMoreVerbose(): Level? {
        return Level.fromUsize(_.asUsize() + 1);
    }

    /// Next less verbose (more critical) level (or `null` if already `critical`).
    pub fn nextLessVerbose(): Level? {
        const u = _.asUsize();
        if (u <= 1) {
            return null;
        }
        return Level.fromUsize(u - 1);
    }
}

/// Official logging filter levels (includes `off` = 0 in addition to all `Level` variants).
pub enum FilterLevel {
    off,
    critical,
    err,
    warning,
    info,
    debug,
    trace,

    /// Convert to numeric filter level (0 = off, 1 = critical, ..., 6 = trace).
    pub fn asUsize(): usize {
        if (_ == FilterLevel.off) { return 0; }
        if (_ == FilterLevel.critical) { return 1; }
        if (_ == FilterLevel.err) { return 2; }
        if (_ == FilterLevel.warning) { return 3; }
        if (_ == FilterLevel.info) { return 4; }
        if (_ == FilterLevel.debug) { return 5; }
        return 6;
    }

    /// Convert numeric filter level (0..=6) to `FilterLevel`, or `null` if out of range.
    pub static fn fromUsize(u: usize): FilterLevel? {
        if (u == 0) { return FilterLevel.off; }
        if (u == 1) { return FilterLevel.critical; }
        if (u == 2) { return FilterLevel.err; }
        if (u == 3) { return FilterLevel.warning; }
        if (u == 4) { return FilterLevel.info; }
        if (u == 5) { return FilterLevel.debug; }
        if (u == 6) { return FilterLevel.trace; }
        return null;
    }

    /// Canonical string name (`"OFF"`, `"CRITICAL"`, ..., `"TRACE"`).
    pub fn asStr(): []const u8 {
        return LOG_LEVEL_NAMES[_.asUsize()];
    }

    /// Parse a filter level name (case-insensitive, including `"off"` / `"0"`).
    pub static fn fromStr(s: []const u8): FilterLevel? {
        if (eqIgnoreCase(s, "off") || std.mem.eql(u8, s, "0")) {
            return FilterLevel.off;
        }
        if (lv := Level.fromStr(s)) {
            return lv.toFilterLevel();
        }
        return null;
    }

    /// Returns `true` if a record with `level` passes this filter level.
    /// E.g. `FilterLevel.info.accepts(Level.warning) == true`,
    /// `FilterLevel.info.accepts(Level.debug) == false`,
    /// `FilterLevel.off.accepts(Level.critical) == false`.
    pub fn accepts(level: Level): bool {
        return level.asUsize() <= _.asUsize();
    }

    /// Returns `true` if `self` is at least as permissive as `other`.
    pub fn isAtLeast(other: FilterLevel): bool {
        return _.asUsize() >= other.asUsize();
    }

    /// Convert to `Level`, returning `null` if `off`.
    pub fn toLevel(): Level? {
        return Level.fromUsize(_.asUsize());
    }
}

/// Compile-time maximum log level (equivalent to `__slog_static_max_level()`).
pub fn staticMaxLevel(): FilterLevel {
    return FilterLevel.trace;
}

/// Core slog error set (mirrors `slog::Error`).
pub const SlogError = error {
    IoError,
    SerializationError,
    BufferFull,
    DrainFailed,
    DrainFused,
    MutexPoisoned,
    FlushUnsupported,
    FlushFailed,
    OutOfMemory,
};

/// Kind of flush failure mirroring `slog::FlushError`.
pub enum FlushErrorKind {
    unsupported,
    io_error,
    custom,
}

/// Structured flush error returned by `Drain.flush` (mirrors `slog::FlushError`).
pub struct FlushError {
    kind: FlushErrorKind,
    detail: []const u8,

    pub static fn unsupported(): FlushError {
        return FlushError {
            kind: FlushErrorKind.unsupported,
            detail: "drain does not support flushing",
        };
    }

    pub static fn ioError(msg: []const u8): FlushError {
        return FlushError {
            kind: FlushErrorKind.io_error,
            detail: msg,
        };
    }

    pub static fn custom(msg: []const u8): FlushError {
        return FlushError {
            kind: FlushErrorKind.custom,
            detail: msg,
        };
    }

    pub fn isUnsupported(): bool {
        return _.kind == FlushErrorKind.unsupported;
    }

    pub fn message(): []const u8 {
        return _.detail;
    }
}

/// Flush error aggregation for `Duplicate<D1, D2>` (mirrors `slog::DuplicateDrainFlushError`).
pub struct DuplicateDrainFlushError {
    first_err: FlushError?,
    second_err: FlushError?,

    pub static fn init(e1: FlushError?, e2: FlushError?): DuplicateDrainFlushError {
        return DuplicateDrainFlushError { first_err: e1, second_err: e2 };
    }

    pub fn hasError(): bool {
        return _.first_err != null || _.second_err != null;
    }

    pub fn bothFailed(): bool {
        return _.first_err != null && _.second_err != null;
    }
}

/// Mutex drain error classification (mirrors `slog::MutexDrainError`).
pub enum MutexDrainErrorKind {
    mutex_poisoned,
    inner_error,
}

pub struct MutexDrainError {
    kind: MutexDrainErrorKind,
    detail: []const u8,

    pub static fn poisoned(): MutexDrainError {
        return MutexDrainError {
            kind: MutexDrainErrorKind.mutex_poisoned,
            detail: "mutex drain poisoned",
        };
    }

    pub static fn inner(msg: []const u8): MutexDrainError {
        return MutexDrainError {
            kind: MutexDrainErrorKind.inner_error,
            detail: msg,
        };
    }

    pub fn isPoisoned(): bool {
        return _.kind == MutexDrainErrorKind.mutex_poisoned;
    }
}
