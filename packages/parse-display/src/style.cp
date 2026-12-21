// Case-style conversion for `#[display(style = "...")]` (snake_case, kebab-case, camelCase, Title Case, etc.).

const std = @import("std");

/// Naming style supported by `parse-display`'s `#[display(style = "...")]`.
pub enum DisplayStyle {
    None,
    LowerCase,
    UpperCase,
    LowerSnakeCase,
    UpperSnakeCase,
    LowerCamelCase,
    UpperCamelCase,
    LowerKebabCase,
    UpperKebabCase,
    TitleCase,
    TitleCaseHead,
    TitleCaseUpper,
    TitleCaseLower,

    /// Parse a style attribute string (supports aliases `"snake_case"`, `"SNAKE_CASE"`, `"camelCase"`, `"kebab-case"`, `"PascalCase"`).
    pub static fn parse(style_name: []const u8): !DisplayStyle {
        if (std.mem.eql(u8, style_name, "none")) return DisplayStyle.None;
        if (std.mem.eql(u8, style_name, "lowercase")) return DisplayStyle.LowerCase;
        if (std.mem.eql(u8, style_name, "UPPERCASE")) return DisplayStyle.UpperCase;
        if (std.mem.eql(u8, style_name, "snake_case") or std.mem.eql(u8, style_name, "lower_snake_case")) return DisplayStyle.LowerSnakeCase;
        if (std.mem.eql(u8, style_name, "SNAKE_CASE") or std.mem.eql(u8, style_name, "UPPER_SNAKE_CASE") or std.mem.eql(u8, style_name, "SCREAMING_SNAKE_CASE")) return DisplayStyle.UpperSnakeCase;
        if (std.mem.eql(u8, style_name, "camelCase") or std.mem.eql(u8, style_name, "lowerCamelCase")) return DisplayStyle.LowerCamelCase;
        if (std.mem.eql(u8, style_name, "CamelCase") or std.mem.eql(u8, style_name, "UpperCamelCase") or std.mem.eql(u8, style_name, "PascalCase")) return DisplayStyle.UpperCamelCase;
        if (std.mem.eql(u8, style_name, "kebab-case") or std.mem.eql(u8, style_name, "lower-kebab-case")) return DisplayStyle.LowerKebabCase;
        if (std.mem.eql(u8, style_name, "KEBAB-CASE") or std.mem.eql(u8, style_name, "UPPER-KEBAB-CASE")) return DisplayStyle.UpperKebabCase;
        if (std.mem.eql(u8, style_name, "Title Case")) return DisplayStyle.TitleCase;
        if (std.mem.eql(u8, style_name, "Title case")) return DisplayStyle.TitleCaseHead;
        if (std.mem.eql(u8, style_name, "TITLE CASE")) return DisplayStyle.TitleCaseUpper;
        if (std.mem.eql(u8, style_name, "title case")) return DisplayStyle.TitleCaseLower;
        return error.UnknownDisplayStyle;
    }

    pub fn canonicalName(): []const u8 {
        return switch (_) {
            .None => "none",
            .LowerCase => "lowercase",
            .UpperCase => "UPPERCASE",
            .LowerSnakeCase => "snake_case",
            .UpperSnakeCase => "SNAKE_CASE",
            .LowerCamelCase => "camelCase",
            .UpperCamelCase => "CamelCase",
            .LowerKebabCase => "kebab-case",
            .UpperKebabCase => "KEBAB-CASE",
            .TitleCase => "Title Case",
            .TitleCaseHead => "Title case",
            .TitleCaseUpper => "TITLE CASE",
            .TitleCaseLower => "title case",
        };
    }
}

