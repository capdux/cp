// Source: crates.io/console_log@1.1.0 (https://github.com/iamcodemaker/console_log, MIT OR Apache-2.0) | Upstream LOC: 270 -> CP LOC: 226 (83.7%)
const std = @import("std");

pub enum LogLevel {
    err = 1,
    warn = 2,
    info = 3,
    debug = 4,
    trace = 5,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .err => "ERROR",
            .warn => "WARN",
            .info => "INFO",
            .debug => "DEBUG",
            .trace => "TRACE",
        };
    }

    pub fn priority(): u8 {
        return @intFromEnum(_);
    }
}

pub enum LevelFilter {
    off = 0,
    err = 1,
    warn = 2,
    info = 3,
    debug = 4,
    trace = 5,

    pub static fn fromLevel(level: LogLevel): LevelFilter {
        return switch (level) {
            .err => .err,
            .warn => .warn,
            .info => .info,
            .debug => .debug,
            .trace => .trace,
        };
    }

    pub fn allows(level: LogLevel): bool {
        return @intFromEnum(level) <= @intFromEnum(_);
    }
}

pub enum ConsoleMethod {
    console_error,
    console_warn,
    console_info,
    console_log,
    console_debug,

    pub static fn forLevel(level: LogLevel): ConsoleMethod {
        return switch (level) {
            .err => .console_error,
            .warn => .console_warn,
            .info => .console_info,
            .debug => .console_log,
            .trace => .console_debug,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .console_error => "console.error",
            .console_warn => "console.warn",
            .console_info => "console.info",
            .console_log => "console.log",
            .console_debug => "console.debug",
        };
    }
}

pub struct Style {
    pub trace: []const u8,
    pub debug: []const u8,
    pub info: []const u8,
    pub warn: []const u8,
    pub err: []const u8,
    pub fileLine: []const u8,
    pub text: []const u8,

    pub static fn default(): Style {
        return Style {
            trace: "color: white; padding: 0 3px; background: gray;",
            debug: "color: white; padding: 0 3px; background: blue;",
            info: "color: white; padding: 0 3px; background: green;",
            warn: "color: white; padding: 0 3px; background: orange;",
            err: "color: white; padding: 0 3px; background: darkred;",
            fileLine: "font-weight: bold; color: inherit",
            text: "background: inherit; color: inherit",
        };
    }

    pub fn forLevel(level: LogLevel): []const u8 {
        return switch (level) {
            .trace => _.trace,
            .debug => _.debug,
            .info => _.info,
            .warn => _.warn,
            .err => _.err,
        };
    }
}

pub struct LogMetadata {
    pub level: LogLevel,
    pub target: []const u8,
}

pub struct LogRecord {
    pub metadata: LogMetadata,
    pub message: []const u8,
    pub file: ([]const u8)? = null,
    pub line: u32? = null,

    pub fn level(): LogLevel {
        return _.metadata.level;
    }

    pub fn target(): []const u8 {
        return _.metadata.target;
    }
}

pub struct FormattedLog {
    pub method: ConsoleMethod,
    pub message: []u8,
    pub levelStyle: ([]const u8)? = null,
    pub fileLineStyle: ([]const u8)? = null,
    pub textStyle: ([]const u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.message); }
    }
}

pub fn formatPlain(allocator: std.mem.Allocator, record: *const LogRecord): !FormattedLog {
    const msg = try unsafe { allocator.dupe(u8, record.message) };
    return FormattedLog {
        method: ConsoleMethod.forLevel(record.level()),
        message: msg,
    };
}

pub fn formatStyled(allocator: std.mem.Allocator, record: *const LogRecord, style: *const Style): !FormattedLog {
    const fileStr = record.file orelse record.target();
    let lineBuf: [32]u8 = undefined;
    const lineStr = if (ln := record.line)
        std.fmt.bufPrint(&lineBuf, "{d}", .{ln}) catch "[Unknown]"
    else
        "[Unknown]";

    const msg = try std.fmt.allocPrint(
        allocator,
        "%c{s}%c {s}:{s} %c\n{s}",
        .{ record.level().asStr(), fileStr, lineStr, record.message },
    );
    return FormattedLog {
        method: ConsoleMethod.forLevel(record.level()),
        message: msg,
        levelStyle: style.forLevel(record.level()),
        fileLineStyle: style.fileLine,
        textStyle: style.text,
    };
}

pub struct WebConsoleLogger {
    pub allocator: std.mem.Allocator,
    pub maxLevel: LevelFilter,
    pub colorEnabled: bool,
    pub style: Style,
    pub initialized: bool,
    pub entries: std.ArrayList(FormattedLog),

    pub static fn init(allocator: std.mem.Allocator): WebConsoleLogger {
        return WebConsoleLogger.initWithLevel(allocator, .info, true);
    }

    pub static fn initWithLevel(allocator: std.mem.Allocator, level: LogLevel, colorEnabled: bool): WebConsoleLogger {
        return WebConsoleLogger {
            allocator: allocator,
            maxLevel: LevelFilter.fromLevel(level),
            colorEnabled: colorEnabled,
            style: Style.default(),
            initialized: true,
            entries: std.ArrayList(FormattedLog).empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            const u = @as(usize, @intCast(i));
            _.entries.items[u].deinit(_.allocator);
        }
        _.entries.deinit(_.allocator);
    }

    pub fn enabled(metadata: *const LogMetadata): bool {
        return _.maxLevel.allows(metadata.level);
    }

    pub fn logRecord(*_, record: *const LogRecord): !bool {
        if (!_.enabled(&record.metadata)) return false;
        const formatted = if (_.colorEnabled)
            try formatStyled(_.allocator, record, &_.style)
        else
            try formatPlain(_.allocator, record);
        try _.entries.append(_.allocator, formatted);
        return true;
    }

    pub fn flush(*_) {}

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn last(*_): (*const FormattedLog)? {
        if (_.entries.items.len == 0) return null;
        return &_.entries.items[_.entries.items.len - 1];
    }
}
