// Source: crates.io/parse-display@0.11.0 (https://github.com/frozenlib/parse-display, MIT OR Apache-2.0) | Upstream LOC: 1484 -> CP LOC: 1205 (81.2%)
// Format-template `Display` & `FromStr` runtime engine with `ParseError`, `DisplayStyle`, `DisplayTemplate`, and `FromStrRegex`.

const std = @import("std");
import * as rx from "./from_str_regex.cp";
import * as style_mod from "./style.cp";
import * as helpers_mod from "./helpers.cp";

pub const Alignment = helpers_mod.Alignment;
pub const Presentation = helpers_mod.Presentation;
pub const FormatSpec = helpers_mod.FormatSpec;
pub const VariantDescriptor = helpers_mod.VariantDescriptor;
pub const EnumFormatTable = helpers_mod.EnumFormatTable;
pub const formatU64WithSpec = helpers_mod.formatU64WithSpec;
pub const formatI64WithSpec = helpers_mod.formatI64WithSpec;
pub const formatStrWithSpec = helpers_mod.formatStrWithSpec;
pub const parseU64WithSpec = helpers_mod.parseU64WithSpec;
pub const unquoteDebugString = helpers_mod.unquoteDebugString;
pub const joinWithSeparator = helpers_mod.joinWithSeparator;
pub const splitBySeparator = helpers_mod.splitBySeparator;
pub const requireNonEmpty = helpers_mod.requireNonEmpty;
pub const stripRequiredPrefix = helpers_mod.stripRequiredPrefix;
pub const stripRequiredSuffix = helpers_mod.stripRequiredSuffix;
pub const parseOptionText = helpers_mod.parseOptionText;
pub const formatOptionText = helpers_mod.formatOptionText;
pub const countPlaceholdersQuick = helpers_mod.countPlaceholdersQuick;
pub const isPureLiteralTemplate = helpers_mod.isPureLiteralTemplate;
pub const formatKeyValueList = helpers_mod.formatKeyValueList;
pub const isAllAsciiDigits = helpers_mod.isAllAsciiDigits;
pub const isAllAsciiHex = helpers_mod.isAllAsciiHex;

pub const ANY_REGEX = rx.ANY_REGEX;
pub const CHAR_REGEX = rx.CHAR_REGEX;
pub const BOOL_REGEX = rx.BOOL_REGEX;
pub const UINT_REGEX = rx.UINT_REGEX;
pub const SINT_REGEX = rx.SINT_REGEX;
pub const FLOAT_REGEX = rx.FLOAT_REGEX;
pub const IPV4_REGEX = rx.IPV4_REGEX;
pub const IPV6_REGEX = rx.IPV6_REGEX;
pub const IP_REGEX = rx.IP_REGEX;
pub const SOCKET_REGEX = rx.SOCKET_REGEX;
pub const fromStrRegex = rx.fromStrRegex;
pub const fromStrRegexByName = rx.fromStrRegexByName;
pub const escapeRegexLiteral = rx.escapeRegexLiteral;
pub const matchesTypePattern = rx.matchesTypePattern;
pub const RegexRegistry = rx.RegexRegistry;

pub const DisplayStyle = style_mod.DisplayStyle;
pub const splitIdentifierWords = style_mod.splitIdentifierWords;
pub const convertStyle = style_mod.convertStyle;
pub const matchEnumVariant = style_mod.matchEnumVariant;

/// Error type returned by `parse-display` parsers (mirrors upstream `ParseError`).
pub struct ParseError {
    pub message: []const u8,

    pub static fn init(): ParseError {
        return ParseError{ .message = "parse failed." };
    }

    pub static fn withMessage(msg: []const u8): ParseError {
        return ParseError{ .message = msg };
    }

    pub fn eql(other: ParseError): bool {
        return std.mem.eql(u8, _.message, other.message);
    }

    pub fn description(): []const u8 {
        return _.message;
    }
}

/// Segment inside a parsed `#[display("...")]` format template.
pub enum SegmentKind {
    Literal,
    Placeholder,
}

pub struct TemplateSegment {
    pub kind: SegmentKind,
    pub text: []const u8,
    pub format_spec: []const u8,

    pub static fn literal(s: []const u8): TemplateSegment {
        return TemplateSegment{ .kind = SegmentKind.Literal, .text = s, .format_spec = "" };
    }

    pub static fn placeholder(name: []const u8, spec: []const u8): TemplateSegment {
        return TemplateSegment{ .kind = SegmentKind.Placeholder, .text = name, .format_spec = spec };
    }

    pub fn isLiteral(): bool {
        return _.kind == SegmentKind.Literal;
    }

