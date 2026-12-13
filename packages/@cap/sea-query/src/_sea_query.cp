// @cap/sea-query — Low-level C-ABI declarations for Rust-compiled libcp_sea_query.so
// License: MIT OR Apache-2.0 (Upstream: SeaQL/sea-query)

pub @c {
    fn cp_sea_query_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_sea_query_select(
        dialect: u32,
        table_ptr: [*]const u8!,
        table_len: usize,
        cols_csv_ptr: [*]const u8!,
        cols_csv_len: usize,
        where_col_ptr: [*]const u8!,
        where_col_len: usize,
        where_val_ptr: [*]const u8!,
        where_val_len: usize,
        limit: u64,
        out_sql_ptr: *([*]u8)?,
        out_sql_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_sea_query_insert(
        dialect: u32,
        table_ptr: [*]const u8!,
        table_len: usize,
        cols_csv_ptr: [*]const u8!,
        cols_csv_len: usize,
        vals_csv_ptr: [*]const u8!,
        vals_csv_len: usize,
        out_sql_ptr: *([*]u8)?,
        out_sql_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_sea_query_delete(
        dialect: u32,
        table_ptr: [*]const u8!,
        table_len: usize,
        where_col_ptr: [*]const u8!,
        where_col_len: usize,
        where_val_ptr: [*]const u8!,
        where_val_len: usize,
        out_sql_ptr: *([*]u8)?,
        out_sql_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_sea_query_free(ptr: ([*]u8)?, len: usize);
}
