// Spec canonicalization, per-trait spec wrappers, and static template/context inspection.
const std = @import("std");
import { ErrorDetail, Trait, recordDetail } from "./error.cp";
import { Context, Formattable } from "./formattable.cp";
import { Alignment, Count, FormatSpec, IterRange, Placeholder, Sign, TraitSpec } from "./parser.cp";
import { ResolvedSpec, appendCodepoint, formatDebug, formatDisplay } from "./fmt_display.cp";
import {
    formatBinary,
    formatLowerExp,
    formatLowerHex,
    formatOctal,
    formatPointer,
    formatUpperExp,
    formatUpperHex,
} from "./fmt_number.cp";
import { Template } from "./engine.cp";

/// Compact bitflags summary of a `FormatSpec` (mirrors upstream `src/fmt/*.rs` flag matrix).
pub struct FormatFlags {
    pub alternate: bool,
    pub zero_pad: bool,
    pub sign_plus: bool,
    pub sign_minus: bool,
    pub align_left: bool,
    pub align_center: bool,
    pub align_right: bool,
    pub has_width: bool,
    pub has_precision: bool,

    pub static fn fromSpec(spec: FormatSpec): FormatFlags {
        return FormatFlags {
            alternate: spec.alternate,
            zero_pad: spec.zero_pad,
            sign_plus: spec.sign == .plus,
            sign_minus: spec.sign == .minus,
            align_left: spec.alignment == .left,
            align_center: spec.alignment == .center,
            align_right: spec.alignment == .right,
            has_width: spec.width.isSet(),
            has_precision: spec.precision.isSet(),
        };
    }

    pub fn isDefault(): bool {
        return !_.alternate and !_.zero_pad and !_.sign_plus and !_.sign_minus and
            !_.align_left and !_.align_center and !_.align_right and !_.has_width and !_.has_precision;
    }

    /// Encodes the 9 boolean flags into a compact 9-bit integer bitmask.
    pub fn toBitmask(): u16 {
        let mask: u16 = 0;
        if (_.alternate) mask |= (1 << 0);
        if (_.zero_pad) mask |= (1 << 1);
        if (_.sign_plus) mask |= (1 << 2);
        if (_.sign_minus) mask |= (1 << 3);
        if (_.align_left) mask |= (1 << 4);
        if (_.align_center) mask |= (1 << 5);
        if (_.align_right) mask |= (1 << 6);
        if (_.has_width) mask |= (1 << 7);
        if (_.has_precision) mask |= (1 << 8);
        return mask;
    }
}

/// Maps a parsed `TraitSpec` to its required `Trait` enum value.
pub fn traitForSpec(ts: TraitSpec): Trait {
    return switch (ts) {
        .display => .display,
        .question, .lower_hex_question, .upper_hex_question => .debug,
        .lower_hex => .lower_hex,
        .upper_hex => .upper_hex,
        .binary => .binary,
        .octal => .octal,
        .lower_exp => .lower_exp,
        .upper_exp => .upper_exp,
        .pointer => .pointer,
        .iter => .iter,
    };
}

/// Serializes a `Placeholder` back into canonical `{ident:spec}` Rust `std::fmt` notation.
pub fn describePlaceholder(allocator: std.mem.Allocator, ph: Placeholder): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '{');
    try out.appendSlice(allocator, ph.ident);

    const flags = FormatFlags.fromSpec(ph.spec);
    const is_plain_display = flags.isDefault() and switch (ph.spec.trait_spec) {
        .display => true,
        else => false,
    };

    if (!is_plain_display) {
        try out.append(allocator, ':');
        if (fill := ph.spec.fill) {
            try appendCodepoint(allocator, &out, fill);
        }
        switch (ph.spec.alignment) {
            .left => try out.append(allocator, '<'),
            .center => try out.append(allocator, '^'),
            .right => try out.append(allocator, '>'),
            .none => {},
        }
        switch (ph.spec.sign) {
            .plus => try out.append(allocator, '+'),
            .minus => try out.append(allocator, '-'),
            .none => {},
        }
        if (ph.spec.alternate) try out.append(allocator, '#');
        if (ph.spec.zero_pad) try out.append(allocator, '0');

        try appendCount(allocator, &out, ph.spec.width);
        if (ph.spec.precision.isSet()) {
            try out.append(allocator, '.');
            try appendCount(allocator, &out, ph.spec.precision);
        }

        switch (ph.spec.trait_spec) {
            .display => {},
            .question => try out.append(allocator, '?'),
            .lower_hex_question => try out.appendSlice(allocator, "x?"),
            .upper_hex_question => try out.appendSlice(allocator, "X?"),
            .lower_hex => try out.append(allocator, 'x'),
            .upper_hex => try out.append(allocator, 'X'),
            .binary => try out.append(allocator, 'b'),
            .octal => try out.append(allocator, 'o'),
            .lower_exp => try out.append(allocator, 'e'),
            .upper_exp => try out.append(allocator, 'E'),
            .pointer => try out.append(allocator, 'p'),
            .iter => |it| {
                try out.append(allocator, 'i');
                if (r := it.range) {
                    try appendIterRange(allocator, &out, r);
                }
                if (fs := it.fmt_str) {
                    try out.append(allocator, '(');
                    try out.appendSlice(allocator, fs);
                    try out.append(allocator, ')');
                }
                if (js := it.join_str) {
                    try out.append(allocator, '(');
                    try out.appendSlice(allocator, js);
                    try out.append(allocator, ')');
                }
            },
        }
    }
    try out.append(allocator, '}');
    return out.toOwnedSlice(allocator);
}