    pub fn isPlaceholder(): bool {
        return _.kind == SegmentKind.Placeholder;
    }
}

/// Field name/value pair used for rendering or returned by template parsing.
pub struct FieldBinding {
    pub name: []const u8,
    pub value: []const u8,

    pub static fn init(name: []const u8, value: []const u8): FieldBinding {
        return FieldBinding{ .name = name, .value = value };
    }
}

/// Parsed `#[display("{a}-{b}")]` format template supporting bidirectional render (`Display`) and parse (`FromStr`).
pub struct DisplayTemplate {
    pub segments: std.ArrayListUnmanaged(TemplateSegment),
    pub literal_storage: std.ArrayListUnmanaged([]u8),

    pub static fn parse(allocator: std.mem.Allocator, fmt_str: []const u8): !DisplayTemplate {
        let segs: std.ArrayListUnmanaged(TemplateSegment) = .empty;
        errdefer segs.deinit(allocator);
        let storage: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < storage.items.len) {
                allocator.free(storage.items[k]);
                k += 1;
            }
            storage.deinit(allocator);
        }

        let lit_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer lit_buf.deinit(allocator);

        let i: usize = 0;
        while (i < fmt_str.len) {
            const ch = fmt_str[i];
            if (ch == '{') {
                if (i + 1 < fmt_str.len and fmt_str[i + 1] == '{') {
                    try lit_buf.append(allocator, '{');
                    i += 2;
                    continue;
                }
                if (lit_buf.items.len > 0) {
                    const owned = try allocator.dupe(u8, lit_buf.items);
                    try storage.append(allocator, owned);
                    try segs.append(allocator, TemplateSegment.literal(owned));
                    lit_buf.clearRetainingCapacity();
                }
                const close_b = std.mem.indexOfScalarPos(u8, fmt_str, i + 1, '}') orelse return error.UnclosedPlaceholder;
                const inner = fmt_str[i + 1 .. close_b];
                if (colon := std.mem.indexOfScalar(u8, inner, ':')) {
                    try segs.append(allocator, TemplateSegment.placeholder(inner[0..colon], inner[colon + 1 ..]));
                } else {
                    try segs.append(allocator, TemplateSegment.placeholder(inner, ""));
                }
                i = close_b + 1;
                continue;
            }
            if (ch == '}') {
                if (i + 1 < fmt_str.len and fmt_str[i + 1] == '}') {
                    try lit_buf.append(allocator, '}');
                    i += 2;
                    continue;
                }
                return error.UnmatchedClosingBrace;
            }
            try lit_buf.append(allocator, ch);
            i += 1;
        }

        if (lit_buf.items.len > 0) {
            const owned = try allocator.dupe(u8, lit_buf.items);
            try storage.append(allocator, owned);
            try segs.append(allocator, TemplateSegment.literal(owned));
        }

        return DisplayTemplate{
            .segments = segs,
            .literal_storage = storage,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.literal_storage.items.len) {
            allocator.free(_.literal_storage.items[i]);
            i += 1;
        }
        _.literal_storage.deinit(allocator);
        _.segments.deinit(allocator);
    }

    /// Count placeholder segments in this template.
    pub fn placeholderCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.segments.items.len) {
            if (_.segments.items[i].isPlaceholder()) n += 1;
            i += 1;
        }
        return n;
    }

    /// Render the template using `bindings` (`{name}` or positional `{0}` / `{}`).
    pub fn render(allocator: std.mem.Allocator, bindings: []const FieldBinding): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);

        let pos_idx: usize = 0;
        let i: usize = 0;
        while (i < _.segments.items.len) {
            const seg = _.segments.items[i];
            if (seg.isLiteral()) {
                try out.appendSlice(allocator, seg.text);
            } else {
                const val = lookupBinding(bindings, seg.text, pos_idx) orelse return error.MissingPlaceholderValue;
                try out.appendSlice(allocator, val);
                pos_idx += 1;
            }
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    /// Parse `input` against this template and extract all placeholder field bindings.
    pub fn parseInput(allocator: std.mem.Allocator, input: []const u8): !std.ArrayListUnmanaged(FieldBinding) {
        let out: std.ArrayListUnmanaged(FieldBinding) = .empty;
        errdefer out.deinit(allocator);

        const segs = _.segments.items;
        let pos: usize = 0;
        let i: usize = 0;
        while (i < segs.len) {
            const seg = segs[i];
            if (seg.isLiteral()) {
                if (!std.mem.startsWith(u8, input[pos..], seg.text)) {
                    return error.TemplateMismatch;
                }
                pos += seg.text.len;
            } else {
                // Find the next literal delimiter (if any) to bound this placeholder capture.
                if (i + 1 < segs.len and segs[i + 1].isLiteral()) {
                    const delim = segs[i + 1].text;
                    const found = std.mem.indexOfPos(u8, input, pos, delim) orelse return error.TemplateMismatch;
                    try out.append(allocator, FieldBinding.init(seg.text, input[pos..found]));
                    pos = found;
                } else if (i + 1 == segs.len) {
                    try out.append(allocator, FieldBinding.init(seg.text, input[pos..]));
                    pos = input.len;
                } else {
                    // Two adjacent placeholders: non-greedy empty capture for the first (matches upstream ANY_REGEX `(?s:.*?)`).
                    try out.append(allocator, FieldBinding.init(seg.text, ""));
                }
            }
            i += 1;
        }

        if (pos != input.len) return error.TrailingInput;
        return out;
    }

    /// Compile this template into an anchored regex pattern using `type_hints` (name -> type_name) for `regex_infer`.
    pub fn toRegex(allocator: std.mem.Allocator, type_hints: []const FieldBinding): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        try out.append(allocator, '^');

        let i: usize = 0;
        while (i < _.segments.items.len) {
            const seg = _.segments.items[i];
            if (seg.isLiteral()) {
                const esc = try rx.escapeRegexLiteral(allocator, seg.text);
                defer allocator.free(esc);
                try out.appendSlice(allocator, esc);
            } else {
                const ty = lookupBindingByName(type_hints, seg.text) orelse "";
                const pat = if (ty.len > 0) rx.fromStrRegexByName(ty) else rx.ANY_REGEX;
                try out.append(allocator, '(');
                try out.appendSlice(allocator, pat);
                try out.append(allocator, ')');
            }
            i += 1;
        }

        try out.append(allocator, '$');
        return out.toOwnedSlice(allocator);
    }
}

