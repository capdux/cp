// Source: crates.io/diesel@2.4.1 (https://github.com/diesel-rs/diesel, MIT OR Apache-2.0) | Class B Native Rust cdylib
const std = @import("std");
import {
    cp_diesel_version,
    cp_diesel_open_memory,
    cp_diesel_close,
    cp_diesel_exec,
    cp_diesel_query_scalar_i64,
    cp_diesel_query_scalar_text,
    cp_diesel_kv_init,
    cp_diesel_kv_put,
    cp_diesel_kv_get,
    cp_diesel_kv_debug_sql,
    cp_diesel_free,
} from "./_diesel.cp";

pub err DieselError {
    OpenFailed,
    QueryFailed,
    NotFound,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_diesel_version(&ptr, &len); }
    if (p := ptr) return p[0..len];
    return "diesel";
}

pub fn debugKvSelectSql(alloc: std.mem.Allocator, key: []const u8): ![]u8 {
    let out_ptr: ([*]u8)? = null;
    let out_len: usize = 0;
    let rc = unsafe { cp_diesel_kv_debug_sql(key.ptr, key.len, &out_ptr, &out_len) };
    if (rc != 0) return DieselError.QueryFailed;
    if (p := out_ptr) {
        defer unsafe { cp_diesel_free(p, out_len); }
        return try unsafe { alloc.dupe(u8, p[0..out_len]) };
    }
    return DieselError.QueryFailed;
}

pub struct SqliteConnection {
    handle: (*anyopaque)?,

    pub static fn openMemory(): !SqliteConnection {
        let h = unsafe { cp_diesel_open_memory() };
        if (h == null) return DieselError.OpenFailed;
        return SqliteConnection { handle: h };
    }

    pub fn close(*_) {
        if (_.handle != null) {
            unsafe { cp_diesel_close(_.handle); }
            _.handle = null;
        }
    }

    pub fn exec(sql: []const u8): !void {
        let rc = unsafe { cp_diesel_exec(_.handle, sql.ptr, sql.len) };
        if (rc != 0) return DieselError.QueryFailed;
    }

    pub fn queryScalarI64(sql: []const u8): !i64 {
        let val: i64 = 0;
        let rc = unsafe { cp_diesel_query_scalar_i64(_.handle, sql.ptr, sql.len, &val) };
        if (rc != 0) return DieselError.QueryFailed;
        return val;
    }

    pub fn queryScalarText(alloc: std.mem.Allocator, sql: []const u8): ![]u8 {
        let out_ptr: ([*]u8)? = null;
        let out_len: usize = 0;
        let rc = unsafe { cp_diesel_query_scalar_text(_.handle, sql.ptr, sql.len, &out_ptr, &out_len) };
        if (rc != 0) return DieselError.QueryFailed;
        if (p := out_ptr) {
            defer unsafe { cp_diesel_free(p, out_len); }
            return try unsafe { alloc.dupe(u8, p[0..out_len]) };
        }
        return DieselError.QueryFailed;
    }

    pub fn initKv(): !void {
        let rc = unsafe { cp_diesel_kv_init(_.handle) };
        if (rc != 0) return DieselError.QueryFailed;
    }

    pub fn putKv(key: []const u8, value: []const u8): !void {
        let rc = unsafe { cp_diesel_kv_put(_.handle, key.ptr, key.len, value.ptr, value.len) };
        if (rc != 0) return DieselError.QueryFailed;
    }

    pub fn getKv(alloc: std.mem.Allocator, key: []const u8): ![]u8 {
        let out_ptr: ([*]u8)? = null;
        let out_len: usize = 0;
        let rc = unsafe { cp_diesel_kv_get(_.handle, key.ptr, key.len, &out_ptr, &out_len) };
        if (rc == 1) return DieselError.NotFound;
        if (rc != 0) return DieselError.QueryFailed;
        if (p := out_ptr) {
            defer unsafe { cp_diesel_free(p, out_len); }
            return try unsafe { alloc.dupe(u8, p[0..out_len]) };
        }
        return DieselError.NotFound;
    }
}
