// Source: crates.io/sqlparser@0.55.0 (Apache-2.0) | Native Rust cdylib (>50k LOC)
// @cap/sqlparser — Safe RAII CP wrapper over Apache DataFusion SQLParser

const std = @import("std");
import {
    cp_sqlparser_version,
    cp_sqlparser_parse,
    cp_sqlparser_format,
    cp_sqlparser_free,
} from "./_sqlparser.cp";

pub err SqlParserError {
    ParseFailed,
    FormatFailed,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_sqlparser_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "sqlparser";
}

/// Parse SQL source string into an AST JSON byte slice for the given dialect.
/// Supported dialects: "generic", "postgres", "mysql", "sqlite", "ansi",
/// "snowflake", "bigquery", "clickhouse".
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn parseSql(
    alloc: std.mem.Allocator,
    sql: []const u8,
    dialect: []const u8,
): []u8! {
    let out_json_ptr: ([*]u8)? = null;
    let out_json_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_sqlparser_parse(
            sql.ptr,
            sql.len,
            dialect.ptr,
            dialect.len,
            &out_json_ptr,
            &out_json_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_sqlparser_free(out_json_ptr, out_json_len);
            cp_sqlparser_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[sqlparser parse error] {s}\n", .{ep[0..out_err_len]});
        }
        return SqlParserError.ParseFailed;
    }

    if (jp := out_json_ptr) {
        return unsafe { alloc.dupe(u8, jp[0..out_json_len]) } catch return SqlParserError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "[]") } catch return SqlParserError.OutOfMemory;
}

/// Parse and format SQL source string into canonical SQL for the given dialect.
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn formatSql(
    alloc: std.mem.Allocator,
    sql: []const u8,
    dialect: []const u8,
): []u8! {
    let out_sql_ptr: ([*]u8)? = null;
    let out_sql_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_sqlparser_format(
            sql.ptr,
            sql.len,
            dialect.ptr,
            dialect.len,
            &out_sql_ptr,
            &out_sql_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_sqlparser_free(out_sql_ptr, out_sql_len);
            cp_sqlparser_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[sqlparser format error] {s}\n", .{ep[0..out_err_len]});
        }
        return SqlParserError.FormatFailed;
    }

    if (sp := out_sql_ptr) {
        return unsafe { alloc.dupe(u8, sp[0..out_sql_len]) } catch return SqlParserError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return SqlParserError.OutOfMemory;
}

/// Returns true if `sql` parses cleanly under `dialect`, false otherwise.
pub fn validateSql(sql: []const u8, dialect: []const u8): bool {
    let out_json_ptr: ([*]u8)? = null;
    let out_json_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_sqlparser_parse(
            sql.ptr,
            sql.len,
            dialect.ptr,
            dialect.len,
            &out_json_ptr,
            &out_json_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_sqlparser_free(out_json_ptr, out_json_len);
            cp_sqlparser_free(out_err_ptr, out_err_len);
        }
    }

    return rc == 0;
}
