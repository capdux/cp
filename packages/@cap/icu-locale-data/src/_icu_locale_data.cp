// @cap/icu-locale-data — Low-level C-ABI declarations for Rust-compiled libcp_icu_locale_data.so
pub @c {
    fn cp_icu_locale_data_version(out_ptr: *([*]const u8)?, out_len: *usize);
    fn cp_icu_locale_data_has_baked_provider(): i32;
}
