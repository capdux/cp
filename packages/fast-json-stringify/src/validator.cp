import { isDigit, isAlnum, strEq, startsWith } from "cap:ascii";
import { JsonKind, JsonValue } from "./value.cp";
import { SchemaType, SchemaFormat, SchemaNode, RefResolver } from "./schema.cp";
const std = @import("std");

pub struct ValidationErrorInfo {
    pub path: []const u8,
    pub keyword: []const u8,
    pub detail: []const u8,
}

pub struct ValidationResult {
    pub valid: bool,
    pub errors: []const ValidationErrorInfo = &.{},
}

fn isHexDigit(c: u8): bool {
    return (c >= '0' and c <= '9') or (c >= 'a' and c <= 'f') or (c >= 'A' and c <= 'F');
}

pub fn checkFormatEmail(s: []const u8): bool {
    const at = std.mem.indexOfScalar(u8, s, '@') orelse return false;
    if (at == 0 or at + 1 >= s.len) return false;
    const domain = s[at + 1 ..];
    const dot = std.mem.indexOfScalar(u8, domain, '.') orelse return false;
    return dot > 0 and dot + 1 < domain.len;
}

pub fn checkFormatUuid(s: []const u8): bool {
    if (s.len != 36) return false;
    for (i of 0..36) {
        const ui: usize = @intCast(i);
        if (ui == 8 or ui == 13 or ui == 18 or ui == 23) {
            if (s[ui] != '-') return false;
        } else {
            if (!isHexDigit(s[ui])) return false;
        }
    }
    return true;
}

pub fn checkFormatIpv4(s: []const u8): bool {
    let octets: usize = 0;
    let it = std.mem.splitScalar(u8, s, '.');
    while (seg := it.next()) {
        if (seg.len == 0 or seg.len > 3) return false;
        if (seg.len > 1 and seg[0] == '0') return false;
        const v = std.fmt.parseInt(u16, seg, 10) catch return false;
        if (v > 255) return false;
        octets += 1;
    }
    return octets == 4;
}

pub fn checkFormatUri(s: []const u8): bool {
    const colon = std.mem.indexOfScalar(u8, s, ':') orelse return false;
    if (colon == 0) return false;
    for (i of 0..colon) {
        const ui: usize = @intCast(i);
        const c = s[ui];
        if (!isAlnum(c) and c != '+' and c != '-' and c != '.') return false;
    }
    return true;
}

pub fn checkFormatDate(s: []const u8): bool {
    if (s.len != 10) return false;
    if (s[4] != '-' or s[7] != '-') return false;
    const m = std.fmt.parseInt(u8, s[5..7], 10) catch return false;
    const d = std.fmt.parseInt(u8, s[8..10], 10) catch return false;
    return m >= 1 and m <= 12 and d >= 1 and d <= 31;
}

pub fn checkFormatTime(s: []const u8): bool {
    if (s.len < 8) return false;
    if (s[2] != ':' or s[5] != ':') return false;
    const h = std.fmt.parseInt(u8, s[0..2], 10) catch return false;
    const m = std.fmt.parseInt(u8, s[3..5], 10) catch return false;
    const sec = std.fmt.parseInt(u8, s[6..8], 10) catch return false;
    return h <= 23 and m <= 59 and sec <= 60;
}

pub fn checkFormatDateTime(s: []const u8): bool {
    if (s.len < 19) return false;
    if (s[10] != 'T' and s[10] != 't' and s[10] != ' ') return false;
    return checkFormatDate(s[0..10]) and checkFormatTime(s[11..]);
}

pub fn checkStringFormat(fmt: SchemaFormat, s: []const u8): bool {
    return switch (fmt) {
        .none, .unsafe_str, .regex, .ipv6 => true,
        .email => checkFormatEmail(s),
        .uuid => checkFormatUuid(s),
        .ipv4 => checkFormatIpv4(s),
        .uri => checkFormatUri(s),
        .date => checkFormatDate(s),
        .time => checkFormatTime(s),
        .date_time => checkFormatDateTime(s),
    };
}

