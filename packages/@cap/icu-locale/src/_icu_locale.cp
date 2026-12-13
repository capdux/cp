// @cap/icu-locale — Low-level C-ABI declarations for Rust-compiled libcp_icu_locale.so
// License: Unicode-3.0 (Upstream: unicode-org/icu4x)

pub @c {
    fn cp_icu_locale_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_icu_locale_canonicalize(
        input_ptr: [*]const u8!,
        input_len: usize,
        out_ptr: *([*]u8)?,
        out_len: *usize
    ): i32;

    fn cp_icu_locale_maximize(
        input_ptr: [*]const u8!,
        input_len: usize,
        out_ptr: *([*]u8)?,
        out_len: *usize
    ): i32;

    fn cp_icu_locale_minimize(
        input_ptr: [*]const u8!,
        input_len: usize,
        out_ptr: *([*]u8)?,
        out_len: *usize
    ): i32;

    fn cp_icu_locale_free(ptr: ([*]u8)?, len: usize);
}
