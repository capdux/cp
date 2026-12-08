import {
    WebConsoleLogger,
    LogLevel,
    LogMetadata,
    LogRecord,
    ConsoleMethod,
    Style
} from "console-log";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;
    let logger = WebConsoleLogger.initWithLevel(allocator, .info, true);
    defer logger.deinit();

    const recInfo = LogRecord {
        metadata: LogMetadata { level: .info, target: "app::main" },
        message: "It works!",
        file: "src/main.cp",
        line: 42,
    };
    if (!(try logger.logRecord(&recInfo))) return error.ExpectedInfoLogged;

    const recDebug = LogRecord {
        metadata: LogMetadata { level: .debug, target: "app::main" },
        message: "filtered out",
    };
    if (try logger.logRecord(&recDebug)) return error.ExpectedDebugFiltered;

    if (logger.count() != 1) return error.ExpectedOneEntry;
    const last = logger.last() orelse return error.MissingLast;
    if (last.method != .console_info) return error.ExpectedConsoleInfo;
    if (std.mem.indexOf(u8, last.message, "%cINFO%c src/main.cp:42") == null) return error.BadStyledFormat;
    const sty = last.levelStyle orelse return error.MissingLevelStyle;
    if (std.mem.indexOf(u8, sty, "background: green;") == null) return error.BadGreenStyle;

    // Verify trace -> console.debug mapping
    if (ConsoleMethod.forLevel(.trace) != .console_debug) return error.BadTraceMap;
    if (ConsoleMethod.forLevel(.debug) != .console_log) return error.BadDebugMap;
    if (ConsoleMethod.forLevel(.err) != .console_error) return error.BadErrMap;
}
