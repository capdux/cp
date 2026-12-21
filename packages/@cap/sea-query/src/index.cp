// Source: crates.io/sea-query@1.0.2 (https://github.com/SeaQL/sea-query, MIT OR Apache-2.0) | Class B Native Rust cdylib
// @cap/sea-query — Safe RAII CP wrapper over native Rust sea-query dynamic SQL builder

const std = @import("std");
import {
    cp_sea_query_version,
    cp_sea_query_select,
    cp_sea_query_insert,
    cp_sea_query_delete,
    cp_sea_query_free,
} from "./_sea_query.cp";

pub err SeaQueryError {
    BuildFailed,
    OutOfMemory,
}

pub enum Dialect {
    Postgres,
    MySql,
    Sqlite,
}

fn dialectCode(d: Dialect): u32 {
    return match (d) {
        .Postgres => 0,
        .MySql => 1,
        .Sqlite => 2,
    };
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_sea_query_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "sea-query";
}

/// Build a SELECT SQL query for Postgres, MySQL, or SQLite.
/// Caller owns the returned slice (`alloc.free(out)`).
pub fn buildSelect(
    alloc: std.mem.Allocator,
    dialect: Dialect,
    table: []const u8,
    cols_csv: []const u8,
    where_col: []const u8,
    where_val: []const u8,
    limit: u64,
): ([]u8)! {
    let out_sql_ptr: ([*]u8)? = null;
    let out_sql_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_sea_query_select(
            dialectCode(dialect),
            table.ptr,
            table.len,
            cols_csv.ptr,
            cols_csv.len,
            where_col.ptr,
            where_col.len,
            where_val.ptr,
            where_val.len,
            limit,
            &out_sql_ptr,
            &out_sql_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_sea_query_free(out_sql_ptr, out_sql_len);
            cp_sea_query_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[sea-query select error] {s}\n", .{ep[0..out_err_len]});
        }
        return SeaQueryError.BuildFailed;
    }

    if (sp := out_sql_ptr) {
        return unsafe { alloc.dupe(u8, sp[0..out_sql_len]) } catch return SeaQueryError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return SeaQueryError.OutOfMemory;
}

/// Build an INSERT SQL query for Postgres, MySQL, or SQLite.
/// Caller owns the returned slice (`alloc.free(out)`).
pub fn buildInsert(
    alloc: std.mem.Allocator,
    dialect: Dialect,
    table: []const u8,
    cols_csv: []const u8,
    vals_csv: []const u8,
): ([]u8)! {
    let out_sql_ptr: ([*]u8)? = null;
    let out_sql_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_sea_query_insert(
            dialectCode(dialect),
            table.ptr,
            table.len,
            cols_csv.ptr,
            cols_csv.len,
            vals_csv.ptr,
            vals_csv.len,
            &out_sql_ptr,
            &out_sql_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_sea_query_free(out_sql_ptr, out_sql_len);
            cp_sea_query_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[sea-query insert error] {s}\n", .{ep[0..out_err_len]});
        }
        return SeaQueryError.BuildFailed;
    }

    if (sp := out_sql_ptr) {
        return unsafe { alloc.dupe(u8, sp[0..out_sql_len]) } catch return SeaQueryError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return SeaQueryError.OutOfMemory;
}

/// Build a DELETE SQL query for Postgres, MySQL, or SQLite.
/// Caller owns the returned slice (`alloc.free(out)`).
pub fn buildDelete(
    alloc: std.mem.Allocator,
    dialect: Dialect,
    table: []const u8,
    where_col: []const u8,
    where_val: []const u8,
): ([]u8)! {
    let out_sql_ptr: ([*]u8)? = null;
    let out_sql_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_sea_query_delete(
            dialectCode(dialect),
            table.ptr,
            table.len,
            where_col.ptr,
            where_col.len,
            where_val.ptr,
            where_val.len,
            &out_sql_ptr,
            &out_sql_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_sea_query_free(out_sql_ptr, out_sql_len);
            cp_sea_query_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[sea-query delete error] {s}\n", .{ep[0..out_err_len]});
        }
        return SeaQueryError.BuildFailed;
    }

    if (sp := out_sql_ptr) {
        return unsafe { alloc.dupe(u8, sp[0..out_sql_len]) } catch return SeaQueryError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return SeaQueryError.OutOfMemory;
}
