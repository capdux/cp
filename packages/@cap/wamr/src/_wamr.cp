// @cap/wamr — Low-level C-ABI declarations for libcp_wamr.so (Apache-2.0 WITH LLVM-exception)

pub @c {
    fn cp_wamr_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_wamr_module_load(
        wasm_bytes: [*]const u8!,
        wasm_len: usize,
        err_buf: [*]u8,
        err_cap: usize
    ): usize;
    fn cp_wamr_module_free(mod_handle: usize);

    fn cp_wamr_instantiate(
        mod_handle: usize,
        stack_size: u32,
        heap_size: u32,
        err_buf: [*]u8,
        err_cap: usize
    ): usize;
    fn cp_wamr_instance_free(inst_handle: usize);

    fn cp_wamr_call_i32(
        inst_handle: usize,
        func_name: [*:0]const u8,
        args: ([*]const i32)?,
        argc: u32,
        out_result: *i32,
        err_buf: [*]u8,
        err_cap: usize
    ): i32;

    fn cp_wamr_memory_read(
        inst_handle: usize,
        offset: u32,
        dst: [*]u8,
        len: u32,
        err_buf: [*]u8,
        err_cap: usize
    ): i32;

    fn cp_wamr_memory_write(
        inst_handle: usize,
        offset: u32,
        src: [*]const u8!,
        len: u32,
        err_buf: [*]u8,
        err_cap: usize
    ): i32;

    fn cp_wamr_run_wasi_main(
        wasm_bytes: [*]const u8!,
        wasm_len: usize,
        stack_size: u32,
        heap_size: u32,
        out_exit_code: *i32,
        err_buf: [*]u8,
        err_cap: usize
    ): i32;
}