pub fn simplePatternMatch(pattern: []const u8, text: []const u8): bool {
    if (pattern.len == 0) return true;
    const anchored_start = pattern[0] == '^';
    const anchored_end = pattern[pattern.len - 1] == '$';
    let core = pattern;
    if (anchored_start) core = core[1..];
    if (anchored_end and core.len > 0) core = core[0 .. core.len - 1];
    if (anchored_start and anchored_end) return strEq(text, core);
    if (anchored_start) return startsWith(text, core);
    if (anchored_end) return std.mem.endsWith(u8, text, core);
    return std.mem.indexOf(u8, text, core) != null;
}

pub fn valueMatchesSingleType(val: JsonValue, t: SchemaType): bool {
    return switch (t) {
        .any_type => true,
        .null_type => val.kind == JsonKind.null_val,
        .boolean_type => val.kind == JsonKind.bool_val,
        .integer_type => val.kind == JsonKind.int_val or (val.kind == JsonKind.float_val and val.float_v == @trunc(val.float_v)),
        .number_type => val.kind == JsonKind.int_val or val.kind == JsonKind.float_val,
        .string_type => val.kind == JsonKind.str_val or val.kind == JsonKind.date_val,
        .array_type => val.kind == JsonKind.array_val,
        .object_type => val.kind == JsonKind.object_val,
        .multi_type => true,
    };
}

pub fn validateAgainstSchema(val: JsonValue, schema: *const SchemaNode, resolver: RefResolver, depth: usize): bool {
    if (depth > 32) return true;
    if (schema.ref.len > 0) {
        const target = resolver.resolve(schema.ref) orelse return false;
        return validateAgainstSchema(val, target, resolver, depth + 1);
    }

    if (val.kind == JsonKind.null_val) {
        if (schema.nullable) return true;
        if (schema.kind == SchemaType.null_type or schema.kind == SchemaType.any_type) return true;
        if (schema.kind == SchemaType.multi_type) {
            for (mt of schema.multi_types) {
                if (mt == SchemaType.null_type) return true;
            }
        }
        return false;
    }

    if (schema.const_val != null) {
        if (!val.equal(schema.const_val.?)) return false;
    }

    if (schema.enum_vals.len > 0) {
        let matched = false;
        for (ev of schema.enum_vals) {
            if (val.equal(ev)) { matched = true; break; }
        }
        if (!matched) return false;
    }

    if (schema.kind == SchemaType.multi_type) {
        let ok = false;
        for (mt of schema.multi_types) {
            if (valueMatchesSingleType(val, mt)) { ok = true; break; }
        }
        if (!ok) return false;
    } else if (schema.kind != SchemaType.any_type) {
        if (!valueMatchesSingleType(val, schema.kind)) return false;
    }

    if (val.kind == JsonKind.str_val) {
        if (schema.min_length != null and val.str_v.len < schema.min_length.?) return false;
        if (schema.max_length != null and val.str_v.len > schema.max_length.?) return false;
        if (schema.format != SchemaFormat.none and !checkStringFormat(schema.format, val.str_v)) return false;
        if (schema.pattern.len > 0 and !simplePatternMatch(schema.pattern, val.str_v)) return false;
    }

    if (val.kind == JsonKind.int_val or val.kind == JsonKind.float_val) {
        const num = if (val.kind == JsonKind.int_val) @as(f64, @floatFromInt(val.int_v)) else val.float_v;
        if (schema.minimum != null and num < schema.minimum.?) return false;
        if (schema.maximum != null and num > schema.maximum.?) return false;
        if (schema.exclusive_minimum != null and num <= schema.exclusive_minimum.?) return false;
        if (schema.exclusive_maximum != null and num >= schema.exclusive_maximum.?) return false;
        if (schema.multiple_of != null and schema.multiple_of.? > 0.0) {
            const rem = @abs(@mod(num, schema.multiple_of.?));
            if (rem > 1e-9 and @abs(rem - schema.multiple_of.?) > 1e-9) return false;
        }
    }

    if (val.kind == JsonKind.array_val) {
        if (schema.min_items != null and val.arr_v.len < schema.min_items.?) return false;
        if (schema.max_items != null and val.arr_v.len > schema.max_items.?) return false;
        if (schema.items != null) {
            for (elem of val.arr_v) {
                if (!validateAgainstSchema(elem, schema.items.?, resolver, depth + 1)) return false;
            }
        }
        if (schema.tuple_items.len > 0) {
            for (i of 0..val.arr_v.len) {
                const ui: usize = @intCast(i);
                if (ui < schema.tuple_items.len) {
                    if (!validateAgainstSchema(val.arr_v[ui], schema.tuple_items[ui], resolver, depth + 1)) return false;
                } else if (!schema.allow_additional_items) {
                    return false;
                }
            }
        }
    }

    if (val.kind == JsonKind.object_val) {
        if (schema.min_properties != null and val.obj_v.len < schema.min_properties.?) return false;
        if (schema.max_properties != null and val.obj_v.len > schema.max_properties.?) return false;
        for (req of schema.required) {
            const f = val.getField(req);
            if (f == null or f.?.kind == JsonKind.undef_val) return false;
        }
        for (p of schema.properties) {
            const f = val.getField(p.name);
            if (f != null and f.?.kind != JsonKind.undef_val) {
                if (!validateAgainstSchema(f.?, p.schema, resolver, depth + 1)) return false;
            }
        }
    }

    if (schema.all_of.len > 0) {
        for (sub of schema.all_of) {
            if (!validateAgainstSchema(val, sub, resolver, depth + 1)) return false;
        }
    }
    if (schema.any_of.len > 0) {
        let any_ok = false;
        for (sub of schema.any_of) {
            if (validateAgainstSchema(val, sub, resolver, depth + 1)) { any_ok = true; break; }
        }
        if (!any_ok) return false;
    }
    if (schema.one_of.len > 0) {
        let count: usize = 0;
        for (sub of schema.one_of) {
            if (validateAgainstSchema(val, sub, resolver, depth + 1)) count += 1;
        }
        if (count != 1) return false;
    }
    if (schema.not_schema != null) {
        if (validateAgainstSchema(val, schema.not_schema.?, resolver, depth + 1)) return false;
    }
    if (schema.if_schema != null) {
        if (validateAgainstSchema(val, schema.if_schema.?, resolver, depth + 1)) {
            if (schema.then_schema != null and !validateAgainstSchema(val, schema.then_schema.?, resolver, depth + 1)) return false;
        } else {
            if (schema.else_schema != null and !validateAgainstSchema(val, schema.else_schema.?, resolver, depth + 1)) return false;
        }
    }

    return true;
}

