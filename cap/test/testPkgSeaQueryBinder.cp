import * as sqb from "../../packages/sea-query-binder/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;

    let stmt = sqb.StatementBinder.init(alloc, .select, "SELECT id, name FROM users WHERE active = ? AND age >= ? AND tag = '?'");
    defer stmt.deinit();
    try stmt.bindBool(true);
    try stmt.bindInt(18);

    if (!sqb.validateArity(stmt.sql_template, &stmt.values)) return error.ArityMismatch;

    // 1. PostgreSQL numbered placeholders
    let pg_q = try stmt.buildSqlx(alloc, .postgres);
    defer pg_q.deinit();
    if (!std.mem.eql(u8, pg_q.sql, "SELECT id, name FROM users WHERE active = $1 AND age >= $2 AND tag = '?'")) {
        return error.PgRewriteMismatch;
    }
    if (pg_q.argCount() != 2 or !std.mem.eql(u8, pg_q.args.items[0].sql_type, "BOOL") or !std.mem.eql(u8, pg_q.args.items[1].encoded, "18")) {
        return error.PgArgsMismatch;
    }

    // 2. MySQL placeholders & quoting
    let my_q = try stmt.buildSqlx(alloc, .mysql);
    defer my_q.deinit();
    if (!std.mem.eql(u8, my_q.args.items[0].sql_type, "TINYINT(1)")) return error.MysqlTypeMismatch;
    const my_ident = try sqb.quoteIdentifier(alloc, .mysql, "user_id");
    defer alloc.free(my_ident);
    if (!std.mem.eql(u8, my_ident, "`user_id`")) return error.MysqlQuoteMismatch;

    // 3. SQLite & Any
    let sq_q = try stmt.buildSqlx(alloc, .sqlite);
    defer sq_q.deinit();
    if (!std.mem.eql(u8, sq_q.args.items[0].sql_type, "INTEGER")) return error.SqliteTypeMismatch;

    let any_q = try stmt.buildAnySqlx(alloc);
    defer any_q.deinit();
    if (!std.mem.eql(u8, any_q.args.items[0].sql_type, "ANY_BOOL")) return error.AnyTypeMismatch;

    const preview = try sqb.debugRenderQuery(alloc, &pg_q);
    defer alloc.free(preview);
    if (std.mem.indexOf(u8, preview, "1:BOOL=true") == null) return error.PreviewMismatch;

    print("testPkgSeaQueryBinder: ALL PASSED\n");
}
