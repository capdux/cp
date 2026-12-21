// Source: crates.io/datafusion@56.0.0 (https://github.com/apache/datafusion, Apache-2.0) | Class B Native Rust cdylib
const std = @import("std");
import {
    cp_datafusion_version,
    cp_datafusion_ctx_new,
    cp_datafusion_ctx_free,
    cp_datafusion_sql_explain,
    cp_datafusion_sql_to_pretty,
    cp_datafusion_sql_scalar_i64,
    cp_datafusion_register_csv,
    cp_datafusion_free,
} from "./_datafusion.cp";

pub err DataFusionError {
    InitFailed,
    QueryFailed,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_datafusion_version(&ptr, &len); }
    if (p := ptr) return p[0..len];
    return "datafusion";
}

pub struct SessionContext {
    handle: (*anyopaque)?,

    pub static fn init(): !SessionContext {
        let h = unsafe { cp_datafusion_ctx_new() };
        if (h == null) return DataFusionError.InitFailed;
        return SessionContext { handle: h };
    }

    pub fn deinit(*_) {
        if (_.handle != null) {
            unsafe { cp_datafusion_ctx_free(_.handle); }
            _.handle = null;
        }
    }

    pub fn explain(alloc: std.mem.Allocator, sql: []const u8): ![]u8 {
        let out_ptr: ([*]u8)? = null;
        let out_len: usize = 0;
        let rc = unsafe { cp_datafusion_sql_explain(_.handle, sql.ptr, sql.len, &out_ptr, &out_len) };
        if (rc != 0) return DataFusionError.QueryFailed;
        if (p := out_ptr) {
            defer unsafe { cp_datafusion_free(p, out_len); }
            return try unsafe { alloc.dupe(u8, p[0..out_len]) };
        }
        return DataFusionError.QueryFailed;
    }

    pub fn sqlPretty(alloc: std.mem.Allocator, sql: []const u8): ![]u8 {
        let out_ptr: ([*]u8)? = null;
        let out_len: usize = 0;
        let rc = unsafe { cp_datafusion_sql_to_pretty(_.handle, sql.ptr, sql.len, &out_ptr, &out_len) };
        if (rc != 0) return DataFusionError.QueryFailed;
        if (p := out_ptr) {
            defer unsafe { cp_datafusion_free(p, out_len); }
            return try unsafe { alloc.dupe(u8, p[0..out_len]) };
        }
        return DataFusionError.QueryFailed;
    }

    pub fn sqlScalarI64(sql: []const u8): !i64 {
        let val: i64 = 0;
        let rc = unsafe { cp_datafusion_sql_scalar_i64(_.handle, sql.ptr, sql.len, &val) };
        if (rc != 0) return DataFusionError.QueryFailed;
        return val;
    }

    pub fn registerCsv(name: []const u8, path: []const u8): !void {
        let rc = unsafe { cp_datafusion_register_csv(_.handle, name.ptr, name.len, path.ptr, path.len) };
        if (rc != 0) return DataFusionError.QueryFailed;
    }
}
