// Core interpolation engine: format, writeTo, formatSlice, :i iter, and pre-parsed Template.
const std = @import("std");
import { ErrorDetail, InterpolatorError, ParseError, Trait, recordDetail } from "./error.cp";
import { Context, Entry, Formattable } from "./formattable.cp";
import { Count, FormatParser, FormatSegment, FormatSpec, IterSpec, Placeholder } from "./parser.cp";
import { ResolvedSpec, formatDebug, formatDisplay } from "./fmt_display.cp";
import {
    formatBinary,
    formatLowerExp,
    formatLowerHex,
    formatOctal,
    formatPointer,
    formatUpperExp,
    formatUpperHex,
} from "./fmt_number.cp";

/// Runtime version of `format!`: interpolates `fmt_str` using `context` and returns an owned string.
pub fn format(allocator: std.mem.Allocator, fmt_str: []const u8, context: *Context): ([]u8)! {
    return formatWithDetails(allocator, fmt_str, context, null);
}

/// Like `format()`, but also populates `detail_out` on error with exact byte offsets and cause.
pub fn formatWithDetails(
    allocator: std.mem.Allocator,
    fmt_str: []const u8,
    context: *Context,
    detail_out: (*ErrorDetail)?,
): ([]u8)! {
    let out = try std.ArrayList(u8).initCapacity(allocator, fmt_str.len);
    errdefer out.deinit(allocator);
    try writeToWithDetails(allocator, &out, fmt_str, context, detail_out);
    return out.toOwnedSlice(allocator);
}

/// Writes the interpolated output of `fmt_str` directly into `out`.
pub fn writeTo(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    fmt_str: []const u8,
    context: *Context,
)! {
    return writeToWithDetails(allocator, out, fmt_str, context, null);
}

/// Convenience helper for formatting with an inline slice of named `Entry` pairs.
pub fn formatEntries(
    allocator: std.mem.Allocator,
    fmt_str: []const u8,
    entries: []const Entry,
): ([]u8)! {
    let ctx = try Context.fromEntries(allocator, entries);
    defer ctx.deinit(allocator);
    return format(allocator, fmt_str, &ctx);
}

/// Convenience helper for formatting with positional `Formattable` arguments (`{}`, `{0}`, `{1}`).
pub fn formatPositional(
    allocator: std.mem.Allocator,
    fmt_str: []const u8,
    items: []const Formattable,
): ([]u8)! {
    let ctx = try Context.fromPositional(allocator, items);
    defer ctx.deinit(allocator);
    return format(allocator, fmt_str, &ctx);
}

/// Core streaming interpolation loop with optional error detail reporting.
pub fn writeToWithDetails(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    fmt_str: []const u8,
    context: *Context,
    detail_out: (*ErrorDetail)?,
)! {
    let parser = FormatParser.init(fmt_str);
    let auto_pos: usize = 0;

    while (!parser.isEof()) {
        const b = parser.src[parser.pos];
        if (b == '{') {
            if (parser.peekAt(1) != null and parser.peekAt(1).? == '{') {
                try out.append(allocator, '{');
                parser.step(2);
                continue;
            }
            const brace_start = parser.pos;
            parser.step(1);
            const ph = try parser.parsePlaceholder(brace_start, detail_out);
            try renderPlaceholder(allocator, out, ph, context, &auto_pos, detail_out);
        } else if (b == '}') {
            if (parser.peekAt(1) != null and parser.peekAt(1).? == '}') {
                try out.append(allocator, '}');
                parser.step(2);
                continue;
            }
            const pe = ParseError.unmatchedClosingBrace(parser.pos);
            recordDetail(detail_out, ErrorDetail { .parse = pe });
            return pe.toError();
        } else {
            // Fast scan literal run until next '{' or '}'
            const lit_start = parser.pos;
            while (!parser.isEof() and parser.src[parser.pos] != '{' and parser.src[parser.pos] != '}') {
                parser.pos += 1;
            }
            try out.appendSlice(allocator, parser.src[lit_start..parser.pos]);
        }
    }
}