/// Convenience helper: format `bindings` with a one-shot `fmt_str` template.
pub fn formatTemplate(allocator: std.mem.Allocator, fmt_str: []const u8, bindings: []const FieldBinding): ![]u8 {
    let tmpl = try DisplayTemplate.parse(allocator, fmt_str);
    defer tmpl.deinit(allocator);
    return tmpl.render(allocator, bindings);
}

/// Convenience helper: parse `input` with a one-shot `fmt_str` template.
pub fn parseTemplate(allocator: std.mem.Allocator, fmt_str: []const u8, input: []const u8): !std.ArrayListUnmanaged(FieldBinding) {
    let tmpl = try DisplayTemplate.parse(allocator, fmt_str);
    defer tmpl.deinit(allocator);
    return tmpl.parseInput(allocator, input);
}

/// Parse an extracted field binding as an integer `T` (mirrors `helpers::parse_int`).
pub fn parseBindingInt(comptime T: type, bindings: []const FieldBinding, field_name: []const u8): !T {
    const raw = lookupBindingByName(bindings, field_name) orelse return error.MissingField;
    return std.fmt.parseInt(T, raw, 10) catch return error.InvalidInt;
}

/// Parse an extracted field binding as a float `T`.
pub fn parseBindingFloat(comptime T: type, bindings: []const FieldBinding, field_name: []const u8): !T {
    const raw = lookupBindingByName(bindings, field_name) orelse return error.MissingField;
    return std.fmt.parseFloat(T, raw) catch return error.InvalidFloat;
}

/// Parse an extracted field binding as a boolean (`"true"` / `"false"`).
pub fn parseBindingBool(bindings: []const FieldBinding, field_name: []const u8): !bool {
    const raw = lookupBindingByName(bindings, field_name) orelse return error.MissingField;
    if (std.mem.eql(u8, raw, "true")) return true;
    if (std.mem.eql(u8, raw, "false")) return false;
    return error.InvalidBool;
}

/// Look up a binding by exact field name.
pub fn lookupBindingByName(bindings: []const FieldBinding, name: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < bindings.len) {
        if (std.mem.eql(u8, bindings[i].name, name)) return bindings[i].value;
        i += 1;
    }
    return null;
}

fn lookupBinding(bindings: []const FieldBinding, key: []const u8, pos_idx: usize): ([]const u8)? {
    if (key.len == 0) {
        if (pos_idx < bindings.len) return bindings[pos_idx].value;
        return null;
    }
    if (v := lookupBindingByName(bindings, key)) return v;
    if (idx := std.fmt.parseInt(usize, key, 10) catch null) {
        if (idx < bindings.len) return bindings[idx].value;
    }
    return null;
}
