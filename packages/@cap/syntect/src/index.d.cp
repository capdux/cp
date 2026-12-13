// Type definitions for CP

import { cp_syntect_version, cp_syntect_highlight_html, cp_syntect_list_themes, cp_syntect_free } from "./_syntect.cp";
export error SyntectError { HighlightFailed, OutOfMemory }

export fn version(): &[]u8;
export fn highlightHtml(alloc: std.mem.Allocator, code: &[]u8, ext: &[]u8, theme: &[]u8): ![]u8;
export fn listThemes(alloc: std.mem.Allocator): ![]u8;