fn resolveCount(
    count: Count,
    context: *Context,
    auto_pos: *usize,
    start_idx: usize,
    detail_out: (*ErrorDetail)?,
): (usize?)! {
    return switch (count) {
        .none => null,
        .literal => |v| v,
        .param => |name| {
            const val = context.get(name) orelse {
                recordDetail(detail_out, ErrorDetail {
                    .missing_value = .{ .ident = name, .index = start_idx },
                });
                return error.MissingValue;
            };
            return val.asUsize() orelse error.InvalidParamType;
        },
        .star => {
            const idx = auto_pos.*;
            auto_pos.* += 1;
            const val = context.getPositional(idx) orelse {
                recordDetail(detail_out, ErrorDetail {
                    .missing_value = .{ .ident = "*", .index = start_idx },
                });
                return error.MissingValue;
            };
            return val.asUsize() orelse error.InvalidParamType;
        },
    };
}

fn renderPlaceholder(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    ph: Placeholder,
    context: *Context,
    auto_pos: *usize,
    detail_out: (*ErrorDetail)?,
)! {
    // Resolve precision '*' before value lookup (matches Rust std::fmt argument ordering)
    const resolved_prec = try resolveCount(ph.spec.precision, context, auto_pos, ph.start_idx, detail_out);
    const resolved_width = try resolveCount(ph.spec.width, context, auto_pos, ph.start_idx, detail_out);

    let value: Formattable = undefined;
    if (ph.ident.len == 0) {
        if (cur := context.iter_current) {
            value = cur;
        } else {
            const idx = auto_pos.*;
            auto_pos.* += 1;
            value = context.getPositional(idx) orelse {
                recordDetail(detail_out, ErrorDetail {
                    .missing_value = .{ .ident = "", .index = ph.start_idx },
                });
                return error.MissingValue;
            };
        }
    } else {
        value = context.get(ph.ident) orelse {
            recordDetail(detail_out, ErrorDetail {
                .missing_value = .{ .ident = ph.ident, .index = ph.start_idx },
            });
            return error.MissingValue;
        };
    }

    const rspec = ResolvedSpec {
        fill: ph.spec.fill orelse ' ',
        alignment: ph.spec.alignment,
        sign: ph.spec.sign,
        alternate: ph.spec.alternate,
        zero_pad: ph.spec.zero_pad,
        width: resolved_width,
        precision: resolved_prec,
        start_idx: ph.start_idx,
    };

    switch (ph.spec.trait_spec) {
        .display => try formatDisplay(allocator, out, value, rspec, detail_out),
        .question => try formatDebug(allocator, out, value, rspec, .none, detail_out),
        .lower_hex_question => try formatDebug(allocator, out, value, rspec, .lower, detail_out),
        .upper_hex_question => try formatDebug(allocator, out, value, rspec, .upper, detail_out),
        .binary => try formatBinary(allocator, out, value, rspec, detail_out),
        .octal => try formatOctal(allocator, out, value, rspec, detail_out),
        .lower_hex => try formatLowerHex(allocator, out, value, rspec, detail_out),
        .upper_hex => try formatUpperHex(allocator, out, value, rspec, detail_out),
        .lower_exp => try formatLowerExp(allocator, out, value, rspec, detail_out),
        .upper_exp => try formatUpperExp(allocator, out, value, rspec, detail_out),
        .pointer => try formatPointer(allocator, out, value, rspec, detail_out),
        .iter => |iter_spec| try formatIter(allocator, out, value, iter_spec, ph.start_idx, context, detail_out),
    }
}

