// devalue/src/javascript_source.cp — Tagged template `js` & `JavaScriptSource`
// 1:1 port of src/javascript-source.js

const std = @import("std");
import { Value } from "./value.cp";

/// An interpolation item inside a `JavaScriptSource` template: either a nested fragment or a `Value`.
pub union TemplateValue {
    Val: *Value,
    Fragment: *JavaScriptSource,
}

/// Represents a tagged-template JavaScript fragment created via `js(strings, values)`.
/// Used by custom `uneval` replacers to emit arbitrary JavaScript expressions while
/// safely reserving any identifiers appearing in the template literals.
pub struct JavaScriptSource {
    strings: []const []const u8,
    values: []const TemplateValue,

    pub static fn init(strings: []const []const u8, values: []const TemplateValue): JavaScriptSource {
        return JavaScriptSource{
            .strings = strings,
            .values = values,
        };
    }

    /// Render this fragment by formatting each interpolated value with `renderValueFn`.
    pub fn render(
        allocator: std.mem.Allocator,
        ctx: *anyopaque,
        renderValueFn: fn(*anyopaque, *Value) -> ![]u8,
    ) -> ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);

        if (_.strings.len > 0) {
            try out.appendSlice(allocator, _.strings[0]);
        }
        let i: usize = 0;
        while (i < _.values.len) : (i += 1) {
            switch (_.values[i]) {
                .Fragment => |frag| {
                    const rendered = try frag.render(allocator, ctx, renderValueFn);
                    defer allocator.free(rendered);
                    try out.appendSlice(allocator, rendered);
                },
                .Val => |val| {
                    const rendered = try renderValueFn(ctx, val);
                    defer allocator.free(rendered);
                    try out.appendSlice(allocator, rendered);
                },
            }
            if ((i + 1) < _.strings.len) {
                try out.appendSlice(allocator, _.strings[i + 1]);
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Visit every template string to conservatively reserve ASCII identifiers
    /// (decoding `\uXXXX` and `\u{...}` escapes first), and recursively visit interpolated values.
    pub fn visit(
        allocator: std.mem.Allocator,
        reserved: *std.StringHashMap(void),
        ctx: *anyopaque,
        visitValueFn: fn(*anyopaque, *Value) -> !void,
    ) -> !void {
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

/// Opaque wrapper returned by `js(...)`, mirroring `JavaScriptFragment`.
pub struct JavaScriptFragment {
    source: JavaScriptSource,

    pub static fn from(fragment: JavaScriptFragment): JavaScriptSource {
        return fragment.source;
    }
}

/// Tagged-template constructor for custom `uneval` replacers.
pub fn js(strings: []const []const u8, values: []const TemplateValue): JavaScriptFragment {
    return JavaScriptFragment{
        .source = JavaScriptSource.init(strings, values),
    };
}

/// Decode ASCII `\uXXXX` and `\u{XXXXX}` escapes in a template literal string.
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
                    const hexStr = input[i + 3 .. end];
                    const codeOpt: u32? = std.fmt.parseInt(u32, hexStr, 16) catch null;
                    if (code := codeOpt) {
                        if (code < 128) {
                            try out.append(allocator, @as(u8, @intCast(code)));
                            i = end + 1;
                            continue;
                        }
                    }
                }
            } else if ((i + 5) < input.len) {
                const hexStr = input[i + 2 .. i + 6];
                const codeOpt: u32? = std.fmt.parseInt(u32, hexStr, 16) catch null;
                if (code := codeOpt) {
                    if (code < 128) {
                        try out.append(allocator, @as(u8, @intCast(code)));
                        i += 6;
                        continue;
                    }
                }
            }
        }
        try out.append(allocator, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$';
}

fn isIdentPart(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}

/// Scan `text` for `[a-zA-Z_$][\w$]*` identifiers and add them to `reserved`.
fn collectIdentifiers(allocator: std.mem.Allocator, text: []const u8, reserved: *std.StringHashMap(void)) -> !void {
    let i: usize = 0;
    while (i < text.len) {
        if (isIdentStart(text[i])) {
            const start = i;
            i += 1;
            while (i < text.len && isIdentPart(text[i])) : (i += 1) {}
            const ident = text[start..i];
            if (!reserved.contains(ident)) {
                const dup = try allocator.dupe(u8, ident);
                try reserved.put(dup, {});
            }
        } else {
            i += 1;
        }
    }
}
