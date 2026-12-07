// Source: npm/tmpl@1.0.5 (https://github.com/daaku/nodejs-tmpl, BSD-3-Clause) | Upstream LOC: 17 -> CP LOC: 20 (117.6%)
const std = @import("std");
export struct Entry { key: []const u8, value: []const u8 }
export struct CompiledTmpl {
    source: []const u8,
    pub fn render(alloc: std.mem.Allocator, data: []const Entry): ![]u8 { return try tmpl(alloc, _.source, data); }
}
export fn compile(str: []const u8): CompiledTmpl { return CompiledTmpl { source: str }; }
export fn tmpl(alloc: std.mem.Allocator, str: []const u8, data: []const Entry): ![]u8 {
    let out = std.ArrayList(u8).empty; errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < str.len) {
        if (str[i] == '{') { if (end := std.mem.indexOfScalarPos(u8, str, i + 1, '}')) {
            const body = str[i + 1..end];
            if (body.len > 0 && std.mem.indexOfScalar(u8, body, '{') == null) { const key = std.mem.trim(u8, body, " \t\r\n"); for (entry of data) { if (std.mem.eql(u8, entry.key, key)) { try out.appendSlice(alloc, entry.value); break; } } i = end + 1; continue; }
        } }
        try out.append(alloc, str[i]); i += 1;
    }
    return try out.toOwnedSlice(alloc);
}