fn formatIter(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    value: Formattable,
    iter_spec: IterSpec,
    start_idx: usize,
    context: *Context,
    detail_out: (*ErrorDetail)?,
)! {
    const items = value.asList() orelse {
        recordDetail(detail_out, ErrorDetail {
            .missing_trait_impl = .{ .trait = .iter, .index = start_idx },
        });
        return error.MissingTraitImpl;
    };

    let lo: usize = 0;
    let hi: usize = items.len;
    if (r := iter_spec.range) {
        const bounds = r.resolveBounds(items.len);
        lo = bounds.lo;
        hi = bounds.hi;
    }

    const elem_fmt = iter_spec.fmt_str orelse "{}";
    const join_str = iter_spec.join_str orelse "";
    const saved_cur = context.iter_current;
    defer context.iter_current = saved_cur;

    let idx = lo;
    while (idx < hi) {
        if (idx > lo and join_str.len > 0) {
            try out.appendSlice(allocator, join_str);
        }
        context.iter_current = items[idx];
        let sub_detail: ErrorDetail? = null;
        writeToWithDetails(allocator, out, elem_fmt, context, &sub_detail) catch |e| {
            if (sd := sub_detail) {
                recordDetail(detail_out, sd.addIdx(iter_spec.fmt_offset));
            }
            return e;
        };
        idx += 1;
    }
}

/// Pre-parsed reusable format template for repeated interpolation without re-parsing.
pub struct Template {
    pub segments: std.ArrayList(FormatSegment),
    pub source: []const u8,

    pub static fn compile(allocator: std.mem.Allocator, fmt_str: []const u8, detail_out: (*ErrorDetail)?): Template! {
        let segs = std.ArrayList(FormatSegment).empty;
        errdefer segs.deinit(allocator);

        let parser = FormatParser.init(fmt_str);
        while (!parser.isEof()) {
            const b = parser.src[parser.pos];
            if (b == '{') {
                if (parser.peekAt(1) != null and parser.peekAt(1).? == '{') {
                    try segs.append(allocator, FormatSegment { .literal = "{" });
                    parser.step(2);
                    continue;
                }
                const brace_start = parser.pos;
                parser.step(1);
                const ph = try parser.parsePlaceholder(brace_start, detail_out);
                try segs.append(allocator, FormatSegment { .placeholder = ph });
            } else if (b == '}') {
                if (parser.peekAt(1) != null and parser.peekAt(1).? == '}') {
                    try segs.append(allocator, FormatSegment { .literal = "}" });
                    parser.step(2);
                    continue;
                }
                const pe = ParseError.unmatchedClosingBrace(parser.pos);
                recordDetail(detail_out, ErrorDetail { .parse = pe });
                return pe.toError();
            } else {
                const lit_start = parser.pos;
                while (!parser.isEof() and parser.src[parser.pos] != '{' and parser.src[parser.pos] != '}') {
                    parser.pos += 1;
                }
                try segs.append(allocator, FormatSegment { .literal = parser.src[lit_start..parser.pos] });
            }
        }

        return Template {
            segments: segs,
            source: fmt_str,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.segments.deinit(allocator);
    }

    pub fn placeholderCount(): usize {
        let n: usize = 0;
        for (i of 0.._.segments.items.len) {
            switch (_.segments.items[i]) {
                .placeholder => n += 1,
                .literal => {},
            }
        }
        return n;
    }

    /// Collects all named/positional identifier keys referenced by placeholders in this template.
    pub fn referencedKeys(allocator: std.mem.Allocator): ([][]const u8)! {
        let keys = std.ArrayList([]const u8).empty;
        errdefer keys.deinit(allocator);
        for (i of 0.._.segments.items.len) {
            switch (_.segments.items[i]) {
                .placeholder => |ph| {
                    if (ph.ident.len > 0) {
                        try keys.append(allocator, ph.ident);
                    }
                },
                .literal => {},
            }
        }
        return keys.toOwnedSlice(allocator);
    }

    /// Renders this pre-parsed template against `context`.
    pub fn render(allocator: std.mem.Allocator, context: *Context, detail_out: (*ErrorDetail)?): ([]u8)! {
        let out = try std.ArrayList(u8).initCapacity(allocator, _.source.len);
        errdefer out.deinit(allocator);
        let auto_pos: usize = 0;
        for (i of 0.._.segments.items.len) {
            switch (_.segments.items[i]) {
                .literal => |lit| try out.appendSlice(allocator, lit),
                .placeholder => |ph| try renderPlaceholder(allocator, &out, ph, context, &auto_pos, detail_out),
            }
        }
        return out.toOwnedSlice(allocator);
    }
}
