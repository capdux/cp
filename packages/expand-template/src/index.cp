// Source: npm/expand-template@2.0.3 (https://github.com/ralphtheninja/expand-template, MIT OR WTFPL) | Upstream LOC: 26 -> CP LOC: 30 (115.4%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

export struct TemplateValue { pub key: []const u8, pub value: []const u8 }
export struct TemplateExpander {
    pub left: []const u8, pub right: []const u8,
    pub static fn init(sep: []const u8): TemplateExpander { const s = if (sep.len == 0) "{}" else sep; return TemplateExpander{ .left = s[0..(s.len / 2)], .right = s[(s.len / 2)..s.len] }; }
    pub fn expand(alloc: std.mem.Allocator, template: []const u8, values: []const TemplateValue): ![]u8 {
        let cur = try unsafe { alloc.dupe(u8, template) }; errdefer unsafe { alloc.free(cur); }
        let vi: usize = 0;
        while (vi < values.len) {
            let out = OwnedBytes.init(alloc); errdefer out.deinit();
            let p: usize = 0;
            while (p < cur.len) {
                if (_.left.len > 0 && std.mem.startsWith(u8, cur[p..], _.left)) {
                    let s = p + _.left.len;
                    while (s < cur.len && std.ascii.isWhitespace(cur[s])) s += 1;
                    if (std.mem.startsWith(u8, cur[s..], values[vi].key)) {
                        s += values[vi].key.len;
                        while (s < cur.len && std.ascii.isWhitespace(cur[s])) s += 1;
                        if (_.right.len == 0 || std.mem.startsWith(u8, cur[s..], _.right)) { try out.appendSlice(values[vi].value); p = s + _.right.len; continue; }
                    }
                }
                try out.appendByte(cur[p]); p += 1;
            }
            unsafe { alloc.free(cur); } cur = try out.toOwnedSlice(); vi += 1;
        }
        return cur;
    }
}
export fn expandTemplate(alloc: std.mem.Allocator, template: []const u8, values: []const TemplateValue, sep: []const u8): ![]u8 { return try TemplateExpander.init(sep).expand(alloc, template, values); }
