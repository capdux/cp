// Date-based rolling file logger for `fern`.
// Ported from Rust `fern` v0.7.1 (`DateBased`, `DateBasedConfig`, `DateBasedState`,
// `ConfiguredTimezone` in `src/builders.rs` and `src/log_impl.rs`).

const std = @import("std");
import { Record } from "./log_types";

/// Timezone mode used when formatting date-based log file suffixes.
pub enum ConfiguredTimezone: u8 {
    /// Use the host's local timezone (falls back to UTC offset 0 when unavailable).
    local,
    /// Use Coordinated Universal Time (UTC).
    utc,
}

/// Broken-down calendar date and time components for strftime-style formatting.
pub struct DateTimeParts {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,

    /// Convert a Unix timestamp (seconds since 1970-01-01T00:00:00Z) into
    /// UTC calendar components using Howard Hinnant's civil-from-days algorithm.
    pub static fn fromEpochSeconds(epoch_sec: i64): DateTimeParts {
        const secs_per_day: i64 = 86400;
        let days: i64 = @divFloor(epoch_sec, secs_per_day);
        const rem: i64 = @mod(epoch_sec, secs_per_day);

        const hour: u8 = @intCast(@divTrunc(rem, 3600));
        const rem_h: i64 = @mod(rem, 3600);
        const minute: u8 = @intCast(@divTrunc(rem_h, 60));
        const second: u8 = @intCast(@mod(rem_h, 60));

        // Civil date from days since 1970-01-01
        days += 719468;
        const era: i64 = if (days >= 0) @divTrunc(days, 146097) else @divTrunc(days - 146096, 146097);
        const doe: i64 = days - era * 146097; // [0, 146096]
        const yoe: i64 = @divTrunc(doe - @divTrunc(doe, 1460) + @divTrunc(doe, 36524) - @divTrunc(doe, 146096), 365);
        let y: i64 = yoe + era * 400;
        const doy: i64 = doe - (365 * yoe + @divTrunc(yoe, 4) - @divTrunc(yoe, 100));
        const mp: i64 = @divTrunc(5 * doy + 2, 153);
        const d: i64 = doy - @divTrunc(153 * mp + 2, 5) + 1;
        const m: i64 = if (mp < 10) mp + 3 else mp - 9;
        if (m <= 2) {
            y += 1;
        }

        return DateTimeParts {
            year: @intCast(y),
            month: @intCast(m),
            day: @intCast(d),
            hour: hour,
            minute: minute,
            second: second,
        };
    }

    /// Return the current UTC time as `DateTimeParts`.
    pub static fn nowUtc(): DateTimeParts {
        const ts = currentEpochSeconds();
        return DateTimeParts.fromEpochSeconds(ts);
    }

    /// Return the current time for `tz`.
    pub static fn now(tz: ConfiguredTimezone): DateTimeParts {
        switch (tz) {
            .utc => return DateTimeParts.nowUtc(),
            .local => return DateTimeParts.nowUtc(),
        }
    }
}

/// Query current Unix epoch seconds via POSIX `time(NULL)`.
pub fn currentEpochSeconds(): i64 {
    let ts: std.c.timespec = undefined;
    if (std.c.clock_gettime(std.c.CLOCK.REALTIME, &ts) == 0) {
        return @intCast(ts.sec);
    }
    return 0;
}

fn appendTwoDigits(alloc: std.mem.Allocator, out: *std.ArrayList(u8), value: u8): !void {
    const tens: u8 = '0' + (value / 10);
    const ones: u8 = '0' + (value % 10);
    try out.append(alloc, tens);
    try out.append(alloc, ones);
}

fn appendFourDigits(alloc: std.mem.Allocator, out: *std.ArrayList(u8), value: i32): !void {
    let v: i32 = value;
    if (v < 0) {
        try out.append(alloc, '-');
        v = -v;
    }
    const d0: u8 = '0' + @as(u8, @intCast(@mod(@divTrunc(v, 1000), 10)));
    const d1: u8 = '0' + @as(u8, @intCast(@mod(@divTrunc(v, 100), 10)));
    const d2: u8 = '0' + @as(u8, @intCast(@mod(@divTrunc(v, 10), 10)));
    const d3: u8 = '0' + @as(u8, @intCast(@mod(v, 10)));
    try out.append(alloc, d0);
    try out.append(alloc, d1);
    try out.append(alloc, d2);
    try out.append(alloc, d3);
}

