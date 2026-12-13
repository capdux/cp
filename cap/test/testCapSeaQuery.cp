// Integration tests for @cap/sea-query — native Rust dynamic SQL query builder

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Dialect,
    version,
    buildSelect,
    buildInsert,
    buildDelete,
} from "@cap/sea-query";

fn main() {
    test("1. @cap/sea-query — version check", () => {
        const ver = version();
        expect(std.mem.startsWith(u8, ver, "sea-query-")).toBe(true);
    });

    test("2. @cap/sea-query — SELECT across Postgres, MySQL, SQLite dialects", () => {
        const pg_sql = buildSelect(std.heap.page_allocator, .Postgres, "users", "id, name", "role", "admin", 10) catch unreachable;
        defer std.heap.page_allocator.free(pg_sql);
        expect(std.mem.indexOf(u8, pg_sql, "SELECT \"id\", \"name\" FROM \"users\"") != null).toBe(true);
        expect(std.mem.indexOf(u8, pg_sql, "LIMIT 10") != null).toBe(true);

        const my_sql = buildSelect(std.heap.page_allocator, .MySql, "users", "id, name", "role", "admin", 5) catch unreachable;
        defer std.heap.page_allocator.free(my_sql);
        expect(std.mem.indexOf(u8, my_sql, "SELECT `id`, `name` FROM `users`") != null).toBe(true);
        expect(std.mem.indexOf(u8, my_sql, "LIMIT 5") != null).toBe(true);

        const sq_sql = buildSelect(std.heap.page_allocator, .Sqlite, "users", "*", "", "", 0) catch unreachable;
        defer std.heap.page_allocator.free(sq_sql);
        expect(std.mem.indexOf(u8, sq_sql, "SELECT * FROM \"users\"") != null).toBe(true);
    });

    test("3. @cap/sea-query — INSERT & DELETE builders", () => {
        const ins = buildInsert(std.heap.page_allocator, .Postgres, "items", "name, kind", "widget, tool") catch unreachable;
        defer std.heap.page_allocator.free(ins);
        expect(std.mem.indexOf(u8, ins, "INSERT INTO \"items\"") != null).toBe(true);
        expect(std.mem.indexOf(u8, ins, "'widget'") != null).toBe(true);

        const del = buildDelete(std.heap.page_allocator, .MySql, "items", "name", "widget") catch unreachable;
        defer std.heap.page_allocator.free(del);
        expect(std.mem.indexOf(u8, del, "DELETE FROM `items`") != null).toBe(true);
        expect(std.mem.indexOf(u8, del, "`name` = 'widget'") != null).toBe(true);
    });
}
