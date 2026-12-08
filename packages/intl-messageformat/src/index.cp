// Source: npm/intl-messageformat@12.2.1 (https://github.com/formatjs/formatjs, BSD-3-Clause) | Upstream LOC: 322 -> CP LOC: 381 (118.3%)
import { isSpace, isDigit, trim, strEq, startsWith } from "cap:ascii";
const std = @import("std");

pub enum ErrorCode { MISSING_VALUE, INVALID_VALUE, MISSING_INTL_API }
pub enum PartType { literal, object }
pub enum PluralType { cardinal, ordinal }
pub enum ElementKind { literal, argument, number, date, time, select, plural, pound, tag }
pub enum ValueKind { str_val, num_val, int_val, bool_val, null_val, obj_val }

pub struct FormatErrorInfo {
    pub code: ErrorCode,
    pub msg: []const u8,
    pub original_message: []const u8,
}

pub struct MessagePart {
    pub kind: PartType,
    pub value: []const u8,
}

pub struct FormatValue {
    pub name: []const u8,
    pub kind: ValueKind,
    pub str_v: []const u8 = "",
    pub num_v: f64 = 0.0,
    pub int_v: i64 = 0,
    pub bool_v: bool = false,
    pub tag_prefix: []const u8 = "",
    pub tag_suffix: []const u8 = "",

    pub static fn str(name: []const u8, v: []const u8): FormatValue {
        return FormatValue{ .name = name, .kind = ValueKind.str_val, .str_v = v };
    }
    pub static fn num(name: []const u8, v: f64): FormatValue {
        return FormatValue{ .name = name, .kind = ValueKind.num_val, .num_v = v, .int_v = @intFromFloat(v) };
    }
    pub static fn int(name: []const u8, v: i64): FormatValue {
        return FormatValue{ .name = name, .kind = ValueKind.int_val, .num_v = @floatFromInt(v), .int_v = v };
    }
    pub static fn tag(name: []const u8, prefix: []const u8, suffix: []const u8): FormatValue {
        return FormatValue{ .name = name, .kind = ValueKind.obj_val, .tag_prefix = prefix, .tag_suffix = suffix };
    }
    pub fn asNumber(): f64 {
        if (_.kind == ValueKind.num_val) return _.num_v;
        if (_.kind == ValueKind.int_val) return @floatFromInt(_.int_v);
        return std.fmt.parseFloat(f64, _.str_v) catch 0.0;
    }
}

pub struct SelectOption {
    pub key: []const u8,
    pub children: []AstElement,
}

pub struct AstElement {
    pub kind: ElementKind,
    pub value: []const u8 = "",
    pub style: []const u8 = "",
    pub offset: i64 = 0,
    pub plural_type: PluralType = PluralType.cardinal,
    pub options: []SelectOption = &.{},
    pub children: []AstElement = &.{},
}

pub struct FormatsConfig {
    pub currency: []const u8 = "USD",
    pub default_date_style: []const u8 = "medium",
    pub default_time_style: []const u8 = "medium",
}

pub struct ResolvedOptions {
    pub locale: []const u8,
}

pub fn selectPluralRule(locale: []const u8, n: f64, ptype: PluralType): []const u8 {
    const abs_n = @abs(n);
    const i_n: i64 = @intFromFloat(@floor(abs_n));
    const is_int = (abs_n == @floor(abs_n));
    if (ptype == PluralType.ordinal) {
        const mod10 = @mod(i_n, 10);
        const mod100 = @mod(i_n, 100);
        if (mod10 == 1 and mod100 != 11) return "one";
        if (mod10 == 2 and mod100 != 12) return "two";
        if (mod10 == 3 and mod100 != 13) return "few";
        return "other";
    }
    if (startsWith(locale, "zh") or startsWith(locale, "ja") or startsWith(locale, "ko")) return "other";
    if (startsWith(locale, "fr")) return if (i_n == 0 or i_n == 1) "one" else "other";
    if (startsWith(locale, "ru") or startsWith(locale, "uk")) {
        const m10 = @mod(i_n, 10);
        const m100 = @mod(i_n, 100);
        if (is_int and m10 == 1 and m100 != 11) return "one";
        if (is_int and m10 >= 2 and m10 <= 4 and (m100 < 12 or m100 > 14)) return "few";
        return "many";
    }
    return if (is_int and i_n == 1) "one" else "other";
}

fn findBalancedBrace(src: []const u8, start: usize): usize? {
    let depth: usize = 0;
    let i: usize = start;
    let in_quote = false;
    while (i < src.len) {
        const c = src[i];
        if (c == '\'') {
            if (i + 1 < src.len and src[i + 1] == '\'') { i += 2; continue; }
            in_quote = !in_quote;
            i += 1;
            continue;
        }
        if (!in_quote) {
            if (c == '{') depth += 1
            else if (c == '}') {
                if (depth == 0) return null;
                depth -= 1;
                if (depth == 0) return i;
            }
        }
        i += 1;
    }
    return null;
}

