// ASCII case conversions and identifier case-style transforms matching `const-str/__ctfe/ascii_case.rs` & `__proc/case.rs`.

const std = @import("std");
import {
    asciiToLower,
    asciiToUpper,
    isAsciiLowercase,
    isAsciiUppercase,
    isAsciiDigit,
    isAsciiAlphanumeric,
} from "./bytes.cp";

/// Case styles supported by `convertCase` (matching `const_str::convert_ascii_case!` and `convert_case!`).
pub enum CaseStyle {
    Lower,
    Upper,
    Camel,
    LowerCamel,
    UpperCamel,
    Pascal,
    Snake,
    ShoutySnake,
    Kebab,
    ShoutyKebab,
    Train,
    Title,
    Flat,
    UpperFlat,
    Ada,
    Cobol,
}

/// Converts all ASCII letters in `s` to lowercase.
pub fn toAsciiLowercase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    for (i of 0..s.len) out[i] = asciiToLower(s[i]);
    return out;
}

/// Converts all ASCII letters in `s` to uppercase.
pub fn toAsciiUppercase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    for (i of 0..s.len) out[i] = asciiToUpper(s[i]);
    return out;
}

/// Swaps ASCII uppercase and lowercase letters.
pub fn swapAsciiCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    for (i of 0..s.len) {
        const c = s[i];
        if (isAsciiLowercase(c)) {
            out[i] = asciiToUpper(c);
        } else if (isAsciiUppercase(c)) {
            out[i] = asciiToLower(c);
        } else {
            out[i] = c;
        }
    }
    return out;
}

/// Capitalizes the first ASCII letter and lowercases the rest.
pub fn capitalize(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    for (i of 0..s.len) {
        out[i] = if (i == 0) asciiToUpper(s[i]) else asciiToLower(s[i]);
    }
    return out;
}

/// Lowercases the first ASCII letter, keeping the rest unchanged.
pub fn decapitalize(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    @memcpy(out, s);
    if (out.len > 0) out[0] = asciiToLower(out[0]);
    return out;
}

/// Splits an identifier or phrase into word slices according to camelCase / acronym / delimiter boundaries.
pub fn splitCaseWords(allocator: std.mem.Allocator, s: []const u8): ([][]const u8)! {
    let words = std.ArrayList([]const u8).empty;
    errdefer words.deinit(allocator);

    let i: usize = 0;
    while (i < s.len) {
        while (i < s.len and !isAsciiAlphanumeric(s[i])) : (i += 1) {}
        if (i >= s.len) break;
        const start = i;
        i += 1;
        while (i < s.len and isAsciiAlphanumeric(s[i])) {
            const prev = s[i - 1];
            const curr = s[i];
            const has_next = (i + 1 < s.len) and isAsciiAlphanumeric(s[i + 1]);
            const next = if (has_next) s[i + 1] else @as(u8, 0);

            // Boundary: lower/digit -> Upper (e.g. fooBar, foo2Bar)
            if ((isAsciiLowercase(prev) or isAsciiDigit(prev)) and isAsciiUppercase(curr)) {
                break;
            }
            // Boundary: ACRONYM followed by Title word (e.g. HTTPServer -> HTTP | Server)
            if (isAsciiUppercase(prev) and isAsciiUppercase(curr) and has_next and isAsciiLowercase(next)) {
                break;
            }
            // Boundary: letter -> digit or digit -> lower
            if (isAsciiDigit(prev) and isAsciiLowercase(curr)) {
                break;
            }
            i += 1;
        }
        try words.append(allocator, s[start..i]);
    }
    return words.toOwnedSlice(allocator);
}

fn appendLowerWord(allocator: std.mem.Allocator, buf: *std.ArrayList(u8), w: []const u8): (void)! {
    for (c of w) try buf.append(allocator, asciiToLower(c));
}

fn appendUpperWord(allocator: std.mem.Allocator, buf: *std.ArrayList(u8), w: []const u8): (void)! {
    for (c of w) try buf.append(allocator, asciiToUpper(c));
}

fn appendTitleWord(allocator: std.mem.Allocator, buf: *std.ArrayList(u8), w: []const u8): (void)! {
    for (i of 0..w.len) {
        try buf.append(allocator, if (i == 0) asciiToUpper(w[i]) else asciiToLower(w[i]));
    }
}

/// Converts `s` to `lowerCamelCase`.
pub fn toLowerCamelCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    const words = try splitCaseWords(allocator, s);
    defer { unsafe { allocator.free(words); } }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (i of 0..words.len) {
        if (i == 0) {
            try appendLowerWord(allocator, &out, words[i]);
        } else {
            try appendTitleWord(allocator, &out, words[i]);
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Converts `s` to `UpperCamelCase` / `PascalCase`.
pub fn toUpperCamelCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    const words = try splitCaseWords(allocator, s);
    defer { unsafe { allocator.free(words); } }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (w of words) try appendTitleWord(allocator, &out, w);
    return out.toOwnedSlice(allocator);
}

/// Alias for `toUpperCamelCase`.
pub fn toPascalCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    return toUpperCamelCase(allocator, s);
}

