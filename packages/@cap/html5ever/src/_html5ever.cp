// Source: crates.io/html5ever@0.40.1 + markup5ever_rcdom@0.40.1 (https://github.com/servo/html5ever, MIT OR Apache-2.0) | Class B Native Rust cdylib
// @cap/html5ever — Low-level C-ABI declarations for Rust-compiled libcp_html5ever.so

pub @c {
    fn cp_html5ever_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_html5ever_parse_serialize(
        html_ptr: [*]const u8!,
        html_len: usize,
        out_ptr: *([*]u8)?,
        out_len: *usize
    ): i32;

    fn cp_html5ever_rewrite_index_html(
        html_ptr: [*]const u8!,
        html_len: usize,
        base_href_ptr: [*]const u8!,
        base_href_len: usize,
        importmap_json_ptr: [*]const u8!,
        importmap_json_len: usize,
        css_href_ptr: [*]const u8!,
        css_href_len: usize,
        entry_script_ptr: [*]const u8!,
        entry_script_len: usize,
        out_ptr: *([*]u8)?,
        out_len: *usize
    ): i32;

    fn cp_html5ever_extract_links(
        html_ptr: [*]const u8!,
        html_len: usize,
        out_ptr: *([*]u8)?,
        out_len: *usize
    ): i32;

    fn cp_html5ever_free_str(ptr: ([*]u8)?, len: usize);
}