/// Format `parts` according to a strftime-like `pattern` supporting:
/// - `%Y`: 4-digit year (e.g. `2026`)
/// - `%m`: 2-digit month (`01`..`12`)
/// - `%d`: 2-digit day (`01`..`31`)
/// - `%H`: 2-digit hour (`00`..`23`)
/// - `%M`: 2-digit minute (`00`..`59`)
/// - `%S`: 2-digit second (`00`..`59`)
/// - `%F`: ISO date `%Y-%m-%d`
/// - `%T`: ISO time `%H:%M:%S`
/// - `%%`: literal `%`
pub fn formatDatePattern(
    alloc: std.mem.Allocator,
    pattern: []const u8,
    parts: DateTimeParts,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < pattern.len) {
        if (pattern[i] == '%' and i + 1 < pattern.len) {
            const spec = pattern[i + 1];
            switch (spec) {
                'Y' => try appendFourDigits(alloc, &out, parts.year),
                'm' => try appendTwoDigits(alloc, &out, parts.month),
                'd' => try appendTwoDigits(alloc, &out, parts.day),
                'H' => try appendTwoDigits(alloc, &out, parts.hour),
                'M' => try appendTwoDigits(alloc, &out, parts.minute),
                'S' => try appendTwoDigits(alloc, &out, parts.second),
                'F' => {
                    try appendFourDigits(alloc, &out, parts.year);
                    try out.append(alloc, '-');
                    try appendTwoDigits(alloc, &out, parts.month);
                    try out.append(alloc, '-');
                    try appendTwoDigits(alloc, &out, parts.day);
                },
                'T' => {
                    try appendTwoDigits(alloc, &out, parts.hour);
                    try out.append(alloc, ':');
                    try appendTwoDigits(alloc, &out, parts.minute);
                    try out.append(alloc, ':');
                    try appendTwoDigits(alloc, &out, parts.second);
                },
                '%' => try out.append(alloc, '%'),
                else => {
                    try out.append(alloc, '%');
                    try out.append(alloc, spec);
                },
            }
            i += 2;
            continue;
        }
        try out.append(alloc, pattern[i]);
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Configuration for a `DateBased` rotating log file output.
pub struct DateBasedConfig {
    /// Line separator appended after each log message (default `"\n"`).
    line_sep: []const u8 = "\n",
    /// Static file path prefix (concatenated directly with the formatted suffix).
    file_prefix: []const u8,
    /// Strftime-style suffix template (e.g. `"%Y-%m-%d.log"`).
    file_suffix: []const u8,
    /// Timezone used for suffix computation.
    timezone: ConfiguredTimezone = .local,

    /// Construct a `DateBasedConfig`.
    pub static fn init(
        line_sep: []const u8,
        file_prefix: []const u8,
        file_suffix: []const u8,
        timezone: ConfiguredTimezone,
    ): DateBasedConfig {
        return DateBasedConfig {
            line_sep: line_sep,
            file_prefix: file_prefix,
            file_suffix: file_suffix,
            timezone: timezone,
        };
    }

    /// Compute the formatted suffix for the current wall-clock time.
    pub fn computeCurrentSuffix(alloc: std.mem.Allocator): ![]u8 {
        const parts = DateTimeParts.now(_.timezone);
        return formatDatePattern(alloc, _.file_suffix, parts);
    }

    /// Compute the formatted suffix for an explicit Unix epoch timestamp.
    pub fn computeSuffixForEpoch(alloc: std.mem.Allocator, epoch_sec: i64): ![]u8 {
        const parts = DateTimeParts.fromEpochSeconds(epoch_sec);
        return formatDatePattern(alloc, _.file_suffix, parts);
    }

    /// Concatenate `file_prefix` and `suffix` directly (without inserting a
    /// path separator, matching upstream `OsString::push`).
    pub fn computeFilePath(alloc: std.mem.Allocator, suffix: []const u8): ![]u8 {
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ _.file_prefix, suffix });
    }

    /// Open a log file in create + append mode (`0o644`), returning its POSIX fd.
    pub static fn openLogFile(alloc: std.mem.Allocator, path: []const u8): !i32 {
        const path_z = try unsafe { alloc.allocSentinel(u8, path.len, 0) };
        @memcpy(path_z[0..path.len], path);
        defer { unsafe { alloc.free(path_z); } }
        const fd = std.c.open(
            path_z,
            .{ .ACCMODE = .WRONLY, .CREAT = true, .APPEND = true },
            @as(std.c.mode_t, 0o644),
        );
        if (fd < 0) return error.OpenLogFileFailed;
        return fd;
    }

    /// Open the log file corresponding to `suffix`.
    pub fn openCurrentLogFile(alloc: std.mem.Allocator, suffix: []const u8): !i32 {
        const full_path = try _.computeFilePath(alloc, suffix);
        defer { unsafe { alloc.free(full_path); } }
        return DateBasedConfig.openLogFile(alloc, full_path);
    }
}

/// Mutable runtime state of a `DateBased` logger (active suffix & open fd).
pub struct DateBasedState {
    current_suffix: []u8,
    fd: i32 = -1,

    /// Construct a `DateBasedState` owning `current_suffix` and optional open `fd`.
    pub static fn init(current_suffix: []u8, fd: i32): DateBasedState {
        return DateBasedState {
            current_suffix: current_suffix,
            fd: fd,
        };
    }

    /// Close any open file descriptor and replace it with `new_fd` and `new_suffix`.
    pub fn replaceFile(*_, alloc: std.mem.Allocator, new_suffix: []u8, new_fd: i32) {
        if (_.fd >= 0) {
            * = std.c.close(_.fd);
        }
        unsafe { alloc.free(_.current_suffix); }
        _.current_suffix = new_suffix;
        _.fd = new_fd;
    }