fn parsePluralOrSelectOptions(alloc: std.mem.Allocator, body: []const u8, allow_offset: bool, out_offset: *i64): ![]SelectOption {
    let opts: std.ArrayList(SelectOption) = .empty;
    let i: usize = 0;
    while (i < body.len) {
        while (i < body.len and isSpace(body[i])) i += 1;
        if (i >= body.len) break;
        if (allow_offset and startsWith(body[i..], "offset:")) {
            i += 7;
            while (i < body.len and isSpace(body[i])) i += 1;
            const ns = i;
            if (i < body.len and (body[i] == '-' or body[i] == '+')) i += 1;
            while (i < body.len and isDigit(body[i])) i += 1;
            out_offset.* = std.fmt.parseInt(i64, body[ns..i], 10) catch 0;
            continue;
        }
        const ks = i;
        while (i < body.len and !isSpace(body[i]) and body[i] != '{') i += 1;
        const key = trim(body[ks..i]);
        while (i < body.len and isSpace(body[i])) i += 1;
        if (i >= body.len or body[i] != '{') break;
        const close_pos = findBalancedBrace(body, i) orelse return error.SyntaxError;
        const children = try parseIcuMessage(alloc, body[i + 1 .. close_pos], allow_offset);
        try opts.append(alloc, SelectOption{ .key = key, .children = children });
        i = close_pos + 1;
    }
    return opts.toOwnedSlice(alloc);
}

pub fn parseIcuMessage(alloc: std.mem.Allocator, src: []const u8, in_plural: bool): ![]AstElement {
    let elems: std.ArrayList(AstElement) = .empty;
    let lit: std.ArrayList(u8) = .empty;
    let i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        if (c == '\'') {
            if (i + 1 < src.len and src[i + 1] == '\'') { try lit.append(alloc, '\''); i += 2; continue; }
            if (i + 1 < src.len and (src[i + 1] == '{' or src[i + 1] == '}' or src[i + 1] == '#' or src[i + 1] == '<')) {
                i += 1;
                while (i < src.len) {
                    if (src[i] == '\'') {
                        if (i + 1 < src.len and src[i + 1] == '\'') { try lit.append(alloc, '\''); i += 2; continue; }
                        i += 1;
                        break;
                    }
                    try lit.append(alloc, src[i]);
                    i += 1;
                }
                continue;
            }
            try lit.append(alloc, '\'');
            i += 1;
            continue;
        }
        if (in_plural and c == '#') {
            if (lit.items.len > 0) try elems.append(alloc, AstElement{ .kind = ElementKind.literal, .value = try lit.toOwnedSlice(alloc) });
            try elems.append(alloc, AstElement{ .kind = ElementKind.pound });
            i += 1;
            continue;
        }
        if (c == '<' and i + 1 < src.len and ((src[i + 1] >= 'a' and src[i + 1] <= 'z') or (src[i + 1] >= 'A' and src[i + 1] <= 'Z'))) {
            const gt = std.mem.indexOfScalarPos(u8, src, i + 1, '>');
            if (gt != null) {
                const tag_name = trim(src[i + 1 .. gt.?]);
                const close_tag = try std.fmt.allocPrint(alloc, "</{s}>", .{tag_name});
                defer alloc.free(close_tag);
                const end_pos = std.mem.indexOfPos(u8, src, gt.? + 1, close_tag);
                if (end_pos != null) {
                    if (lit.items.len > 0) try elems.append(alloc, AstElement{ .kind = ElementKind.literal, .value = try lit.toOwnedSlice(alloc) });
                    const children = try parseIcuMessage(alloc, src[gt.? + 1 .. end_pos.?], in_plural);
                    try elems.append(alloc, AstElement{ .kind = ElementKind.tag, .value = tag_name, .children = children });
                    i = end_pos.? + close_tag.len;
                    continue;
                }
            }
        }
        if (c == '{') {
            if (lit.items.len > 0) try elems.append(alloc, AstElement{ .kind = ElementKind.literal, .value = try lit.toOwnedSlice(alloc) });
            const close_pos = findBalancedBrace(src, i) orelse return error.SyntaxError;
            const inner = trim(src[i + 1 .. close_pos]);
            const c1 = std.mem.indexOfScalar(u8, inner, ',');
            if (c1 == null) {
                try elems.append(alloc, AstElement{ .kind = ElementKind.argument, .value = inner });
            } else {
                const var_name = trim(inner[0..c1.?]);
                const rest1 = trim(inner[c1.? + 1 ..]);
                const c2 = std.mem.indexOfScalar(u8, rest1, ',');
                const fmt_type = if (c2 != null) trim(rest1[0..c2.?]) else rest1;
                const fmt_rest = if (c2 != null) trim(rest1[c2.? + 1 ..]) else "";
                if (strEq(fmt_type, "number")) {
                    try elems.append(alloc, AstElement{ .kind = ElementKind.number, .value = var_name, .style = fmt_rest });
                } else if (strEq(fmt_type, "date")) {
                    try elems.append(alloc, AstElement{ .kind = ElementKind.date, .value = var_name, .style = fmt_rest });
                } else if (strEq(fmt_type, "time")) {
                    try elems.append(alloc, AstElement{ .kind = ElementKind.time, .value = var_name, .style = fmt_rest });
                } else if (strEq(fmt_type, "select")) {
                    let dummy_off: i64 = 0;
                    const opts = try parsePluralOrSelectOptions(alloc, fmt_rest, false, &dummy_off);
                    try elems.append(alloc, AstElement{ .kind = ElementKind.select, .value = var_name, .options = opts });
                } else if (strEq(fmt_type, "plural") or strEq(fmt_type, "selectordinal")) {
                    let off: i64 = 0;
                    const opts = try parsePluralOrSelectOptions(alloc, fmt_rest, true, &off);
                    const pt = if (strEq(fmt_type, "selectordinal")) PluralType.ordinal else PluralType.cardinal;
                    try elems.append(alloc, AstElement{ .kind = ElementKind.plural, .value = var_name, .offset = off, .plural_type = pt, .options = opts });
                } else {
                    try elems.append(alloc, AstElement{ .kind = ElementKind.argument, .value = var_name });
                }
            }
            i = close_pos + 1;
            continue;
        }
        try lit.append(alloc, c);
        i += 1;
    }
    if (lit.items.len > 0) try elems.append(alloc, AstElement{ .kind = ElementKind.literal, .value = try lit.toOwnedSlice(alloc) });
    return elems.toOwnedSlice(alloc);
}

