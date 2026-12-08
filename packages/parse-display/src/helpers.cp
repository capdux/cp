// Formatting specifiers, numeric/radix adapters, multi-variant enum parser, and `helpers` / `helpers_std`
// parity for `parse-display@0.11.0`.

const std = @import("std");
import * as style_mod from "./style.cp";
import * as rx from "./from_str_regex.cp";

/// Alignment mode parsed from a Rust format specifier (`<`, `^`, `>`).
pub enum Alignment {
    Default,
    Left,
    Center,
    Right,
}

/// Numeric / debug presentation mode parsed from a Rust format specifier (`x`, `X`, `b`, `o`, `?`, `e`, `E`).
pub enum Presentation {
    Display,
    Debug,
    LowerHex,
    UpperHex,
    Binary,
    Octal,
    LowerExp,
    UpperExp,
}

/// Parsed format specifier (e.g. `0>8x`, `^10`, `.2`, `#x`) from `{field:<spec>}`.
pub struct FormatSpec {
    pub fill: u8,
    pub alignment: Alignment,
    pub sign_plus: bool,
    pub alternate: bool,
    pub zero_pad: bool,
    pub width: usize?,
    pub precision: usize?,
    pub presentation: Presentation,

    pub static fn default(): FormatSpec {
        return FormatSpec{
            .fill = ' ',
            .alignment = Alignment.Default,
            .sign_plus = false,
            .alternate = false,
            .zero_pad = false,
            .width = null,
            .precision = null,
            .presentation = Presentation.Display,
        };
    }

    /// Parse a Rust-style format specification string (the substring after `:`).
    pub static fn parse(spec: []const u8): !FormatSpec {
        let out = FormatSpec.default();
        if (spec.len == 0) return out;

        let pos: usize = 0;

        // Optional `[fill]align`
        if (pos + 1 < spec.len and (spec[pos + 1] == '<' or spec[pos + 1] == '^' or spec[pos + 1] == '>')) {
            out.fill = spec[pos];
            out.alignment = parseAlignChar(spec[pos + 1]);
            pos += 2;
        } else if (pos < spec.len and (spec[pos] == '<' or spec[pos] == '^' or spec[pos] == '>')) {
            out.alignment = parseAlignChar(spec[pos]);
            pos += 1;
        }

        // Optional `+` sign
        if (pos < spec.len and spec[pos] == '+') {
            out.sign_plus = true;
            pos += 1;
        }

        // Optional `#` alternate form
        if (pos < spec.len and spec[pos] == '#') {
            out.alternate = true;
            pos += 1;
        }

        // Optional `0` zero-padding flag
        if (pos < spec.len and spec[pos] == '0') {
            out.zero_pad = true;
            out.fill = '0';
            if (out.alignment == Alignment.Default) out.alignment = Alignment.Right;
            pos += 1;
        }

        // Optional width digits
        const w_start = pos;
        while (pos < spec.len and spec[pos] >= '0' and spec[pos] <= '9') {
            pos += 1;
        }
        if (pos > w_start) {
            out.width = std.fmt.parseInt(usize, spec[w_start..pos], 10) catch return error.InvalidFormatWidth;
        }

        // Optional `.precision`
        if (pos < spec.len and spec[pos] == '.') {
            pos += 1;
            const p_start = pos;
            while (pos < spec.len and spec[pos] >= '0' and spec[pos] <= '9') {
                pos += 1;
            }
            if (pos > p_start) {
                out.precision = std.fmt.parseInt(usize, spec[p_start..pos], 10) catch return error.InvalidFormatPrecision;
            }
        }

        // Optional presentation character
        if (pos < spec.len) {
            out.presentation = switch (spec[pos]) {
                '?' => Presentation.Debug,
                'x' => Presentation.LowerHex,
                'X' => Presentation.UpperHex,
                'b' => Presentation.Binary,
                'o' => Presentation.Octal,
                'e' => Presentation.LowerExp,
                'E' => Presentation.UpperExp,
                else => return error.InvalidFormatPresentation,
            };
            pos += 1;
        }

        if (pos != spec.len) return error.TrailingFormatSpec;
        return out;
    }

