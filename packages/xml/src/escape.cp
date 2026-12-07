// XML entity & CDATA escaping utilities (from npm/xml@1.0.1 lib/escapeForXML.js)
const std = @import("std");

pub fn writeEscapedXml(alloc: std.mem.Allocator, out: *std.ArrayList(u8), input: []const u8): !void {
    for (ch of input) {
        switch (ch) {
            '&' => try out.appendSlice(alloc, "&amp;"),
            '"' => try out.appendSlice(alloc, "&quot;"),
            '\'' => try out.appendSlice(alloc, "&apos;"),
            '<' => try out.appendSlice(alloc, "&lt;"),
            '>' => try out.appendSlice(alloc, "&gt;"),
            else => try out.append(alloc, ch),
        }
    }
}

pub fn escapeForXml(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try writeEscapedXml(alloc, &out, input);
    return out.toOwnedSlice(alloc);
}

pub fn writeCdata(alloc: std.mem.Allocator, out: *std.ArrayList(u8), input: []const u8): !void {
    try out.appendSlice(alloc, "<![CDATA[");
    let pos: usize = 0;
    while (pos < input.len) {
        if (idx := std.mem.indexOf(u8, input[pos..], "]]>")) {
            try out.appendSlice(alloc, input[pos .. pos + idx]);
            try out.appendSlice(alloc, "]]]]><![CDATA[>");
            pos += idx + 3;
        } else {
            try out.appendSlice(alloc, input[pos..]);
            break;
        }
    }
    try out.appendSlice(alloc, "]]>");
}
