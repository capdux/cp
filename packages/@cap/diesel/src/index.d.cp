// Type definitions for CP

import { cp_diesel_version, cp_diesel_open_memory, cp_diesel_close, cp_diesel_exec, cp_diesel_query_scalar_i64, cp_diesel_query_scalar_text, cp_diesel_kv_init, cp_diesel_kv_put, cp_diesel_kv_get, cp_diesel_kv_debug_sql, cp_diesel_free } from "./_diesel.cp";
export error DieselError { OpenFailed, QueryFailed, NotFound, OutOfMemory }

export fn version(): &[]u8;
export fn debugKvSelectSql(alloc: std.mem.Allocator, key: &[]u8): ![]u8;
export class SqliteConnection {
    handle: (&mut anyopaque)?,
    fn openMemory(): !SqliteConnection;
    fn close(_: auto);
    fn exec(sql: &[]u8): !void;
    fn queryScalarI64(sql: &[]u8): !i64;
    fn queryScalarText(alloc: std.mem.Allocator, sql: &[]u8): ![]u8;
    fn initKv(): !void;
    fn putKv(key: &[]u8, value: &[]u8): !void;
    fn getKv(alloc: std.mem.Allocator, key: &[]u8): ![]u8;
}

