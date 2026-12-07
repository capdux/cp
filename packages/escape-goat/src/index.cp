// Source: npm/escape-goat@4.0.0 (https://github.com/sindresorhus/escape-goat, MIT) | Upstream LOC: 39 -> CP LOC: 46 (117.9%)
const std = @import("std");
import { startsWith } from "cap:ascii";
const Entity = struct { pat: string, ch: u8 };
const ENTITIES: [6]Entity = [
    Entity{ pat: "&gt;", ch: '>' }, Entity{ pat: "&lt;", ch: '<' }, Entity{ pat: "&#39;", ch: '\'' },
    Entity{ pat: "&#039;", ch: '\'' }, Entity{ pat: "&quot;", ch: '"' }, Entity{ pat: "&amp;", ch: '&' },
];
pub fn htmlEscape(allocator: std.mem.Allocator, input: string): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (ch of input) {
        const rep: string? = switch (ch) {
            '&' => "&amp;", '"' => "&quot;", '\'' => "&#39;", '<' => "&lt;", '>' => "&gt;", else => null,
        };
        if (s := rep) try out.appendSlice(allocator, s) else try out.append(allocator, ch);
    }
    return out.toOwnedSlice(allocator);
}
pub fn htmlUnescape(allocator: std.mem.Allocator, input: string): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        let hit = false;
        for (e of ENTITIES) {
            if (startsWith(input[i..], e.pat)) { try out.append(allocator, e.ch); i += e.pat.len; hit = true; break; }
        }
        if (!hit) { try out.append(allocator, input[i]); i += 1; }
    }
    return out.toOwnedSlice(allocator);
}
fn renderTemplate(allocator: std.mem.Allocator, strings: []const string, values: []const string, escape: bool): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    if (strings.len > 0) try out.appendSlice(allocator, strings[0]);
    for (i of 0..values.len) {
        const part = if (escape) try htmlEscape(allocator, values[i]) else try htmlUnescape(allocator, values[i]);
        defer allocator.free(part);
        try out.appendSlice(allocator, part);
        if (i + 1 < strings.len) try out.appendSlice(allocator, strings[i + 1]);
    }
    return out.toOwnedSlice(allocator);
}
pub fn htmlEscapeTemplate(allocator: std.mem.Allocator, strings: []const string, values: []const string): ![]u8 { return renderTemplate(allocator, strings, values, true); }
pub fn htmlUnescapeTemplate(allocator: std.mem.Allocator, strings: []const string, values: []const string): ![]u8 { return renderTemplate(allocator, strings, values, false); }
