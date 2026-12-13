// @cap/diesel — Low-level C-ABI declarations for Rust-compiled libcp_diesel.so
// License: MIT OR Apache-2.0 (Upstream: diesel-rs/diesel)

pub @c {
    fn cp_diesel_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_diesel_open_memory(): (*anyopaque)?;
    fn cp_diesel_close(handle: (*anyopaque)?);

    fn cp_diesel_exec(
        handle: (*anyopaque)?,
        sql_ptr: [*]const u8!,
        sql_len: usize
    ): i32;

    fn cp_diesel_query_scalar_i64(
        handle: (*anyopaque)?,
        sql_ptr: [*]const u8!,
        sql_len: usize,
        out_val: *i64
    ): i32;

    fn cp_diesel_query_scalar_text(
        handle: (*anyopaque)?,
        sql_ptr: [*]const u8!,
        sql_len: usize,
        out_ptr: *([*]u8)?,
        out_len: *usize
    ): i32;

    fn cp_diesel_kv_init(handle: (*anyopaque)?): i32;

    fn cp_diesel_kv_put(
        handle: (*anyopaque)?,
        k_ptr: [*]const u8!,
        k_len: usize,
        v_ptr: [*]const u8!,
        v_len: usize
    ): i32;

    fn cp_diesel_kv_get(
        handle: (*anyopaque)?,
        k_ptr: [*]const u8!,
        k_len: usize,
        out_ptr: *([*]u8)?,
        out_len: *usize
    ): i32;

    fn cp_diesel_kv_debug_sql(
        k_ptr: [*]const u8!,
        k_len: usize,
        out_ptr: *([*]u8)?,
        out_len: *usize
    ): i32;

    fn cp_diesel_free(ptr: ([*]u8)?, len: usize);
}
