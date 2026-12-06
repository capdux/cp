// @cap/oxc-resolver — Low-level C-ABI declarations for Rust-compiled libcp_oxc_resolver.so
// License: MIT (Upstream: oxc-project/oxc-resolver)

pub @c {
    fn cp_resolver_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_resolver_resolve(
        dir_ptr: [*]const u8!,
        dir_len: usize,
        specifier_ptr: [*]const u8!,
        specifier_len: usize,
        out_path_ptr: *([*]u8)?,
        out_path_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_resolver_free(ptr: ([*]u8)?, len: usize);
}