pub fn validateMetaSchema(alloc: std.mem.Allocator, schema: *const SchemaNode, resolver: RefResolver): !ValidationResult {
    let errs: std.ArrayList(ValidationErrorInfo) = .empty;
    if (schema.ref.len > 0 and resolver.resolve(schema.ref) == null) {
        try errs.append(alloc, ValidationErrorInfo{
            .path = "#",
            .keyword = "$ref",
            .detail = "Unresolved schema reference",
        });
    }
    if (schema.min_length != null and schema.max_length != null and schema.min_length.? > schema.max_length.?) {
        try errs.append(alloc, ValidationErrorInfo{
            .path = "#",
            .keyword = "minLength",
            .detail = "minLength exceeds maxLength",
        });
    }
    if (schema.minimum != null and schema.maximum != null and schema.minimum.? > schema.maximum.?) {
        try errs.append(alloc, ValidationErrorInfo{
            .path = "#",
            .keyword = "minimum",
            .detail = "minimum exceeds maximum",
        });
    }
    if (schema.min_items != null and schema.max_items != null and schema.min_items.? > schema.max_items.?) {
        try errs.append(alloc, ValidationErrorInfo{
            .path = "#",
            .keyword = "minItems",
            .detail = "minItems exceeds maxItems",
        });
    }
    const owned = try errs.toOwnedSlice(alloc);
    return ValidationResult{ .valid = owned.len == 0, .errors = owned };
}
