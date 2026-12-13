// impl_more::format_spec — Rust format-string placeholder validator & string literal escaper
const std = @import("std");
import { ImplMoreError } from "./generics.cp";

/// Classification of a `{...}` placeholder inside a Rust `format!`/`write!` string.
pub const PlaceholderKind = enum {
    PositionalImplicit, // `{}` or `{:?}`
    PositionalIndex, // `{0}` or `{1:#x}`
    Named, // `{field}` or `{err:?}`
};

/// Parsed placeholder metadata inside a Rust format string.
pub struct FormatPlaceholder {
    pub kind: PlaceholderKind,
    pub start_offset: usize,
    pub end_offset: usize,
    pub has_format_spec: bool,
}

/// Validate balanced `{` / `}` braces in a Rust format string (handling `{{` and `}}` escapes)
/// and count positional vs named placeholders.
pub struct FormatAnalysis {
    pub implicit_positional: usize = 0,
    pub indexed_positional: usize = 0,
    pub named_placeholders: usize = 0,
    pub escaped_braces: usize = 0,

    pub fn totalPlaceholders(): usize {
        return _.implicit_positional + _.indexed_positional + _.named_placeholders;
    }

    pub fn hasAnyPlaceholder(): bool {
        return _.totalPlaceholders() > 0;
    }
}

/// Analyze and validate a Rust format string used in `impl_display_enum!`.
pub fn analyzeFormatString(fmt: []const u8): !FormatAnalysis {
    let res = FormatAnalysis{};
    let i: usize = 0;
    while (i < fmt.len) {
        const c = fmt[i];
        if (c == '{') {
            if (i + 1 < fmt.len and fmt[i + 1] == '{') {
                res.escaped_braces += 1;
                i += 2;
                continue;
            }
            const close = std.mem.indexOfScalarPos(u8, fmt, i + 1, '}') orelse return ImplMoreError.InvalidMacroSyntax;
            const inner = fmt[i + 1 .. close];
            const colon = std.mem.indexOfScalar(u8, inner, ':');
            const arg_part = if (ci := colon) inner[0..ci] else inner;

            if (arg_part.len == 0) {
                res.implicit_positional += 1;
            } else if (arg_part[0] >= '0' and arg_part[0] <= '9') {
                * = std.fmt.parseInt(usize, arg_part, 10) catch return ImplMoreError.InvalidMacroSyntax;
                res.indexed_positional += 1;
            } else {
                res.named_placeholders += 1;
            }
            i = close + 1;
        } else if (c == '}') {
            if (i + 1 < fmt.len and fmt[i + 1] == '}') {
                res.escaped_braces += 1;
                i += 2;
                continue;
            }
            return ImplMoreError.InvalidMacroSyntax;
        } else {
            i += 1;
        }
    }
    return res;
}

/// Escape special characters (`"`, `\`, `\n`, `\r`, `\t`) for embedding inside a Rust string literal.
pub fn escapeRustString(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of raw) {
        switch (c) {
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '"' => try out.appendSlice(allocator, "\\\""),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            '\t' => try out.appendSlice(allocator, "\\t"),
            else => try out.append(allocator, c),
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Validate that a `Display` format string matches the provided number of positional bindings.
pub fn validateBindingCount(fmt: []const u8, binding_count: usize): !void {
    const analysis = try analyzeFormatString(fmt);
    if (analysis.implicit_positional > binding_count) {
        return ImplMoreError.InvalidMacroSyntax;
    }
}

/// Convert a snake_case identifier to UpperCamelCase (e.g. `not_found` -> `NotFound`).
pub fn snakeToUpperCamel(allocator: std.mem.Allocator, snake: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let cap_next = true;
    for (c of snake) {
        if (c == '_') {
            cap_next = true;
        } else if (cap_next) {
            try out.append(allocator, std.ascii.toUpper(c));
            cap_next = false;
        } else {
            try out.append(allocator, c);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Convert an UpperCamelCase identifier to snake_case (e.g. `NotFound` -> `not_found`).
pub fn upperCamelToSnake(allocator: std.mem.Allocator, camel: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < camel.len) : (i += 1) {
        const c = camel[i];
        if (std.ascii.isUpper(c)) {
            if (i > 0) try out.append(allocator, '_');
            try out.append(allocator, std.ascii.toLower(c));
        } else {
            try out.append(allocator, c);
        }
    }
    return try out.toOwnedSlice(allocator);
}