fn formatNumberStyled(alloc: std.mem.Allocator, val: f64, style: []const u8, cfg: FormatsConfig): ![]u8 {
    if (strEq(style, "percent")) return std.fmt.allocPrint(alloc, "{d}%", .{@as(i64, @intFromFloat(@round(val * 100.0)))});
    if (strEq(style, "integer")) return std.fmt.allocPrint(alloc, "{d}", .{@as(i64, @intFromFloat(@round(val)))});
    if (strEq(style, "currency") or startsWith(style, "::currency/")) {
        const cur = if (startsWith(style, "::currency/")) style[11..@min(style.len, 14)] else cfg.currency;
        const sym = if (strEq(cur, "EUR")) "EUR " else if (strEq(cur, "GBP")) "GBP " else "$";
        return std.fmt.allocPrint(alloc, "{s}{d:.2}", .{ sym, val });
    }
    if (val == @floor(val) and @abs(val) < 1e15) return std.fmt.allocPrint(alloc, "{d}", .{@as(i64, @intFromFloat(val))});
    return std.fmt.allocPrint(alloc, "{d:.2}", .{val});
}

fn lookupValue(values: []const FormatValue, name: []const u8): FormatValue? {
    for (v of values) {
        if (strEq(v.name, name)) return v;
    }
    return null;
}

