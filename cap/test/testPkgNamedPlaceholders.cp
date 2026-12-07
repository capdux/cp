// Tests for named-placeholders (npm/named-placeholders@1.1.6)
const std = @import("std");
import { test, expect } from "cap:test";
import { Compiler, CompilerConfig, Param, parse, toNumbered } from "named-placeholders";

test("named-placeholders: compile named, positional, quotes, and double-colon", () => {
    const alloc = std.testing.allocator;
    let compiler = Compiler.init(alloc, CompilerConfig {});
    defer compiler.deinit();

    const params: [4]Param = [
        Param { key: "name", value: "alice" },
        Param { key: "age", value: "30" },
        Param { key: "tbl", value: "users" },
        Param { key: "0", value: "pos0" },
    ];

    let r1 = try compiler.compile(alloc, "SELECT * FROM users WHERE name = :name AND age > :age", &params);
    defer r1.deinit(alloc);
    expect(std.mem.eql(u8, r1.sql, "SELECT * FROM users WHERE name = ? AND age > ?")).toBe(true);
    expect(r1.values.len).toBe(2);
    expect(std.mem.eql(u8, r1.values[0], "alice")).toBe(true);
    expect(std.mem.eql(u8, r1.values[1], "30")).toBe(true);

    // Cache hit returns identical result
    let r1_cached = try compiler.compile(alloc, "SELECT * FROM users WHERE name = :name AND age > :age", &params);
    defer r1_cached.deinit(alloc);
    expect(std.mem.eql(u8, r1_cached.sql, r1.sql)).toBe(true);
    expect(r1_cached.values.len).toBe(2);

    // Quoted placeholders are ignored
    let r2 = try compiler.compile(alloc, "SELECT ':name', \"it''s :age\" WHERE name = :name", &params);
    defer r2.deinit(alloc);
    expect(std.mem.eql(u8, r2.sql, "SELECT ':name', \"it''s :age\" WHERE name = ?")).toBe(true);
    expect(r2.values.len).toBe(1);
    expect(std.mem.eql(u8, r2.values[0], "alice")).toBe(true);

    // Double-colon identifier placeholder ::tbl -> ??
    let r3 = try compiler.compile(alloc, "SELECT * FROM ::tbl WHERE id = ?", &params);
    defer r3.deinit(alloc);
    expect(std.mem.eql(u8, r3.sql, "SELECT * FROM ?? WHERE id = ?")).toBe(true);
    expect(r3.values.len).toBe(2);
    expect(std.mem.eql(u8, r3.values[0], "users")).toBe(true);
    expect(std.mem.eql(u8, r3.values[1], "pos0")).toBe(true);

    // Plain query with no placeholders
    let r4 = try compiler.compile(alloc, "SELECT 1", null);
    defer r4.deinit(alloc);
    expect(std.mem.eql(u8, r4.sql, "SELECT 1")).toBe(true);
    expect(r4.values.len).toBe(0);
});

test("named-placeholders: toNumbered postgres style", () => {
    const alloc = std.testing.allocator;
    const params: [2]Param = [
        Param { key: "a", value: "foo" },
        Param { key: "b", value: "bar" },
    ];
    let res = try toNumbered(alloc, "SELECT :a, :b, :a FROM t", &params);
    defer res.deinit(alloc);
    expect(std.mem.eql(u8, res.sql, "SELECT $1, $2, $1 FROM t")).toBe(true);
    expect(res.values.len).toBe(2);
    expect(std.mem.eql(u8, res.values[0], "foo")).toBe(true);
    expect(std.mem.eql(u8, res.values[1], "bar")).toBe(true);

    let parsed = try parse(alloc, "SELECT :x");
    defer parsed.deinit(alloc);
    expect(parsed.tokens.len).toBe(1);
    expect(std.mem.eql(u8, parsed.tokens[0], "x")).toBe(true);
});
