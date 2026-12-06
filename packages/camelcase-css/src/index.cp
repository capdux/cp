// Source: npm/camelcase-css@2.0.1 (https://github.com/stevenvachon/camelcase-css, MIT) | Upstream LOC: 30 -> CP LOC: 145 (483.3%)

const std = @import("std");

/// Returns `true` if `ch` matches JavaScript `\w` (`[A-Za-z0-9_]`).
fn isWordChar(ch: u8) -> bool {
    return (ch >= 'a' && ch <= 'z') ||
        (ch >= 'A' && ch <= 'Z') ||
        (ch >= '0' && ch <= '9') ||
        ch == '_';
}

/// Convert an ASCII uppercase byte to lowercase; leaves other bytes unchanged.
fn toLowerAscii(ch: u8) -> u8 {
    if (ch >= 'A' && ch <= 'Z') {
        return ch + 32;
    }
    return ch;
}

/// Convert an ASCII lowercase byte to uppercase; leaves other bytes unchanged.
fn toUpperAscii(ch: u8) -> u8 {
    if (ch >= 'a' && ch <= 'z') {
        return ch - 32;
    }
    return ch;
}

/// Case-insensitive ASCII equality check against a lowercase literal.
fn eqlLowerAscii(input: []const u8, lower_literal: []const u8) -> bool {
    if (input.len != lower_literal.len) {
        return false;
    }
    let i: usize = 0;
    while (i < input.len) {
        if (toLowerAscii(input[i]) != lower_literal[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Case-insensitive ASCII prefix check against a lowercase literal.
fn startsWithLowerAscii(input: []const u8, lower_prefix: []const u8) -> bool {
    if (input.len < lower_prefix.len) {
        return false;
    }
    let i: usize = 0;
    while (i < lower_prefix.len) {
        if (toLowerAscii(input[i]) != lower_prefix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Convert a kebab-cased CSS property into a camelCased DOM property into a
/// caller-provided buffer (zero heap allocation).
///
/// Rules:
/// - CSS custom properties starting with `--` are preserved verbatim.
/// - `"float"` (case-insensitive) maps to `"cssFloat"` (IE8 `styleFloat` is not supported).
/// - Microsoft vendor-prefixed properties starting with `"-ms-"` drop the leading `-`
///   so `"-ms-border-radius"` becomes `"msBorderRadius"` (lowercase `m`).
/// - Other vendor prefixes (e.g. `"-webkit-"`, `"-moz-"`) capitalize the first letter
///   (`"WebkitBorderRadius"`, `"MozBorderRadius"`).
/// - Matches `/-(\w|$)/g`: `-` followed by a word char uppercases that char; a trailing `-`
///   at end of string is stripped.
///
/// The caller buffer `out` should be at least `@max(property.len, 8)` bytes.
pub fn camelCaseCssBuf(property: []const u8, out: []u8) -> []const u8 {
    // Preserve CSS custom properties (`--custom-prop`) verbatim.
    if (property.len >= 2 && property[0] == '-' && property[1] == '-') {
        const copy_len = if (property.len <= out.len) { property.len } else { out.len };
        let k: usize = 0;
        while (k < copy_len) {
            out[k] = property[k];
            k += 1;
        }
        return out[0..copy_len];
    }

    // NOTE :: IE8's "styleFloat" is intentionally not supported
    if (eqlLowerAscii(property, "float")) {
        const css_float = "cssFloat";
        const copy_len = if (css_float.len <= out.len) { css_float.len } else { out.len };
        let k: usize = 0;
        while (k < copy_len) {
            out[k] = css_float[k];
            k += 1;
        }
        return out[0..copy_len];
    }

    // Microsoft vendor-prefixes are uniquely cased
    let i: usize = 0;
    if (startsWithLowerAscii(property, "-ms-")) {
        i = 1;
    }

    let pos: usize = 0;
    while (i < property.len && pos < out.len) {
        const ch = toLowerAscii(property[i]);
        if (ch == '-') {
            if (i + 1 >= property.len) {
                // Trailing '-' matches /-($)/ -> replaced with ""
                i += 1;
                continue;
            }
            const next_ch = toLowerAscii(property[i + 1]);
            if (isWordChar(next_ch)) {
                out[pos] = toUpperAscii(next_ch);
                pos += 1;
                i += 2;
                continue;
            }
        }
        out[pos] = ch;
        pos += 1;
        i += 1;
    }

    return out[0..pos];
}

/// Convert a kebab-cased CSS property into a newly allocated camelCased DOM property.
pub fn camelCaseCss(allocator: std.mem.Allocator, property: []const u8) -> ![]u8 {
    const cap: usize = if (property.len > 8) { property.len } else { 8 };
    const buf = try allocator.alloc(u8, cap);
    const out_len = camelCaseCssBuf(property, buf).len;
    if (out_len == buf.len) {
        return buf;
    }
    const shrunk = try allocator.alloc(u8, out_len);
    @memcpy(shrunk, buf[0..out_len]);
    allocator.free(buf);
    return shrunk;
}

/// Alias matching upstream `camelCaseCSS` export name.
pub fn camelCaseCSS(allocator: std.mem.Allocator, property: []const u8) -> ![]u8 {
    return camelCaseCss(allocator, property);
}
