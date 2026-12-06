// cap/test/testPkgSqlformat.cp — Tests for sqlformat package
import { test, expect } from "cap:test";
import {
    Dialect,
    Indent,
    NamedParam,
    QueryParams,
    FormatOptions,
    format,
    formatDefault,
    checkFmtOff,
} from "sqlformat";

const std = @import("std");

test("sqlformat: basic SELECT/FROM/WHERE formatting and uppercase keywords", () => {
    const alloc = std.testing.allocator;
    let opts = FormatOptions.default();
    * = opts.withUppercase(true);

    const out = try format(alloc, "select a, b from users where id = 1 and active = true;", QueryParams.none(), opts);
    defer alloc.free(out);

    const expected = "SELECT\n  a,\n  b\nFROM\n  users\nWHERE\n  id = 1\n  AND active = TRUE;";
    expect(std.mem.eql(u8, out, expected)).toBe(true);
});

test("sqlformat: indexed and named placeholder substitution", () => {
    const alloc = std.testing.allocator;
    const opts = FormatOptions.default();

    const idx_vals: [2][]const u8 = ["'alice'", "42"];
    const out_idx = try format(alloc, "SELECT * FROM users WHERE name = ? AND age = ?", QueryParams.indexed(idx_vals[0..2]), opts);
    defer alloc.free(out_idx);
    expect(std.mem.indexOf(u8, out_idx, "'alice'") != null).toBe(true);
    expect(std.mem.indexOf(u8, out_idx, "42") != null).toBe(true);

    const named_vals: [2]NamedParam = [
        NamedParam.new("user", "'bob'"),
        NamedParam.new("role", "'admin'"),
    ];
    const out_named = try format(alloc, "SELECT * FROM users WHERE name = :user AND role = @role", QueryParams.named(named_vals[0..2]), opts);
    defer alloc.free(out_named);
    expect(std.mem.indexOf(u8, out_named, "'bob'") != null).toBe(true);
    expect(std.mem.indexOf(u8, out_named, "'admin'") != null).toBe(true);
});

test("sqlformat: PostgreSQL dialect, inline mode, and fmt:off/on directives", () => {
    const alloc = std.testing.allocator;

    expect(checkFmtOff("-- fmt: off").? == true).toBe(true);
    expect(checkFmtOff("-- fmt: on").? == false).toBe(true);
    expect(checkFmtOff("-- regular comment") == null).toBe(true);

    let pg_opts = FormatOptions.default();
    * = pg_opts.withDialect(Dialect.PostgreSql);
    * = pg_opts.withInline(true);
    const pg_out = try format(alloc, "SELECT arr[1]::text FROM tbl", QueryParams.none(), pg_opts);
    defer alloc.free(pg_out);
    expect(std.mem.indexOf(u8, pg_out, "\n") == null).toBe(true);
    expect(std.mem.indexOf(u8, pg_out, "::text") != null).toBe(true);

    const simple = try formatDefault(alloc, "SELECT 1");
    defer alloc.free(simple);
    expect(std.mem.eql(u8, simple, "SELECT\n  1")).toBe(true);
});
