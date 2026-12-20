// Type definitions for CP

import { cp_html5ever_version, cp_html5ever_parse_serialize, cp_html5ever_rewrite_index_html, cp_html5ever_extract_links, cp_html5ever_free_str } from "./_html5ever.cp";
export error Html5everError { ParseFailed, RewriteFailed, OutOfMemory }

export fn version(): &[]u8;
export fn parseAndSerialize(alloc: std.mem.Allocator, html: &[]u8): ![]u8;
export fn rewriteIndexHtml(alloc: std.mem.Allocator, html: &[]u8, base_href: &[]u8, importmap_json: &[]u8, css_href: &[]u8, entry_script: &[]u8): ![]u8;
export fn extractAssetLinks(alloc: std.mem.Allocator, html: &[]u8): ![]u8;
