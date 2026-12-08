import {
    TransportStream,
    TransportOptions,
    LegacyTransport,
    LegacyTransportStream,
    LevelMap,
    LoggerParent,
    LogInfo,
    WriteChunk
} from "winston-transport";
const std = @import("std");

let gLoggedCount: usize = 0;
let gLegacyCount: usize = 0;
let gClosed: bool = false;

fn onLog(info: *const LogInfo, ctx: (*anyopaque)?) {
    * = info;
    * = ctx;
    gLoggedCount += 1;
}

fn onLegacyLog(level: []const u8, msg: []const u8, info: *const LogInfo, ctx: (*anyopaque)?) {
    * = level;
    * = msg;
    * = info;
    * = ctx;
    gLegacyCount += 1;
}

fn onClose(ctx: (*anyopaque)?) {
    * = ctx;
    gClosed = true;
}

fn main(): !void {
    const allocator = std.heap.page_allocator;
    gLoggedCount = 0;
    gLegacyCount = 0;
    gClosed = false;

    let levels = try LevelMap.npmDefaults(allocator);
    defer levels.deinit();
    const parent = LoggerParent { level: "info", levels: &levels };

    let tr = TransportStream.init(TransportOptions {
        level: "warn",
        handleExceptions: false,
        logFn: onLog,
        closeFn: onClose,
    });
    tr.onPipe(&parent);

    // warn (1) <= warn (1) -> logged
    if (!tr.write(LogInfo { level: "warn", message: "disk low" })) return error.ExpectedWarnLogged;
    // error (0) <= warn (1) -> logged
    if (!tr.write(LogInfo { level: "error", message: "boom" })) return error.ExpectedErrorLogged;
    // info (2) > warn (1) -> filtered out
    if (tr.write(LogInfo { level: "info", message: "ignored" })) return error.ExpectedInfoFiltered;
    // exception when handleExceptions=false -> filtered out
    if (tr.write(LogInfo { level: "error", message: "uncaught", exception: true })) return error.ExpectedExcFiltered;
    if (gLoggedCount != 2) return error.ExpectedTwoLogs;

    let chunks = try allocator.alloc(WriteChunk, 2);
    defer allocator.free(chunks);
    chunks[0] = WriteChunk { chunk: LogInfo { level: "error", message: "e1" } };
    chunks[1] = WriteChunk { chunk: LogInfo { level: "debug", message: "d1" } };
    const batchWritten = try tr.writev(allocator, chunks);
    if (batchWritten != 1 || gLoggedCount != 3) return error.ExpectedBatchOne;

    tr.onUnpipe(&parent);
    if (!gClosed || tr.parent != null) return error.ExpectedClosedOnUnpipe;

    let legacyInner = LegacyTransport { name: "old-console", level: "info", logFn: onLegacyLog };
    let legacy = LegacyTransportStream.init(TransportOptions {}, &legacyInner);
    legacy.onPipe(&parent);
    if (!legacy.write(LogInfo { level: "info", message: "hello legacy" })) return error.ExpectedLegacyWrite;
    if (gLegacyCount != 1) return error.ExpectedLegacyCount;
    legacy.close();
    if (legacyInner.errorAttached) return error.ExpectedDetached;
}
