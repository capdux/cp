// devalue/src/javascript_source.cp — Tagged template `js` & `JavaScriptSource`
const std = @import("std");
import { Value } from "./value.cp";

pub union(enum) TemplateValue { Val: *Value, Fragment: *JavaScriptSource }

pub struct JavaScriptSource {
    strings: []const []const u8,
    values: []const TemplateValue,

    pub static fn init(strings: []const []const u8, values: []const TemplateValue): JavaScriptSource {
        return JavaScriptSource{ .strings = strings, .values = values };
    }

    pub fn render(allocator: std.mem.Allocator, ctx: *anyopaque, renderValueFn: fn(*anyopaque, *Value) -> ![]u8) -> ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        if (_.strings.len > 0) try out.appendSlice(allocator, _.strings[0]);
        let i: usize = 0;
        while (i < _.values.len) : (i += 1) {
            const rendered = switch (_.values[i]) {
                .Fragment => |frag| try frag.render(allocator, ctx, renderValueFn),
                .Val => |val| try renderValueFn(ctx, val),
            };
            defer allocator.free(rendered);
            try out.appendSlice(allocator, rendered);
            if ((i + 1) < _.strings.len) try out.appendSlice(allocator, _.strings[i + 1]);
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn visit(allocator: std.mem.Allocator, reserved: *std.StringHashMap(void), ctx: *anyopaque, visitValueFn: fn(*anyopaque, *Value) -> !void) -> !void {
        for (str of _.strings) {
            const decoded = try decodeAsciiUnicodeEscapes(allocator, str);
            defer allocator.free(decoded);
            try collectIdentifiers(allocator, decoded, reserved);
        }
        for (item of _.values) {
            switch (item) {
                .Fragment => |frag| try frag.visit(allocator, reserved, ctx, visitValueFn),
                .Val => |val| try visitValueFn(ctx, val),
            }
        }
    }
}

pub struct JavaScriptFragment {
    source: JavaScriptSource,
    pub static fn from(fragment: JavaScriptFragment): JavaScriptSource { return fragment.source; }
}

pub fn js(strings: []const []const u8, values: []const TemplateValue): JavaScriptFragment {
    return JavaScriptFragment{ .source = JavaScriptSource.init(strings, values) };
}

pub fn decodeAsciiUnicodeEscapes(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\\' && (i + 1) < input.len && input[i + 1] == 'u') {
            if ((i + 2) < input.len && input[i + 2] == '{') {
                let end = i + 3;
                while (end < input.len && input[end] != '}') : (end += 1) {}
                if (end < input.len && end > (i + 3)) {
                    if (code := (std.fmt.parseInt(u32, input[i + 3 .. end], 16) catch null)) {
                        if (code < 128) { try out.append(allocator, @as(u8, @intCast(code))); i = end + 1; continue; }
                    }
                }
            } else if ((i + 5) < input.len) {
                if (code := (std.fmt.parseInt(u32, input[i + 2 .. i + 6], 16) catch null)) {
                    if (code < 128) { try out.append(allocator, @as(u8, @intCast(code))); i += 6; continue; }
                }
            }
        }
        try out.append(allocator, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

fn isIdentStart(c: u8): bool { return std.ascii.isAlphabetic(c) || c == '_' || c == '$'; }
fn isIdentPart(c: u8): bool { return std.ascii.isAlphanumeric(c) || c == '_' || c == '$'; }

fn collectIdentifiers(allocator: std.mem.Allocator, text: []const u8, reserved: *std.StringHashMap(void)) -> !void {
    let i: usize = 0;
    while (i < text.len) {
        if (isIdentStart(text[i])) {
            const start = i;
            i += 1;
            while (i < text.len && isIdentPart(text[i])) : (i += 1) {}
            const ident = text[start..i];
            if (!reserved.contains(ident)) try reserved.put(try allocator.dupe(u8, ident), {});
        } else {
            i += 1;
        }
    }
}
