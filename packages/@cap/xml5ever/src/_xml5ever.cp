// @cap/xml5ever — Low-level C-ABI declarations for Rust-compiled libcp_xml5ever.so
// License: MIT OR Apache-2.0 (Upstream: servo/html5ever)

pub @c {
    fn cp_xml5ever_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_xml5ever_tokenize(
        xml_ptr: [*]const u8!,
        xml_len: usize,
        out_tokens_ptr: *([*]u8)?,
        out_tokens_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_xml5ever_extract_text(
        xml_ptr: [*]const u8!,
        xml_len: usize,
        out_text_ptr: *([*]u8)?,
        out_text_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_xml5ever_free(ptr: ([*]u8)?, len: usize);
}