    /// Apply width/fill/alignment padding to an already-formatted value string.
    pub fn applyPadding(allocator: std.mem.Allocator, value: []const u8): ![]u8 {
        const target_w = _.width orelse return allocator.dupe(u8, value);
        if (value.len >= target_w) return allocator.dupe(u8, value);

        const pad_total = target_w - value.len;
        let out = try allocator.alloc(u8, target_w);
        switch (_.alignment) {
            .Left, .Default => {
                @memcpy(out[0..value.len], value);
                @memset(out[value.len..], _.fill);
            },
            .Right => {
                @memset(out[0..pad_total], _.fill);
                @memcpy(out[pad_total..], value);
            },
            .Center => {
                const left_pad = pad_total / 2;
                @memset(out[0..left_pad], _.fill);
                @memcpy(out[left_pad .. left_pad + value.len], value);
                @memset(out[left_pad + value.len ..], _.fill);
            },
        }
        return out;
    }
}

fn parseAlignChar(ch: u8): Alignment {
    return switch (ch) {
        '<' => Alignment.Left,
        '^' => Alignment.Center,
        '>' => Alignment.Right,
        else => Alignment.Default,
    };
}

/// Format an unsigned 64-bit integer according to a `FormatSpec` (`x`, `X`, `b`, `o`, `#`, width/zero-pad).
pub fn formatU64WithSpec(allocator: std.mem.Allocator, value: u64, spec: FormatSpec): ![]u8 {
    const raw = switch (spec.presentation) {
        .LowerHex => if (spec.alternate)
            try std.fmt.allocPrint(allocator, "0x{x}", .{value})
        else
            try std.fmt.allocPrint(allocator, "{x}", .{value}),
        .UpperHex => if (spec.alternate)
            try std.fmt.allocPrint(allocator, "0x{X}", .{value})
        else
            try std.fmt.allocPrint(allocator, "{X}", .{value}),
        .Binary => if (spec.alternate)
            try std.fmt.allocPrint(allocator, "0b{b}", .{value})
        else
            try std.fmt.allocPrint(allocator, "{b}", .{value}),
        .Octal => if (spec.alternate)
            try std.fmt.allocPrint(allocator, "0o{o}", .{value})
        else
            try std.fmt.allocPrint(allocator, "{o}", .{value}),
        else => if (spec.sign_plus)
            try std.fmt.allocPrint(allocator, "+{d}", .{value})
        else
            try std.fmt.allocPrint(allocator, "{d}", .{value}),
    };
    defer allocator.free(raw);
    return spec.applyPadding(allocator, raw);
}

/// Format a signed 64-bit integer according to a `FormatSpec`.
pub fn formatI64WithSpec(allocator: std.mem.Allocator, value: i64, spec: FormatSpec): ![]u8 {
    const raw = if (spec.sign_plus and value >= 0)
        try std.fmt.allocPrint(allocator, "+{d}", .{value})
    else
        try std.fmt.allocPrint(allocator, "{d}", .{value});
    defer allocator.free(raw);
    return spec.applyPadding(allocator, raw);
}

/// Format a string slice with optional `Debug` quoting (`{:?}`) and width/alignment padding.
pub fn formatStrWithSpec(allocator: std.mem.Allocator, value: []const u8, spec: FormatSpec): ![]u8 {
    if (spec.presentation == Presentation.Debug) {
        const quoted = try std.fmt.allocPrint(allocator, "\"{s}\"", .{value});
        defer allocator.free(quoted);
        return spec.applyPadding(allocator, quoted);
    }
    return spec.applyPadding(allocator, value);
}

/// Parse an integer string in base 10, 16 (`0x`), 8 (`0o`), or 2 (`0b`) matching `FormatSpec.presentation`.
pub fn parseU64WithSpec(input: []const u8, spec: FormatSpec): !u64 {
    const s = std.mem.trim(u8, input, " \t");
    if (s.len == 0) return error.EmptyInput;
    return switch (spec.presentation) {
        .LowerHex, .UpperHex => blk: {
            const body = if (std.mem.startsWith(u8, s, "0x") or std.mem.startsWith(u8, s, "0X")) s[2..] else s;
            break :blk std.fmt.parseInt(u64, body, 16) catch return error.InvalidHexInt;
        },
        .Binary => blk: {
            const body = if (std.mem.startsWith(u8, s, "0b") or std.mem.startsWith(u8, s, "0B")) s[2..] else s;
            break :blk std.fmt.parseInt(u64, body, 2) catch return error.InvalidBinaryInt;
        },
        .Octal => blk: {
            const body = if (std.mem.startsWith(u8, s, "0o") or std.mem.startsWith(u8, s, "0O")) s[2..] else s;
            break :blk std.fmt.parseInt(u64, body, 8) catch return error.InvalidOctalInt;
        },
        else => std.fmt.parseInt(u64, s, 10) catch return error.InvalidDecimalInt,
    };
}