/// Split an identifier (`VarA`, `HTTPServer`, `my_field_name`, `kebab-word`) into word slices.
pub fn splitIdentifierWords(allocator: std.mem.Allocator, ident: []const u8): !std.ArrayListUnmanaged([]const u8) {
    let words: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer words.deinit(allocator);

    let i: usize = 0;
    while (i < ident.len) {
        while (i < ident.len and (ident[i] == '_' or ident[i] == '-' or ident[i] == ' ')) {
            i += 1;
        }
        if (i >= ident.len) break;
        const start = i;
        i += 1;
        while (i < ident.len) {
            const ch = ident[i];
            if (ch == '_' or ch == '-' or ch == ' ') break;
            const prev = ident[i - 1];
            const is_upper = ch >= 'A' and ch <= 'Z';
            const prev_lower = prev >= 'a' and prev <= 'z';
            const prev_digit = prev >= '0' and prev <= '9';
            const next_lower = (i + 1 < ident.len) and (ident[i + 1] >= 'a' and ident[i + 1] <= 'z');
            const prev_upper = prev >= 'A' and prev <= 'Z';
            if (is_upper and (prev_lower or prev_digit or (prev_upper and next_lower))) {
                break;
            }
            i += 1;
        }
        try words.append(allocator, ident[start..i]);
    }
    return words;
}

/// Convert an identifier string into the requested `DisplayStyle`.
pub fn convertStyle(allocator: std.mem.Allocator, ident: []const u8, style: DisplayStyle): ![]u8 {
    if (style == DisplayStyle.None) return unsafe { allocator.dupe(u8, ident) };
    if (style == DisplayStyle.LowerCase) {
        let out = try unsafe { allocator.dupe(u8, ident) };
        let i: usize = 0;
        while (i < out.len) {
            out[i] = toLower(out[i]);
            i += 1;
        }
        return out;
    }
    if (style == DisplayStyle.UpperCase) {
        let out = try unsafe { allocator.dupe(u8, ident) };
        let i: usize = 0;
        while (i < out.len) {
            out[i] = toUpper(out[i]);
            i += 1;
        }
        return out;
    }

    let words = try splitIdentifierWords(allocator, ident);
    defer words.deinit(allocator);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let w: usize = 0;
    while (w < words.items.len) {
        const word = words.items[w];
        if (w > 0) {
            switch (style) {
                .LowerSnakeCase, .UpperSnakeCase => try out.append(allocator, '_'),
                .LowerKebabCase, .UpperKebabCase => try out.append(allocator, '-'),
                .TitleCase, .TitleCaseHead, .TitleCaseUpper, .TitleCaseLower => try out.append(allocator, ' '),
                else => {},
            }
        }
        switch (style) {
            .LowerSnakeCase, .LowerKebabCase, .TitleCaseLower => try appendLower(allocator, &out, word),
            .UpperSnakeCase, .UpperKebabCase, .TitleCaseUpper => try appendUpper(allocator, &out, word),
            .UpperCamelCase, .TitleCase => try appendCapitalized(allocator, &out, word),
            .LowerCamelCase => {
                if (w == 0) {
                    try appendLower(allocator, &out, word);
                } else {
                    try appendCapitalized(allocator, &out, word);
                }
            },
            .TitleCaseHead => {
                if (w == 0) {
                    try appendCapitalized(allocator, &out, word);
                } else {
                    try appendLower(allocator, &out, word);
                }
            },
            else => try out.appendSlice(allocator, word),
        }
        w += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Match an input string against a list of enum variant names formatted with `style`, returning the matched index.
pub fn matchEnumVariant(
    allocator: std.mem.Allocator,
    input: []const u8,
    variants: []const []const u8,
    style: DisplayStyle,
): !(usize?) {
    let i: usize = 0;
    while (i < variants.len) {
        const formatted = try convertStyle(allocator, variants[i], style);
        defer { unsafe { allocator.free(formatted); } }
        if (std.mem.eql(u8, input, formatted)) return i;
        i += 1;
    }
    return null;
}

fn toLower(ch: u8): u8 {
    if (ch >= 'A' and ch <= 'Z') return ch + 32;
    return ch;
}

fn toUpper(ch: u8): u8 {
    if (ch >= 'a' and ch <= 'z') return ch - 32;
    return ch;
}

fn appendLower(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    let i: usize = 0;
    while (i < s.len) {
        try out.append(allocator, toLower(s[i]));
        i += 1;
    }
}

fn appendUpper(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    let i: usize = 0;
    while (i < s.len) {
        try out.append(allocator, toUpper(s[i]));
        i += 1;
    }
}

fn appendCapitalized(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    if (s.len == 0) return;
    try out.append(allocator, toUpper(s[0]));
    let i: usize = 1;
    while (i < s.len) {
        try out.append(allocator, toLower(s[i]));
        i += 1;
    }
}
