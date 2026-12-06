// @cap/parquet — Low-level C-ABI declarations for Rust-compiled libcp_parquet.so
// License: Apache-2.0 (Upstream: Apache Arrow Parquet 54.0.0)

pub @c {
    fn cp_parquet_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_parquet_inspect(
        path_ptr: [*]const u8!,
        path_len: usize,
        out_json_ptr: *([*]u8)?,
        out_json_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_parquet_read_json(
        path_ptr: [*]const u8!,
        path_len: usize,
        max_rows: usize,
        out_json_ptr: *([*]u8)?,
        out_json_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_parquet_write_sample(
        path_ptr: [*]const u8!,
        path_len: usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_parquet_free(ptr: ([*]u8)?, len: usize);
}