/// Descriptor for one enum variant in a `MultiVariantTable` (mirrors `#[derive(Display, FromStr)]` on enums).
pub struct VariantDescriptor {
    pub raw_name: []const u8,
    pub custom_display: ([]const u8)?,
    pub ignored: bool,

    pub static fn init(raw_name: []const u8): VariantDescriptor {
        return VariantDescriptor{
            .raw_name = raw_name,
            .custom_display = null,
            .ignored = false,
        };
    }

    pub static fn withCustom(raw_name: []const u8, display_str: []const u8): VariantDescriptor {
        return VariantDescriptor{
            .raw_name = raw_name,
            .custom_display = display_str,
            .ignored = false,
        };
    }

    pub fn withIgnored(flag: bool): VariantDescriptor {
        return VariantDescriptor{
            .raw_name = _.raw_name,
            .custom_display = _.custom_display,
            .ignored = flag,
        };
    }
}

/// Runtime enum table supporting `#[display(style = "...")]`, per-variant overrides, and `#[from_str(ignore)]`.
pub struct EnumFormatTable {
    pub style: style_mod.DisplayStyle,
    pub variants: []const VariantDescriptor,

    pub static fn init(style: style_mod.DisplayStyle, variants: []const VariantDescriptor): EnumFormatTable {
        return EnumFormatTable{ .style = style, .variants = variants };
    }

    /// Format the variant at `index` according to its override or the table's `DisplayStyle`.
    pub fn formatVariant(allocator: std.mem.Allocator, index: usize): ![]u8 {
        if (index >= _.variants.len) return error.VariantIndexOutOfBounds;
        const v = _.variants[index];
        if (custom := v.custom_display) {
            return allocator.dupe(u8, custom);
        }
        return style_mod.convertStyle(allocator, v.raw_name, _.style);
    }

    /// Parse `input` into the matching variant index (skipping any `ignored` variants).
    pub fn parseVariant(allocator: std.mem.Allocator, input: []const u8): !(usize?) {
        let i: usize = 0;
        while (i < _.variants.len) {
            if (!_.variants[i].ignored) {
                const expected = try _.formatVariant(allocator, i);
                defer allocator.free(expected);
                if (std.mem.eql(u8, input, expected)) return i;
            }
            i += 1;
        }
        return null;
    }

    /// Build a combined alternation regex `^(v1|v2|...)$` covering all non-ignored variants.
    pub fn buildAlternationRegex(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "^(?:");
        let emitted: usize = 0;
        let i: usize = 0;
        while (i < _.variants.len) {
            if (!_.variants[i].ignored) {
                if (emitted > 0) try out.append(allocator, '|');
                const label = try _.formatVariant(allocator, i);
                defer allocator.free(label);
                const esc = try rx.escapeRegexLiteral(allocator, label);
                defer allocator.free(esc);
                try out.appendSlice(allocator, esc);
                emitted += 1;
            }
            i += 1;
        }
        try out.appendSlice(allocator, ")$");
        return out.toOwnedSlice(allocator);
    }
}

