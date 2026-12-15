// @cap/quickjs — Low-level C-ABI declarations for libcp_quickjs.so (MIT, QuickJS-NG)

pub type ModuleLoaderFn = *const fn (
    userdata: usize,
    name: [*]const u8,
    name_len: usize,
    out_code: *([*]u8)?,
    out_len: *usize
) callconv(.c) i32;

pub @c {
    fn cp_qjs_version(out_ptr: *([*]const u8)?, out_len: *usize);
    fn cp_qjs_alloc(size: usize): ([*]u8)?;
    fn cp_qjs_free_str(ptr: usize);

    fn cp_qjs_new(memory_limit_bytes: usize, max_stack_bytes: usize): usize;
    fn cp_qjs_free(handle: usize);
    fn cp_qjs_set_timeout_ms(handle: usize, timeout_ms: u64);
    fn cp_qjs_run_gc(handle: usize);

    fn cp_qjs_add_virtual_module(
        handle: usize,
        name: [*:0]const u8,
        code: [*]const u8!,
        code_len: usize
    ): i32;

    fn cp_qjs_set_module_loader(
        handle: usize,
        cb: ModuleLoaderFn?,
        userdata: usize
    );

    fn cp_qjs_set_global_str(
        handle: usize,
        key: [*:0]const u8,
        val: [*]const u8!,
        val_len: usize
    ): i32;

    fn cp_qjs_eval(
        handle: usize,
        code: [*]const u8!,
        code_len: usize,
        filename: [*:0]const u8,
        is_module: i32,
        as_json: i32,
        out_val_ptr: *([*]u8)?,
        out_val_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;
}
