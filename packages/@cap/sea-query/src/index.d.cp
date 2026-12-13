// Type definitions for CP

import { cp_sea_query_version, cp_sea_query_select, cp_sea_query_insert, cp_sea_query_delete, cp_sea_query_free } from "./_sea_query.cp";
export error SeaQueryError { BuildFailed, OutOfMemory }

export enum Dialect {
    Postgres,
    MySql,
    Sqlite
}

export fn dialectCode(d: Dialect): u32;
export fn version(): &[]u8;
export fn buildSelect(alloc: std.mem.Allocator, dialect: Dialect, table: &[]u8, cols_csv: &[]u8, where_col: &[]u8, where_val: &[]u8, limit: u64): ![]u8;
export fn buildInsert(alloc: std.mem.Allocator, dialect: Dialect, table: &[]u8, cols_csv: &[]u8, vals_csv: &[]u8): ![]u8;
export fn buildDelete(alloc: std.mem.Allocator, dialect: Dialect, table: &[]u8, where_col: &[]u8, where_val: &[]u8): ![]u8;
