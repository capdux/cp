// Fluent Context/List builders, FormatOptions feature-gating, fixed-buffer formatting, and syntax validation.
const std = @import("std");
import { ErrorDetail, InterpolatorError, ParseError, Trait, recordDetail } from "./error.cp";
import { Context, Entry, Formattable } from "./formattable.cp";
import { FormatParser, Placeholder, TraitSpec } from "./parser.cp";
import { formatWithDetails, writeToWithDetails } from "./engine.cp";

/// Feature and safety options controlling runtime interpolation (mirrors upstream Cargo feature flags).
pub struct FormatOptions {
    pub allow_fill: bool,
    pub allow_debug: bool,
    pub allow_number: bool,
    pub allow_pointer: bool,
    pub allow_iter: bool,
    pub max_output_bytes: usize?,
    pub max_iter_depth: usize,

    pub static fn allFeatures(): FormatOptions {
        return FormatOptions {
            allow_fill: true,
            allow_debug: true,
            allow_number: true,
            allow_pointer: true,
            allow_iter: true,
            max_output_bytes: null,
            max_iter_depth: 16,
        };
    }

    pub static fn displayOnly(): FormatOptions {
        return FormatOptions {
            allow_fill: false,
            allow_debug: false,
            allow_number: false,
            allow_pointer: false,
            allow_iter: false,
            max_output_bytes: null,
            max_iter_depth: 0,
        };
    }

    pub static fn strictStdFmt(): FormatOptions {
        return FormatOptions {
            allow_fill: false,
            allow_debug: true,
            allow_number: true,
            allow_pointer: true,
            allow_iter: true,
            max_output_bytes: null,
            max_iter_depth: 16,
        };
    }

    /// Validates whether a parsed `Placeholder` is permitted under these options.
    pub fn checkPlaceholder(ph: Placeholder, detail_out: (*ErrorDetail)?): InterpolatorError!void {
        if (!_.allow_fill and ph.spec.fill != null) {
            const pe = ParseError.unsupportedFill(ph.start_idx);
            recordDetail(detail_out, ErrorDetail { .parse = pe });
            return pe.toError();
        }
        switch (ph.spec.trait_spec) {
            .display => {},
            .question => {
                if (!_.allow_debug) {
                    recordDetail(detail_out, ErrorDetail {
                        .unsupported_option = .{ .option = "?", .feature = "debug", .index = ph.start_idx },
                    });
                    return error.UnsupportedOption;
                }
            },
            .lower_hex_question => {
                if (!_.allow_debug) {
                    recordDetail(detail_out, ErrorDetail {
                        .unsupported_option = .{ .option = "x?", .feature = "debug", .index = ph.start_idx },
                    });
                    return error.UnsupportedOption;
                }
            },
            .upper_hex_question => {
                if (!_.allow_debug) {
                    recordDetail(detail_out, ErrorDetail {
                        .unsupported_option = .{ .option = "X?", .feature = "debug", .index = ph.start_idx },
                    });
                    return error.UnsupportedOption;
                }
            },
            .octal => {
                if (!_.allow_number) {
                    recordDetail(detail_out, ErrorDetail {
                        .unsupported_option = .{ .option = "o", .feature = "number", .index = ph.start_idx },
                    });
                    return error.UnsupportedOption;
                }
            },
            .lower_hex => {
                if (!_.allow_number) {
                    recordDetail(detail_out, ErrorDetail {
                        .unsupported_option = .{ .option = "x", .feature = "number", .index = ph.start_idx },
                    });
                    return error.UnsupportedOption;
                }
            },
            .upper_hex => {
                if (!_.allow_number) {
                    recordDetail(detail_out, ErrorDetail {
                        .unsupported_option = .{ .option = "X", .feature = "number", .index = ph.start_idx },
                    });
                    return error.UnsupportedOption;
                }
            },
            .binary => {
                if (!_.allow_number) {
                    recordDetail(detail_out, ErrorDetail {
                        .unsupported_option = .{ .option = "b", .feature = "number", .index = ph.start_idx },
                    });
                    return error.UnsupportedOption;
                }
            },
            .lower_exp => {
                if (!_.allow_number) {
                    recordDetail(detail_out, ErrorDetail {
                        .unsupported_option = .{ .option = "e", .feature = "number", .index = ph.start_idx },
                    });
                    return error.UnsupportedOption;
                }
            },
            .upper_exp => {
                if (!_.allow_number) {
                    recordDetail(detail_out, ErrorDetail {
                        .unsupported_option = .{ .option = "E", .feature = "number", .index = ph.start_idx },
                    });
                    return error.UnsupportedOption;
                }
            },
            .pointer => {
                if (!_.allow_pointer) {
                    recordDetail(detail_out, ErrorDetail {
                        .unsupported_option = .{ .option = "p", .feature = "pointer", .index = ph.start_idx },
                    });
                    return error.UnsupportedOption;
                }
            },
            .iter => {
                if (!_.allow_iter) {
                    recordDetail(detail_out, ErrorDetail {
                        .unsupported_option = .{ .option = "i", .feature = "iter", .index = ph.start_idx },
                    });
                    return error.UnsupportedOption;
                }
            },
        }
    }
}