pub fn mergeLiteral(alloc: std.mem.Allocator, parts: []const MessagePart): ![]MessagePart {
    let out: std.ArrayList(MessagePart) = .empty;
    for (p of parts) {
        if (out.items.len > 0 and out.items[out.items.len - 1].kind == PartType.literal and p.kind == PartType.literal) {
            out.items[out.items.len - 1].value = try std.mem.concat(alloc, u8, &.{ out.items[out.items.len - 1].value, p.value });
        } else {
            try out.append(alloc, p);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn formatElementsToParts(
    alloc: std.mem.Allocator,
    els: []const AstElement,
    locale: []const u8,
    cfg: FormatsConfig,
    values: []const FormatValue,
    current_plural: f64?,
): ![]MessagePart {
    let raw: std.ArrayList(MessagePart) = .empty;
    for (el of els) {
        switch (el.kind) {
            .literal => try raw.append(alloc, MessagePart{ .kind = PartType.literal, .value = el.value }),
            .pound => {
                if (current_plural != null) {
                    const s = try formatNumberStyled(alloc, current_plural.?, "", cfg);
                    try raw.append(alloc, MessagePart{ .kind = PartType.literal, .value = s });
                }
            },
            .argument => {
                const v = lookupValue(values, el.value) orelse return error.MissingValue;
                const s = if (v.kind == ValueKind.str_val) v.str_v
                    else if (v.kind == ValueKind.int_val) try std.fmt.allocPrint(alloc, "{d}", .{v.int_v})
                    else if (v.kind == ValueKind.num_val) try formatNumberStyled(alloc, v.num_v, "", cfg)
                    else if (v.kind == ValueKind.bool_val) (if (v.bool_v) "true" else "false")
                    else "";
                try raw.append(alloc, MessagePart{ .kind = PartType.literal, .value = s });
            },
            .number => {
                const v = lookupValue(values, el.value) orelse return error.MissingValue;
                const s = try formatNumberStyled(alloc, v.asNumber(), el.style, cfg);
                try raw.append(alloc, MessagePart{ .kind = PartType.literal, .value = s });
            },
            .date, .time => {
                const v = lookupValue(values, el.value) orelse return error.MissingValue;
                const s = if (v.kind == ValueKind.str_val) v.str_v else try std.fmt.allocPrint(alloc, "{d}", .{v.int_v});
                try raw.append(alloc, MessagePart{ .kind = PartType.literal, .value = s });
            },
            .tag => {
                const v = lookupValue(values, el.value) orelse return error.MissingValue;
                if (v.kind != ValueKind.obj_val) return error.InvalidValueType;
                const inner = try formatElementsToParts(alloc, el.children, locale, cfg, values, current_plural);
                if (v.tag_prefix.len > 0) try raw.append(alloc, MessagePart{ .kind = PartType.literal, .value = v.tag_prefix });
                for (ip of inner) try raw.append(alloc, ip);
                if (v.tag_suffix.len > 0) try raw.append(alloc, MessagePart{ .kind = PartType.literal, .value = v.tag_suffix });
            },
            .select => {
                const v = lookupValue(values, el.value) orelse return error.MissingValue;
                let chosen: ([]AstElement)? = null;
                let fallback: ([]AstElement)? = null;
                for (opt of el.options) {
                    if (strEq(opt.key, v.str_v)) { chosen = opt.children; break; }
                    if (strEq(opt.key, "other")) fallback = opt.children;
                }
                const branch = chosen orelse fallback orelse return error.InvalidValue;
                for (sp of try formatElementsToParts(alloc, branch, locale, cfg, values, current_plural)) try raw.append(alloc, sp);
            },
            .plural => {
                const v = lookupValue(values, el.value) orelse return error.MissingValue;
                const num = v.asNumber();
                const exact_key = try std.fmt.allocPrint(alloc, "={d}", .{@as(i64, @intFromFloat(num))});
                let chosen: ([]AstElement)? = null;
                let fallback: ([]AstElement)? = null;
                for (opt of el.options) {
                    if (strEq(opt.key, exact_key)) { chosen = opt.children; break; }
                }
                if (chosen == null) {
                    const rule = selectPluralRule(locale, num - @as(f64, @floatFromInt(el.offset)), el.plural_type);
                    for (opt of el.options) {
                        if (strEq(opt.key, rule)) { chosen = opt.children; break; }
                        if (strEq(opt.key, "other")) fallback = opt.children;
                    }
                }
                const branch = chosen orelse fallback orelse return error.InvalidValue;
                for (sp of try formatElementsToParts(alloc, branch, locale, cfg, values, num - @as(f64, @floatFromInt(el.offset)))) try raw.append(alloc, sp);
            },
        }
    }
    return mergeLiteral(alloc, raw.items);
}

pub struct IntlMessageFormat {
    pub locale: []const u8,
    pub message: []const u8,
    pub ast: []AstElement,
    pub formats: FormatsConfig,

    pub static fn defaultLocale(): []const u8 { return "en-US"; }

    pub static fn init(alloc: std.mem.Allocator, message: []const u8, locale: []const u8, cfg: FormatsConfig): !IntlMessageFormat {
        return IntlMessageFormat{
            .locale = if (locale.len > 0) locale else IntlMessageFormat.defaultLocale(),
            .message = message,
            .ast = try parseIcuMessage(alloc, message, false),
            .formats = cfg,
        };
    }

    pub fn resolvedOptions(): ResolvedOptions { return ResolvedOptions{ .locale = _.locale }; }
    pub fn getAst(): []const AstElement { return _.ast; }
    pub fn formatToParts(alloc: std.mem.Allocator, values: []const FormatValue): ![]MessagePart {
        return formatElementsToParts(alloc, _.ast, _.locale, _.formats, values, null);
    }
    pub fn format(alloc: std.mem.Allocator, values: []const FormatValue): ![]u8 {
        const parts = try _.formatToParts(alloc, values);
        let out: std.ArrayList(u8) = .empty;
        for (p of parts) try out.appendSlice(alloc, p.value);
        return out.toOwnedSlice(alloc);
    }
}
