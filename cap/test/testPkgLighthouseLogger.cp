import {
    LighthouseLogger,
    EventKind,
    greenify,
    redify,
    GREEN,
    RED,
    RESET,
    TICK,
    CROSS,
} from "../../packages/lighthouse-logger/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    const g = try greenify(alloc, "ok");
    defer alloc.free(g);
    try std.testing.expect(std.mem.startsWith(u8, g, GREEN));
    try std.testing.expect(std.mem.endsWith(u8, g, RESET));

    const r = try redify(alloc, "fail");
    defer alloc.free(r);
    try std.testing.expect(std.mem.startsWith(u8, r, RED));
    try std.testing.expect(TICK.len > 0 && CROSS.len > 0);

    let logger = LighthouseLogger.init();
    defer logger.deinit(alloc);

    // Default info level suppresses verbose
    try std.testing.expect(!logger.isVerbose());
    try logger.verbose(alloc, "trace", "hidden");
    try std.testing.expectEqual(@as(usize, 0), logger.records.items.len);

    // Warning emits event and yellow color (3)
    try logger.warn(alloc, "Gatherer", "slow network");
    try std.testing.expectEqual(@as(usize, 1), logger.records.items.len);
    try std.testing.expectEqual(@as(u8, 3), logger.records.items[0].color);
    try std.testing.expectEqual(EventKind.Warning, logger.events.items[0].kind);

    // Protocol formatting omits IO.read payload
    try logger.formatProtocol(alloc, "method =>", "IO.read", "{\"handle\":\"1\"}", "log");
    try std.testing.expectEqualStrings("IO.read ", logger.records.items[1].message);

    // Verbose + time/timeEnd
    logger.setLevel("verbose");
    try std.testing.expect(logger.isVerbose());
    try logger.time(alloc, "lh:audit", "Running audit");
    try logger.timeEnd(alloc, "lh:audit", "Done audit");
    try std.testing.expectEqual(@as(usize, 1), logger.getTimeEntries().len);
    try std.testing.expect(logger.getTimeEntries()[0].finished);
    logger.clearTimeEntries(alloc);
    try std.testing.expectEqual(@as(usize, 0), logger.getTimeEntries().len);
}