/// Validates format string syntax and feature gates without executing formatting.
pub fn validateFormatString(
    fmt_str: []const u8,
    options: FormatOptions,
    detail_out: (*ErrorDetail)?,
): InterpolatorError!void {
    let parser = FormatParser.init(fmt_str);
    parser.allow_fill = options.allow_fill;
    while (!parser.isEof()) {
        const b = parser.src[parser.pos];
        if (b == '{') {
            if (parser.peekAt(1) != null and parser.peekAt(1).? == '{') {
                parser.step(2);
                continue;
            }
            const brace_start = parser.pos;
            parser.step(1);
            const ph = try parser.parsePlaceholder(brace_start, detail_out);
            try options.checkPlaceholder(ph, detail_out);
        } else if (b == '}') {
            if (parser.peekAt(1) != null and parser.peekAt(1).? == '}') {
                parser.step(2);
                continue;
            }
            const pe = ParseError.unmatchedClosingBrace(parser.pos);
            recordDetail(detail_out, ErrorDetail { .parse = pe });
            return pe.toError();
        } else {
            parser.step(1);
        }
    }
}

/// Formats `fmt_str` with explicit `FormatOptions` feature-gate validation.
pub fn formatWithOptions(
    allocator: std.mem.Allocator,
    fmt_str: []const u8,
    context: *Context,
    options: FormatOptions,
    detail_out: (*ErrorDetail)?,
): ([]u8)! {
    try validateFormatString(fmt_str, options, detail_out);
    const result = try formatWithDetails(allocator, fmt_str, context, detail_out);
    if (limit := options.max_output_bytes) {
        if (result.len > limit) {
            allocator.free(result);
            return error.FmtError;
        }
    }
    return result;
}

/// Writes interpolated output followed by a trailing newline (`\n`), matching `iwriteln!`.
pub fn writeLineTo(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    fmt_str: []const u8,
    context: *Context,
)! {
    try writeToWithDetails(allocator, out, fmt_str, context, null);
    try out.append(allocator, '\n');
}

/// Formats `fmt_str` into a caller-provided fixed byte slice `buf`, returning the written sub-slice.
pub fn formatToBuf(
    allocator: std.mem.Allocator,
    buf: []u8,
    fmt_str: []const u8,
    context: *Context,
): ([]u8)! {
    const tmp = try formatWithDetails(allocator, fmt_str, context, null);
    defer allocator.free(tmp);
    if (tmp.len > buf.len) return error.FmtError;
    @memcpy(buf[0..tmp.len], tmp);
    return buf[0..tmp.len];
}

/// Fluent builder for constructing a `Context` with named and positional `Formattable` values.
pub struct ContextBuilder {
    pub ctx: Context,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): ContextBuilder {
        return ContextBuilder {
            ctx: Context.init(allocator),
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.ctx.deinit(_.allocator);
    }

    pub fn putStr(*_, key: []const u8, val: []const u8)! {
        try _.ctx.put(key, Formattable.fromStr(val));
    }

    pub fn putDisplay(*_, key: []const u8, val: []const u8)! {
        try _.ctx.put(key, Formattable.display(val));
    }

    pub fn putDebug(*_, key: []const u8, val: []const u8)! {
        try _.ctx.put(key, Formattable.debug(val));
    }

    pub fn putInt(*_, key: []const u8, val: i128)! {
        try _.ctx.put(key, Formattable.integer(val));
    }

    pub fn putUint(*_, key: []const u8, val: u128)! {
        try _.ctx.put(key, Formattable.unsignedInt(val));
    }

    pub fn putFloat(*_, key: []const u8, val: f64)! {
        try _.ctx.put(key, Formattable.fromFloat(val));
    }

    pub fn putBool(*_, key: []const u8, val: bool)! {
        try _.ctx.put(key, Formattable.fromBool(val));
    }

    pub fn putChar(*_, key: []const u8, cp: u21)! {
        try _.ctx.put(key, Formattable.fromChar(cp));
    }

    pub fn putPointer(*_, key: []const u8, addr: usize)! {
        try _.ctx.put(key, Formattable.fromPointer(addr));
    }

    pub fn putList(*_, key: []const u8, items: []const Formattable)! {
        try _.ctx.put(key, Formattable.iter(items));
    }

    pub fn pushStr(*_, val: []const u8)! {
        try _.ctx.push(_.allocator, Formattable.fromStr(val));
    }

    pub fn pushInt(*_, val: i128)! {
        try _.ctx.push(_.allocator, Formattable.integer(val));
    }

    pub fn pushUint(*_, val: u128)! {
        try _.ctx.push(_.allocator, Formattable.unsignedInt(val));
    }

    pub fn pushFloat(*_, val: f64)! {
        try _.ctx.push(_.allocator, Formattable.fromFloat(val));
    }

    pub fn pushBool(*_, val: bool)! {
        try _.ctx.push(_.allocator, Formattable.fromBool(val));
    }

    pub fn pushValue(*_, val: Formattable)! {
        try _.ctx.push(_.allocator, val);
    }

    pub fn format(*_, fmt_str: []const u8): ([]u8)! {
        return formatWithDetails(_.allocator, fmt_str, &_.ctx, null);
    }
}

