// @cap/datafusion — Low-level C-ABI declarations for Rust-compiled libcp_datafusion.so
// License: Apache-2.0 (Upstream: apache/datafusion)

pub @c {
    fn cp_datafusion_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_datafusion_ctx_new(): (*anyopaque)?;
    fn cp_datafusion_ctx_free(handle: (*anyopaque)?);

    fn cp_datafusion_sql_explain(
        handle: (*anyopaque)?,
        sql_ptr: [*]const u8!,
        sql_len: usize,
        out_ptr: *([*]u8)?,
        out_len: *usize
    ): i32;

    fn cp_datafusion_sql_to_pretty(
        handle: (*anyopaque)?,
        sql_ptr: [*]const u8!,
        sql_len: usize,
        out_ptr: *([*]u8)?,
        out_len: *usize
    ): i32;

    fn cp_datafusion_sql_scalar_i64(
        handle: (*anyopaque)?,
        sql_ptr: [*]const u8!,
        sql_len: usize,
        out_val: *i64
    ): i32;

    fn cp_datafusion_register_csv(
        handle: (*anyopaque)?,
        name_ptr: [*]const u8!,
        name_len: usize,
        path_ptr: [*]const u8!,
        path_len: usize
    ): i32;

    fn cp_datafusion_free(ptr: ([*]u8)?, len: usize);
}