fn appendCount(allocator: std.mem.Allocator, out: *std.ArrayList(u8), c: Count)! {
    switch (c) {
        .none => {},
        .literal => |v| {
            let buf: [24]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "{d}", .{ v }) catch unreachable;
            try out.appendSlice(allocator, s);
        },
        .param => |name| {
            try out.appendSlice(allocator, name);
            try out.append(allocator, '$');
        },
        .star => try out.append(allocator, '*'),
    }
}

fn appendIterRange(allocator: std.mem.Allocator, out: *std.ArrayList(u8), r: IterRange)! {
    let buf: [24]u8 = undefined;
    if (s := r.start) {
        const ss = std.fmt.bufPrint(&buf, "{d}", .{ s }) catch unreachable;
        try out.appendSlice(allocator, ss);
    }
    if (r.start != null and r.end != null and r.inclusive and r.start.? == r.end.?) {
        return;
    }
    try out.appendSlice(allocator, "..");
    if (r.inclusive) try out.append(allocator, '=');
    if (e := r.end) {
        const es = std.fmt.bufPrint(&buf, "{d}", .{ e }) catch unreachable;
        try out.appendSlice(allocator, es);
    }
}

/// Requirement entry extracted from static template inspection.
pub struct PlaceholderRequirement {
    pub ident: []const u8,
    pub positional_index: usize?,
    pub required_trait: Trait,
    pub start_idx: usize,
}

/// Inspects a compiled `Template` and returns all placeholder variable & trait requirements.
pub fn inspectTemplate(allocator: std.mem.Allocator, tmpl: Template): ([]PlaceholderRequirement)! {
    let reqs = std.ArrayList(PlaceholderRequirement).empty;
    errdefer reqs.deinit(allocator);
    let auto_pos: usize = 0;

    for (i of 0..tmpl.segments.items.len) {
        switch (tmpl.segments.items[i]) {
            .literal => {},
            .placeholder => |ph| {
                let pos_idx: usize? = null;
                if (ph.ident.len == 0) {
                    pos_idx = auto_pos;
                    auto_pos += 1;
                }
                try reqs.append(allocator, PlaceholderRequirement {
                    .ident = ph.ident,
                    .positional_index = pos_idx,
                    .required_trait = traitForSpec(ph.spec.trait_spec),
                    .start_idx = ph.start_idx,
                });
            },
        }
    }
    return reqs.toOwnedSlice(allocator);
}

/// Pre-validates that `context` satisfies every placeholder value and trait required by `tmpl`.
pub fn checkContextForTemplate(
    allocator: std.mem.Allocator,
    tmpl: Template,
    context: *Context,
    detail_out: (*ErrorDetail)?,
)! {
    const reqs = try inspectTemplate(allocator, tmpl);
    defer { unsafe { allocator.free(reqs); } }

    for (i of 0..reqs.len) {
        const req = reqs[i];
        const val_opt: Formattable? = if (req.ident.len == 0)
            (if (pi := req.positional_index) context.getPositional(pi) else null)
        else
            context.get(req.ident);

        const val = val_opt orelse {
            recordDetail(detail_out, ErrorDetail {
                .missing_value = .{ .ident = req.ident, .index = req.start_idx },
            });
            return error.MissingValue;
        };
        if (!val.supportsTrait(req.required_trait)) {
            recordDetail(detail_out, ErrorDetail {
                .missing_trait_impl = .{ .trait = req.required_trait, .index = req.start_idx },
            });
            return error.MissingTraitImpl;
        }
    }
}

/// Convenience single-value formatters mirroring upstream `src/fmt/*.rs` entry points.
pub fn formatValueDisplay(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try formatDisplay(allocator, &out, value, spec, null);
    return out.toOwnedSlice(allocator);
}

pub fn formatValueDebug(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try formatDebug(allocator, &out, value, spec, .none, null);
    return out.toOwnedSlice(allocator);
}

pub fn formatValueLowerHexDebug(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try formatDebug(allocator, &out, value, spec, .lower, null);
    return out.toOwnedSlice(allocator);
}

pub fn formatValueUpperHexDebug(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try formatDebug(allocator, &out, value, spec, .upper, null);
    return out.toOwnedSlice(allocator);
}

pub fn formatValueBinary(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try formatBinary(allocator, &out, value, spec, null);
    return out.toOwnedSlice(allocator);
}

pub fn formatValueOctal(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try formatOctal(allocator, &out, value, spec, null);
    return out.toOwnedSlice(allocator);
}

pub fn formatValueLowerHex(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try formatLowerHex(allocator, &out, value, spec, null);
    return out.toOwnedSlice(allocator);
}

pub fn formatValueUpperHex(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try formatUpperHex(allocator, &out, value, spec, null);
    return out.toOwnedSlice(allocator);
}

pub fn formatValueLowerExp(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try formatLowerExp(allocator, &out, value, spec, null);
    return out.toOwnedSlice(allocator);
}

pub fn formatValueUpperExp(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try formatUpperExp(allocator, &out, value, spec, null);
    return out.toOwnedSlice(allocator);
}

pub fn formatValuePointer(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try formatPointer(allocator, &out, value, spec, null);
    return out.toOwnedSlice(allocator);
}