/// Fluent builder for constructing a `[]Formattable` list suitable for `Formattable.iter(...)`.
pub struct ListBuilder {
    pub items: std.ArrayList(Formattable),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): ListBuilder {
        return ListBuilder {
            items: std.ArrayList(Formattable).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.items.deinit(_.allocator);
    }

    pub fn pushStr(*_, s: []const u8)! {
        try _.items.append(_.allocator, Formattable.fromStr(s));
    }

    pub fn pushInt(*_, v: i128)! {
        try _.items.append(_.allocator, Formattable.integer(v));
    }

    pub fn pushUint(*_, v: u128)! {
        try _.items.append(_.allocator, Formattable.unsignedInt(v));
    }

    pub fn pushFloat(*_, v: f64)! {
        try _.items.append(_.allocator, Formattable.fromFloat(v));
    }

    pub fn pushBool(*_, v: bool)! {
        try _.items.append(_.allocator, Formattable.fromBool(v));
    }

    pub fn push(*_, v: Formattable)! {
        try _.items.append(_.allocator, v);
    }

    pub fn asFormattable(): Formattable {
        return Formattable.iter(_.items.items);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }
}

/// Escapes all `{` and `}` in `text` to `{{` and `}}` so it can be embedded safely as a literal
/// inside an interpolator format string.
pub fn escapeBraces(allocator: std.mem.Allocator, text: []const u8): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.ensureTotalCapacity(allocator, text.len);
    for (i of 0..text.len) {
        const b = text[i];
        if (b == '{') {
            try out.appendSlice(allocator, "{{");
        } else if (b == '}') {
            try out.appendSlice(allocator, "}}");
        } else {
            try out.append(allocator, b);
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Unescapes `{{` -> `{` and `}}` -> `}` in a literal format fragment.
pub fn unescapeBraces(allocator: std.mem.Allocator, text: []const u8): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < text.len) {
        if (i + 1 < text.len and text[i] == '{' and text[i + 1] == '{') {
            try out.append(allocator, '{');
            i += 2;
        } else if (i + 1 < text.len and text[i] == '}' and text[i + 1] == '}') {
            try out.append(allocator, '}');
            i += 2;
        } else {
            try out.append(allocator, text[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Extracts all unique named identifier keys referenced in `fmt_str` (in first-seen order).
pub fn extractIdentifiers(allocator: std.mem.Allocator, fmt_str: []const u8): ([][]const u8)! {
    let keys = std.ArrayList([]const u8).empty;
    errdefer keys.deinit(allocator);
    let parser = FormatParser.init(fmt_str);

    while (!parser.isEof()) {
        const b = parser.src[parser.pos];
        if (b == '{') {
            if (parser.peekAt(1) != null and parser.peekAt(1).? == '{') {
                parser.step(2);
                continue;
            }
            const brace_start = parser.pos;
            parser.step(1);
            const ph = try parser.parsePlaceholder(brace_start, null);
            if (ph.ident.len > 0) {
                let seen = false;
                for (j of 0..keys.items.len) {
                    if (std.mem.eql(u8, keys.items[j], ph.ident)) {
                        seen = true;
                        break;
                    }
                }
                if (!seen) {
                    try keys.append(allocator, ph.ident);
                }
            }
        } else if (b == '}') {
            if (parser.peekAt(1) != null and parser.peekAt(1).? == '}') {
                parser.step(2);
                continue;
            }
            return error.UnmatchedClosingBrace;
        } else {
            parser.step(1);
        }
    }
    return keys.toOwnedSlice(allocator);
}

/// Formats `fmt_str` using a slice of string-to-string pairs (convenience for config/template maps).
pub fn formatStringPairs(
    allocator: std.mem.Allocator,
    fmt_str: []const u8,
    keys: []const []const u8,
    values: []const []const u8,
): ([]u8)! {
    let ctx = Context.init(allocator);
    defer ctx.deinit(allocator);
    const n = @min(keys.len, values.len);
    for (i of 0..n) {
        try ctx.put(keys[i], Formattable.fromStr(values[i]));
    }
    return formatWithDetails(allocator, fmt_str, &ctx, null);
}
