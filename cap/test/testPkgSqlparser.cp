// Integration tests for @cap/sqlparser — Apache DataFusion SQLParser native Rust C-ABI wrapper

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    parseSql,
    formatSql,
    validateSql,
} from "@cap/sqlparser";

test("1. @cap/sqlparser — version & AST JSON parsing across dialects", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "sqlparser-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const sql = "SELECT id, name FROM users WHERE active = true ORDER BY id DESC LIMIT 10";

    const ast_json = parseSql(alloc, sql, "postgres")?;
    defer alloc.free(ast_json);

    expect(std.mem.indexOf(u8, ast_json, "Query") != null).toBe(true);
    expect(std.mem.indexOf(u8, ast_json, "users") != null).toBe(true);
    expect(std.mem.indexOf(u8, ast_json, "active") != null).toBe(true);
});

test("2. @cap/sqlparser — formatSql & validateSql across dialects", () => {
    const alloc = std.heap.page_allocator;
    const raw_sql = "select a, b from t1 inner join t2 on t1.id = t2.id where a > 5";

    const formatted = formatSql(alloc, raw_sql, "generic")?;
    defer alloc.free(formatted);

    expect(std.mem.indexOf(u8, formatted, "SELECT a, b FROM t1") != null).toBe(true);
    expect(std.mem.indexOf(u8, formatted, "WHERE a > 5") != null).toBe(true);

    expect(validateSql("SELECT 1 + 1", "sqlite")).toBe(true);
    expect(validateSql("SELECT `col` FROM `tbl` LIMIT 5", "mysql")).toBe(true);
    expect(validateSql("SELECT * FROM ??? INVALID SQL !!!", "postgres")).toBe(false);
});
