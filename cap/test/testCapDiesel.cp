// End-to-end native cdylib test for @cap/diesel (crates.io/diesel@2.4.1)
const std = @import("std");
import { SqliteConnection, debugKvSelectSql, version } from "@cap/diesel";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;
    try std.testing.expect(std.mem.startsWith(u8, version(), "diesel 2.4"));

    // 1. Verify Diesel typed DSL query SQL generation via debug_query::<Sqlite, _>
    const dbg_sql = try debugKvSelectSql(allocator, "greeting");
    defer allocator.free(dbg_sql);
    try std.testing.expect(std.mem.indexOf(u8, dbg_sql, "SELECT") != null);
    try std.testing.expect(std.mem.indexOf(u8, dbg_sql, "cp_kv") != null);

    // 2. Open in-memory SQLite connection via Diesel ORM
    let conn = try SqliteConnection.openMemory();
    defer conn.close();

    // 3. Test Diesel typed ORM table (replace_into + filter + select)
    try conn.initKv();
    try conn.putKv("lang", "CP");
    try conn.putKv("orm", "Diesel");
    const v1 = try conn.getKv(allocator, "lang");
    defer allocator.free(v1);
    try std.testing.expectEqualStrings("CP", v1);

    // 4. Test raw DDL + sql_query scalar projections
    try conn.exec("CREATE TABLE items (id INTEGER PRIMARY KEY, price INTEGER); INSERT INTO items VALUES (1, 100), (2, 250);");
    const total = try conn.queryScalarI64("SELECT SUM(price) AS val FROM items");
    try std.testing.expectEqual(350 as i64, total);

    const upper = try conn.queryScalarText(allocator, "SELECT UPPER(v) AS val FROM cp_kv WHERE k = 'orm'");
    defer allocator.free(upper);
    try std.testing.expectEqualStrings("DIESEL", upper);

    std.debug.print("testCapDiesel: PASS\n", .{});
}
