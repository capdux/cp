// End-to-end native cdylib test for @cap/datafusion (crates.io/datafusion@56.0.0)
const std = @import("std");
import { SessionContext, version } from "@cap/datafusion";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;
    try std.testing.expect(std.mem.startsWith(u8, version(), "datafusion 56"));

    let session = try SessionContext.init();
    defer session.deinit();

    // 1. Verify DataFusion logical SQL query planning
    const plan = try session.explain(allocator, "SELECT x, x * 2 AS doubled FROM (VALUES (10), (20), (30)) AS t(x) WHERE x > 10");
    defer allocator.free(plan);
    try std.testing.expect(std.mem.indexOf(u8, plan, "Projection") != null);
    try std.testing.expect(std.mem.indexOf(u8, plan, "Filter") != null);

    // 2. Verify DataFusion Arrow SQL execution (scalar aggregate)
    const total = try session.sqlScalarI64("SELECT SUM(x) FROM (VALUES (10), (20), (30)) AS t(x)");
    try std.testing.expectEqual(60 as i64, total);

    // 3. Verify Arrow pretty-formatted SQL query output
    const table = try session.sqlPretty(allocator, "SELECT UPPER('datafusion') AS engine, 6 * 7 AS answer");
    defer allocator.free(table);
    try std.testing.expect(std.mem.indexOf(u8, table, "DATAFUSION") != null);
    try std.testing.expect(std.mem.indexOf(u8, table, "42") != null);

    std.debug.print("testCapDatafusion: PASS\n", .{});
}