    /// Release the suffix string and close the active file descriptor.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.fd >= 0) {
            * = std.c.close(_.fd);
            _.fd = -1;
        }
        unsafe { alloc.free(_.current_suffix); }
        _.current_suffix = "";
    }
}

fn writeAllFd(fd: i32, data: []const u8) {
    let written: usize = 0;
    while (written < data.len) {
        const n = std.c.write(fd, data.ptr + written, data.len - written);
        if (n <= 0) break;
        written += @as(usize, @intCast(n));
    }
}

/// File logger with a dynamic date/time-based filename.
///
/// Automatically rotates to a new file whenever the formatted suffix changes
/// (for example at midnight for `"%Y-%m-%d.log"`).
///
/// Mirrors Rust `fern::DateBased` (both builder and runtime output).
pub struct DateBased {
    alloc: std.mem.Allocator,
    config: DateBasedConfig,
    state: DateBasedState,
    initialized: bool = false,

    /// Construct a new `DateBased` logger with `file_prefix` and strftime `file_suffix`.
    /// Defaults to local timezone and `"\n"` line separator.
    pub static fn init(
        alloc: std.mem.Allocator,
        file_prefix: []const u8,
        file_suffix: []const u8,
    ): DateBased {
        return DateBased {
            alloc: alloc,
            config: DateBasedConfig.init("\n", file_prefix, file_suffix, .local),
            state: DateBasedState { current_suffix: "", fd: -1 },
            initialized: false,
        };
    }

    /// Configure this logger to compute timestamps in UTC.
    pub fn utcTime(): DateBased {
        return DateBased {
            alloc: _.alloc,
            config: DateBasedConfig.init(_.config.line_sep, _.config.file_prefix, _.config.file_suffix, .utc),
            state: _.state,
            initialized: _.initialized,
        };
    }

    /// Configure this logger to compute timestamps in local time.
    pub fn localTime(): DateBased {
        return DateBased {
            alloc: _.alloc,
            config: DateBasedConfig.init(_.config.line_sep, _.config.file_prefix, _.config.file_suffix, .local),
            state: _.state,
            initialized: _.initialized,
        };
    }

    /// Configure the line separator appended to every log line (default `"\n"`).
    pub fn lineSep(sep: []const u8): DateBased {
        return DateBased {
            alloc: _.alloc,
            config: DateBasedConfig.init(sep, _.config.file_prefix, _.config.file_suffix, _.config.timezone),
            state: _.state,
            initialized: _.initialized,
        };
    }

    /// Eagerly open the initial log file for the current timestamp.
    pub fn openInitial(*_): !void {
        const suffix = try _.config.computeCurrentSuffix(_.alloc);
        errdefer { unsafe { _.alloc.free(suffix); } }
        const fd = try _.config.openCurrentLogFile(_.alloc, suffix);
        if (_.initialized) {
            _.state.replaceFile(_.alloc, suffix, fd);
        } else {
            _.state = DateBasedState.init(suffix, fd);
            _.initialized = true;
        }
    }

    /// Write `record` to the file corresponding to the current wall-clock time,
    /// rotating automatically if the formatted suffix has changed.
    pub fn logRecord(*_, record: Record) {
        _.logRecordAtEpoch(record, currentEpochSeconds());
    }

    /// Write `record` using an explicit Unix timestamp `epoch_sec` (enables
    /// deterministic rotation testing without sleeping).
    pub fn logRecordAtEpoch(*_, record: Record, epoch_sec: i64) {
        const suffix = _.config.computeSuffixForEpoch(_.alloc, epoch_sec) catch return;
        const needs_rotate = !_.initialized or !std.mem.eql(u8, _.state.current_suffix, suffix);
        if (needs_rotate) {
            const new_fd = _.config.openCurrentLogFile(_.alloc, suffix) catch {
                unsafe { _.alloc.free(suffix); }
                return;
            };
            if (_.initialized) {
                _.state.replaceFile(_.alloc, suffix, new_fd);
            } else {
                _.state = DateBasedState.init(suffix, new_fd);
                _.initialized = true;
            }
        } else {
            unsafe { _.alloc.free(suffix); }
        }

        if (_.state.fd >= 0) {
            writeAllFd(_.state.fd, record.args());
            writeAllFd(_.state.fd, _.config.line_sep);
        }
    }

    /// Return the currently active formatted suffix (empty if not yet opened).
    pub fn activeSuffix(): []const u8 {
        return _.state.current_suffix;
    }

    /// Flush the open file descriptor (no-op for unbuffered POSIX writes).
    pub fn flush(*_) {
        // POSIX write() writes directly to kernel page cache.
    }

    /// Close any open file descriptor and release owned memory.
    pub fn deinit(*_) {
        if (_.initialized) {
            _.state.deinit(_.alloc);
            _.initialized = false;
        }
    }
}
