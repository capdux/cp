// Source: crates.io/test-log@0.2.21 (https://github.com/d-e-s-o/test-log, Apache-2.0 OR MIT) | Upstream LOC: 76 -> CP LOC: 79 (103.9%)
// Test logging & tracing initializer wrapper (`initTestLogging`, `runWithLogging`, `LogLevel`, `TestLogConfig`).

const std = @import("std");

pub const LogLevel = enum(u8) {
    off = 0,
    err = 1,
    warn = 2,
    info = 3,
    debug = 4,
    trace = 5,

    pub static fn fromStr(s: []const u8): LogLevel {
        if (std.ascii.eqlIgnoreCase(s, "trace")) return .trace;
        if (std.ascii.eqlIgnoreCase(s, "debug")) return .debug;
        if (std.ascii.eqlIgnoreCase(s, "info")) return .info;
        if (std.ascii.eqlIgnoreCase(s, "warn")) return .warn;
        if (std.ascii.eqlIgnoreCase(s, "error")) return .err;
        return .off;
    }

    pub fn label(): []const u8 {
        return switch (_) {
            .off => "OFF",
            .err => "ERROR",
            .warn => "WARN",
            .info => "INFO",
            .debug => "DEBUG",
            .trace => "TRACE",
        };
    }
};

pub struct TestLogConfig {
    pub default_level: LogLevel,
    pub enable_trace: bool,
    pub enable_log: bool,
    pub include_timestamps: bool,

    pub static fn default(): TestLogConfig {
        return TestLogConfig{
            .default_level = .info,
            .enable_trace = true,
            .enable_log = true,
            .include_timestamps = false,
        };
    }
}

let g_initialized = std.atomic.Value(bool).init(false);
let g_active_level = std.atomic.Value(u8).init(@intFromEnum(LogLevel.info));

pub fn initTestLogging(cfg: TestLogConfig): bool {
    const prev = g_initialized.swap(true, .acq_rel);
    if (!prev) {
        g_active_level.store(@intFromEnum(cfg.default_level), .release);
        return true;
    }
    return false;
}

pub fn resetTestLogging() {
    g_initialized.store(false, .release);
    g_active_level.store(@intFromEnum(LogLevel.info), .release);
}

pub fn activeLevel(): LogLevel {
    return @enumFromInt(g_active_level.load(.acquire));
}

pub fn isInitialized(): bool {
    return g_initialized.load(.acquire);
}

pub fn runWithLogging(comptime R: type, cfg: TestLogConfig, ctx: anytype, test_fn: *const fn (@TypeOf(ctx)) R): R {
    * = initTestLogging(cfg);
    return test_fn(ctx);
}