/// Trim optional surrounding double quotes and unescape `\"` and `\\` (for `{:?}` parsing).
pub fn unquoteDebugString(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    if (raw.len < 2 or raw[0] != '"' or raw[raw.len - 1] != '"') return error.ExpectedQuotedString;
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 1;
    const end = raw.len - 1;
    while (i < end) {
        if (raw[i] == '\\' and i + 1 < end) {
            const next_c = raw[i + 1];
            switch (next_c) {
                'n' => try out.append(allocator, '\n'),
                'r' => try out.append(allocator, '\r'),
                't' => try out.append(allocator, '\t'),
                '"' => try out.append(allocator, '"'),
                '\\' => try out.append(allocator, '\\'),
                else => try out.append(allocator, next_c),
            }
            i += 2;
        } else {
            try out.append(allocator, raw[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Join a slice of formatted strings with `sep` (useful for custom `#[display(with = ...)]` collection formatters).
pub fn joinWithSeparator(allocator: std.mem.Allocator, items: []const []const u8, sep: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < items.len) {
        if (i > 0) try out.appendSlice(allocator, sep);
        try out.appendSlice(allocator, items[i]);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Split `input` by `sep` into a list of slices (complement of `joinWithSeparator`).
pub fn splitBySeparator(allocator: std.mem.Allocator, input: []const u8, sep: []const u8): !std.ArrayListUnmanaged([]const u8) {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer out.deinit(allocator);
    if (sep.len == 0) {
        try out.append(allocator, input);
        return out;
    }
    let pos: usize = 0;
    while (pos <= input.len) {
        if (found := std.mem.indexOfPos(u8, input, pos, sep)) {
            try out.append(allocator, input[pos..found]);
            pos = found + sep.len;
        } else {
            try out.append(allocator, input[pos..]);
            break;
        }
    }
    return out;
}

/// Validate that a parsed value satisfies a non-empty requirement (`IntoResult` helper for `Option` / `Result`).
pub fn requireNonEmpty(s: []const u8): ![]const u8 {
    if (s.len == 0) return error.EmptyFieldValue;
    return s;
}

/// Strip a required literal prefix from `input`, returning the remainder or `error.PrefixMismatch`.
pub fn stripRequiredPrefix(input: []const u8, prefix: []const u8): ![]const u8 {
    if (!std.mem.startsWith(u8, input, prefix)) return error.PrefixMismatch;
    return input[prefix.len..];
}

/// Strip a required literal suffix from `input`, returning the remainder or `error.SuffixMismatch`.
pub fn stripRequiredSuffix(input: []const u8, suffix: []const u8): ![]const u8 {
    if (!std.mem.endsWith(u8, input, suffix)) return error.SuffixMismatch;
    return input[0 .. input.len - suffix.len];
}

/// Parse an optional value wrapped in `Some(...)` / `None` notation (mirrors `#[display(opt)]` helper).
pub fn parseOptionText(input: []const u8): !(([]const u8)?) {
    const s = std.mem.trim(u8, input, " \t");
    if (std.mem.eql(u8, s, "None") or s.len == 0) return null;
    if (std.mem.startsWith(u8, s, "Some(") and s[s.len - 1] == ')') {
        return s[5 .. s.len - 1];
    }
    return s;
}

/// Format an optional value with fallback text when `null`.
pub fn formatOptionText(allocator: std.mem.Allocator, opt: ([]const u8)?, none_text: []const u8): ![]u8 {
    if (v := opt) return allocator.dupe(u8, v);
    return allocator.dupe(u8, none_text);
}

/// Check whether two `DisplayStyle` values are identical.
pub fn stylesEqual(a: style_mod.DisplayStyle, b: style_mod.DisplayStyle): bool {
    return a == b;
}

/// Return the number of placeholders expected by a raw format string without allocating a full `DisplayTemplate`.
pub fn countPlaceholdersQuick(fmt_str: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < fmt_str.len) {
        if (fmt_str[i] == '{') {
            if (i + 1 < fmt_str.len and fmt_str[i + 1] == '{') {
                i += 2;
                continue;
            }
            if (close_b := std.mem.indexOfScalarPos(u8, fmt_str, i + 1, '}')) {
                count += 1;
                i = close_b + 1;
                continue;
            }
        }
        i += 1;
    }
    return count;
}

/// Return true if a format string contains only escaped braces or literal text (no placeholders).
pub fn isPureLiteralTemplate(fmt_str: []const u8): bool {
    return countPlaceholdersQuick(fmt_str) == 0;
}

/// Build a comma-separated key=value debug representation from `bindings`.
pub fn formatKeyValueList(
    allocator: std.mem.Allocator,
    keys: []const []const u8,
    values: []const []const u8,
): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    const n = if (keys.len < values.len) keys.len else values.len;
    let i: usize = 0;
    while (i < n) {
        if (i > 0) try out.appendSlice(allocator, ", ");
        const pair = try std.fmt.allocPrint(allocator, "{s}={s}", .{ keys[i], values[i] });
        defer allocator.free(pair);
        try out.appendSlice(allocator, pair);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Validate that `input` contains only ASCII digits (helpful for `#[from_str(regex = "[0-9]+")]`).
pub fn isAllAsciiDigits(input: []const u8): bool {
    if (input.len == 0) return false;
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] < '0' or input[i] > '9') return false;
        i += 1;
    }
    return true;
}

/// Validate that `input` contains only ASCII hexadecimal digits.
pub fn isAllAsciiHex(input: []const u8): bool {
    if (input.len == 0) return false;
    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        const ok = (c >= '0' and c <= '9') or (c >= 'a' and c <= 'f') or (c >= 'A' and c <= 'F');
        if (!ok) return false;
        i += 1;
    }
    return true;
}
