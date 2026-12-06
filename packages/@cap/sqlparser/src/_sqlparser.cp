// @cap/sqlparser — Low-level C-ABI declarations for Rust-compiled libcp_sqlparser.so
// License: Apache-2.0 (Upstream: Apache DataFusion sqlparser 0.55.0)

pub @c {
    fn cp_sqlparser_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_sqlparser_parse(
        sql_ptr: [*]const u8!,
        sql_len: usize,
        dialect_ptr: [*]const u8!,
        dialect_len: usize,
        out_json_ptr: *([*]u8)?,
        out_json_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_sqlparser_format(
        sql_ptr: [*]const u8!,
        sql_len: usize,
        dialect_ptr: [*]const u8!,
        dialect_len: usize,
        out_sql_ptr: *([*]u8)?,
        out_sql_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_sqlparser_free(ptr: ([*]u8)?, len: usize);
}
