// @cap/wasmtime — Low-level C-ABI declarations for Rust-compiled libcp_wasmtime.so
// License: Apache-2.0 WITH LLVM-exception (Upstream: bytecodealliance/wasmtime)

pub @c {
    fn cp_wasmtime_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_wasmtime_engine_new(): (*anyopaque)?;
    fn cp_wasmtime_engine_free(engine: (*anyopaque)?);

    fn cp_wasmtime_module_compile(
        engine: (*anyopaque)?,
        src_ptr: [*]const u8!,
        src_len: usize
    ): (*anyopaque)?;
    fn cp_wasmtime_module_free(module: (*anyopaque)?);

    fn cp_wasmtime_module_exports(
        module: (*anyopaque)?,
        out_ptr: *([*]u8)?,
        out_len: *usize
    ): i32;

    fn cp_wasmtime_call_i32_0(
        engine: (*anyopaque)?,
        module: (*anyopaque)?,
        fn_ptr: [*]const u8!,
        fn_len: usize,
        out_res: *i32
    ): i32;

    fn cp_wasmtime_call_i32_2(
        engine: (*anyopaque)?,
        module: (*anyopaque)?,
        fn_ptr: [*]const u8!,
        fn_len: usize,
        a: i32,
        b: i32,
        out_res: *i32
    ): i32;

    fn cp_wasmtime_call_i64_1(
        engine: (*anyopaque)?,
        module: (*anyopaque)?,
        fn_ptr: [*]const u8!,
        fn_len: usize,
        a: i64,
        out_res: *i64
    ): i32;

    fn cp_wasmtime_free(ptr: ([*]u8)?, len: usize);
}