/// Alias for `toLowerCamelCase`.
pub fn toCamelCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    return toLowerCamelCase(allocator, s);
}

/// Converts `s` to `snake_case`.
pub fn toSnakeCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    const words = try splitCaseWords(allocator, s);
    defer { unsafe { allocator.free(words); } }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (i of 0..words.len) {
        if (i > 0) try out.append(allocator, '_');
        try appendLowerWord(allocator, &out, words[i]);
    }
    return out.toOwnedSlice(allocator);
}

/// Converts `s` to `SHOUTY_SNAKE_CASE`.
pub fn toShoutySnakeCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    const words = try splitCaseWords(allocator, s);
    defer { unsafe { allocator.free(words); } }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (i of 0..words.len) {
        if (i > 0) try out.append(allocator, '_');
        try appendUpperWord(allocator, &out, words[i]);
    }
    return out.toOwnedSlice(allocator);
}

/// Converts `s` to `kebab-case`.
pub fn toKebabCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    const words = try splitCaseWords(allocator, s);
    defer { unsafe { allocator.free(words); } }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (i of 0..words.len) {
        if (i > 0) try out.append(allocator, '-');
        try appendLowerWord(allocator, &out, words[i]);
    }
    return out.toOwnedSlice(allocator);
}

/// Converts `s` to `SHOUTY-KEBAB-CASE` / `COBOL-CASE`.
pub fn toShoutyKebabCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    const words = try splitCaseWords(allocator, s);
    defer { unsafe { allocator.free(words); } }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (i of 0..words.len) {
        if (i > 0) try out.append(allocator, '-');
        try appendUpperWord(allocator, &out, words[i]);
    }
    return out.toOwnedSlice(allocator);
}

/// Converts `s` to `Train-Case`.
pub fn toTrainCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    const words = try splitCaseWords(allocator, s);
    defer { unsafe { allocator.free(words); } }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (i of 0..words.len) {
        if (i > 0) try out.append(allocator, '-');
        try appendTitleWord(allocator, &out, words[i]);
    }
    return out.toOwnedSlice(allocator);
}

/// Converts `s` to `Title Case`.
pub fn toTitleCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    const words = try splitCaseWords(allocator, s);
    defer { unsafe { allocator.free(words); } }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (i of 0..words.len) {
        if (i > 0) try out.append(allocator, ' ');
        try appendTitleWord(allocator, &out, words[i]);
    }
    return out.toOwnedSlice(allocator);
}

/// Converts `s` to `Ada_Case`.
pub fn toAdaCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    const words = try splitCaseWords(allocator, s);
    defer { unsafe { allocator.free(words); } }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (i of 0..words.len) {
        if (i > 0) try out.append(allocator, '_');
        try appendTitleWord(allocator, &out, words[i]);
    }
    return out.toOwnedSlice(allocator);
}

/// Converts `s` to `flatcase` (no delimiters, all lowercase).
pub fn toFlatCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    const words = try splitCaseWords(allocator, s);
    defer { unsafe { allocator.free(words); } }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (w of words) try appendLowerWord(allocator, &out, w);
    return out.toOwnedSlice(allocator);
}

/// Converts `s` to `UPPERFLATCASE` (no delimiters, all uppercase).
pub fn toUpperFlatCase(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    const words = try splitCaseWords(allocator, s);
    defer { unsafe { allocator.free(words); } }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (w of words) try appendUpperWord(allocator, &out, w);
    return out.toOwnedSlice(allocator);
}

/// Dispatches conversion to any `CaseStyle`.
pub fn convertCase(allocator: std.mem.Allocator, s: []const u8, style: CaseStyle): ([]u8)! {
    return switch (style) {
        .Lower => toAsciiLowercase(allocator, s),
        .Upper => toAsciiUppercase(allocator, s),
        .Camel, .LowerCamel => toLowerCamelCase(allocator, s),
        .UpperCamel, .Pascal => toUpperCamelCase(allocator, s),
        .Snake => toSnakeCase(allocator, s),
        .ShoutySnake => toShoutySnakeCase(allocator, s),
        .Kebab => toKebabCase(allocator, s),
        .ShoutyKebab, .Cobol => toShoutyKebabCase(allocator, s),
        .Train => toTrainCase(allocator, s),
        .Title => toTitleCase(allocator, s),
        .Flat => toFlatCase(allocator, s),
        .UpperFlat => toUpperFlatCase(allocator, s),
        .Ada => toAdaCase(allocator, s),
    };
}
