// YAML 1.2 Schema & built-in Type resolvers (null, bool, int, float, timestamp, binary, merge, omap, pairs, set),
// ported from yaml-ast-parser (Apache-2.0).
const std = @import("std");
import { isDigit, isHexDigit } from "cap:ascii";
import { YAMLNode, Kind } from "./ast.cp";

pub enum SchemaKind {
    FAILSAFE,
    JSON,
    CORE,
    DEFAULT_SAFE,
    DEFAULT_FULL,
}

pub enum YamlTagKind {
    tag_str,
    tag_seq,
    tag_map,
    tag_null,
    tag_bool,
    tag_int,
    tag_float,
    tag_timestamp,
    tag_binary,
    tag_merge,
    tag_omap,
    tag_pairs,
    tag_set,
    tag_custom,
}

pub struct YamlTimestamp {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    millisecond: u16,
    tz_offset_minutes: i32,
    has_time: bool,
}

// --- Null type ---
pub fn resolveYamlNull(data: []const u8): bool {
    const max = data.len;
    return (max == 1 && data[0] == '~') ||
        (max == 4 && (std.mem.eql(u8, data, "null") || std.mem.eql(u8, data, "Null") || std.mem.eql(u8, data, "NULL")));
}

// --- Bool type ---
pub fn resolveYamlBool(data: []const u8): bool {
    const max = data.len;
    if (max == 4) {
        return std.mem.eql(u8, data, "true") || std.mem.eql(u8, data, "True") || std.mem.eql(u8, data, "TRUE");
    }
    if (max == 5) {
        return std.mem.eql(u8, data, "false") || std.mem.eql(u8, data, "False") || std.mem.eql(u8, data, "FALSE");
    }
    return false;
}

// --- Int type (YAML 1.1/1.2 binary, octal, decimal, hex, sexagesimal, underscores) ---
fn isOctChar(c: u8): bool {
    return c >= '0' && c <= '7';
}

pub fn resolveYamlInt(data: []const u8): bool {
    if (data.len == 0) return false;
    let index: usize = 0;
    let has_digits = false;
    if (data[index] == '-' || data[index] == '+') index += 1;
    if (index >= data.len) return false;

    if (data[index] == '0') {
        if (index + 1 == data.len) return true;
        index += 1;
        const ch = data[index];
        if (ch == 'b') {
            index += 1;
            while (index < data.len) : (index += 1) {
                const c = data[index];
                if (c == '_') continue;
                if (c != '0' && c != '1') return false;
                has_digits = true;
            }
            return has_digits && data[data.len - 1] != '_';
        }
        if (ch == 'x') {
            index += 1;
            while (index < data.len) : (index += 1) {
                const c = data[index];
                if (c == '_') continue;
                if (!isHexDigit(c)) return false;
                has_digits = true;
            }
            return has_digits && data[data.len - 1] != '_';
        }
        if (ch == 'o') {
            index += 1;
            while (index < data.len) : (index += 1) {
                const c = data[index];
                if (c == '_') continue;
                if (!isOctChar(c)) return false;
                has_digits = true;
            }
            return has_digits && data[data.len - 1] != '_';
        }
        // Leading 0 octal
        while (index < data.len) : (index += 1) {
            const c = data[index];
            if (c == '_') continue;
            if (!isOctChar(c)) return false;
            has_digits = true;
        }
        return has_digits && data[data.len - 1] != '_';
    }

    // Decimal or sexagesimal
    if (data[index] == '_') return false;
    while (index < data.len) : (index += 1) {
        const c = data[index];
        if (c == '_') continue;
        if (c == ':') break;
        if (!isDigit(c)) return false;
        has_digits = true;
    }
    if (!has_digits || data[index - 1] == '_') return false;
    if (index == data.len) return true;

    // Sexagesimal (:MM[:SS...])
    while (index < data.len) {
        if (data[index] != ':') return false;
        index += 1;
        let seg_digits: usize = 0;
        while (index < data.len && data[index] != ':') : (index += 1) {
            if (!isDigit(data[index])) return false;
            seg_digits += 1;
        }
        if (seg_digits == 0 || seg_digits > 2) return false;
    }
    return true;
}

pub fn constructYamlInt(data: []const u8): !i64 {
    if (data.len == 0) return error.InvalidYamlInt;
    let sign: i64 = 1;
    let index: usize = 0;
    if (data[index] == '-') {
        sign = -1;
        index += 1;
    } else if (data[index] == '+') {
        index += 1;
    }
    if (index >= data.len) return error.InvalidYamlInt;

    // Strip underscores into stack buffer
    let buf: [128]u8 = undefined;
    let blen: usize = 0;
    let has_colon = false;
    for (i of index..data.len) {
        const c = data[i];
        if (c == '_') continue;
        if (c == ':') has_colon = true;
        if (blen >= buf.len) return error.InvalidYamlInt;
        buf[blen] = c;
        blen += 1;
    }
    const clean = buf[0..blen];
    if (clean.len == 0) return error.InvalidYamlInt;
    if (std.mem.eql(u8, clean, "0")) return 0;

    if (clean[0] == '0' && clean.len >= 2) {
        if (clean[1] == 'b') {
            const v = std.fmt.parseInt(i64, clean[2..clean.len], 2) catch return error.InvalidYamlInt;
            return sign * v;
        }
        if (clean[1] == 'x') {
            const v = std.fmt.parseInt(i64, clean[2..clean.len], 16) catch return error.InvalidYamlInt;
            return sign * v;
        }
        if (clean[1] == 'o') {
            const v = std.fmt.parseInt(i64, clean[2..clean.len], 8) catch return error.InvalidYamlInt;
            return sign * v;
        }
        if (!has_colon) {
            const v = std.fmt.parseInt(i64, clean[1..clean.len], 8) catch return error.InvalidYamlInt;
            return sign * v;
        }
    }

    if (has_colon) {
        let total: i64 = 0;
        let it = std.mem.splitScalar(u8, clean, ':');
        while (part := it.next()) {
            const pv = std.fmt.parseInt(i64, part, 10) catch return error.InvalidYamlInt;
            total = total * 60 + pv;
        }
        return sign * total;
    }

    const v = std.fmt.parseInt(i64, clean, 10) catch return error.InvalidYamlInt;
    return sign * v;
}

// --- Float type (decimal, scientific, sexagesimal, .inf, .nan) ---
pub fn resolveYamlFloat(data: []const u8): bool {
    if (data.len == 0) return false;
    if (std.mem.eql(u8, data, ".nan") || std.mem.eql(u8, data, ".NaN") || std.mem.eql(u8, data, ".NAN")) return true;
    let i: usize = 0;
    if (data[0] == '+' || data[0] == '-') i = 1;
    if (i >= data.len) return false;
    const rest = data[i..data.len];
    if (std.mem.eql(u8, rest, ".inf") || std.mem.eql(u8, rest, ".Inf") || std.mem.eql(u8, rest, ".INF")) return true;

    let has_dot = false;
    let has_exp = false;
    let digits: usize = 0;
    while (i < data.len) : (i += 1) {
        const c = data[i];
        if (c == '_') continue;
        if (isDigit(c)) {
            digits += 1;
            continue;
        }
        if (c == '.' && !has_dot && !has_exp) {
            has_dot = true;
            continue;
        }
        if ((c == 'e' || c == 'E') && !has_exp && digits > 0) {
            has_exp = true;
            if (i + 1 < data.len && (data[i + 1] == '+' || data[i + 1] == '-')) i += 1;
            let ed: usize = 0;
            while (i + 1 < data.len && isDigit(data[i + 1])) {
                i += 1;
                ed += 1;
            }
            if (ed == 0) return false;
            continue;
        }
        return false;
    }
    return digits > 0 && (has_dot || has_exp);
}

pub fn constructYamlFloat(data: []const u8): !f64 {
    if (data.len == 0) return error.InvalidYamlFloat;
    if (std.mem.eql(u8, data, ".nan") || std.mem.eql(u8, data, ".NaN") || std.mem.eql(u8, data, ".NAN")) {
        return std.math.nan(f64);
    }
    let sign: f64 = 1.0;
    let start: usize = 0;
    if (data[0] == '-') {
        sign = -1.0;
        start = 1;
    } else if (data[0] == '+') {
        start = 1;
    }
    const rest = data[start..data.len];
    if (std.mem.eql(u8, rest, ".inf") || std.mem.eql(u8, rest, ".Inf") || std.mem.eql(u8, rest, ".INF")) {
        return sign * std.math.inf(f64);
    }
    let buf: [128]u8 = undefined;
    let blen: usize = 0;
    for (c of rest) {
        if (c == '_') continue;
        if (blen >= buf.len) return error.InvalidYamlFloat;
        buf[blen] = c;
        blen += 1;
    }
    const v = std.fmt.parseFloat(f64, buf[0..blen]) catch return error.InvalidYamlFloat;
    return sign * v;
}

// --- Timestamp type (ISO-8601 date & datetime) ---
fn parse2Digits(s: []const u8, off: usize): u8? {
    if (off + 2 > s.len || !isDigit(s[off]) || !isDigit(s[off + 1])) return null;
    return (s[off] - '0') * 10 + (s[off + 1] - '0');
}

fn parse4Digits(s: []const u8, off: usize): i32? {
    if (off + 4 > s.len) return null;
    let val: i32 = 0;
    for (k of 0..4) {
        const c = s[off + @as(usize, @intCast(k))];
        if (!isDigit(c)) return null;
        val = val * 10 + i32(c - '0');
    }
    return val;
}

pub fn parseTimestamp(data: []const u8): !YamlTimestamp {
    if (data.len < 10) return error.InvalidTimestamp;
    const year = parse4Digits(data, 0) orelse return error.InvalidTimestamp;
    if (data[4] != '-') return error.InvalidTimestamp;
    const month = parse2Digits(data, 5) orelse return error.InvalidTimestamp;
    if (month < 1 || month > 12) return error.InvalidTimestamp;
    if (data[7] != '-') return error.InvalidTimestamp;
    const day = parse2Digits(data, 8) orelse return error.InvalidTimestamp;
    if (day < 1 || day > 31) return error.InvalidTimestamp;

    if (data.len == 10) {
        return YamlTimestamp{
            year: year,
            month: month,
            day: day,
            hour: 0,
            minute: 0,
            second: 0,
            millisecond: 0,
            tz_offset_minutes: 0,
            has_time: false,
        };
    }

    let pos: usize = 10;
    const sep = data[pos];
    if (sep != 'T' && sep != 't' && sep != ' ') return error.InvalidTimestamp;
    pos += 1;
    while (pos < data.len && data[pos] == ' ') : (pos += 1) {}

    // Hour (1 or 2 digits)
    if (pos >= data.len || !isDigit(data[pos])) return error.InvalidTimestamp;
    let hour: u8 = data[pos] - '0';
    pos += 1;
    if (pos < data.len && isDigit(data[pos])) {
        hour = hour * 10 + (data[pos] - '0');
        pos += 1;
    }
    if (hour > 23 || pos >= data.len || data[pos] != ':') return error.InvalidTimestamp;
    pos += 1;

    const minute = parse2Digits(data, pos) orelse return error.InvalidTimestamp;
    if (minute > 59) return error.InvalidTimestamp;
    pos += 2;
    if (pos >= data.len || data[pos] != ':') return error.InvalidTimestamp;
    pos += 1;

    const second = parse2Digits(data, pos) orelse return error.InvalidTimestamp;
    if (second > 60) return error.InvalidTimestamp;
    pos += 2;

    let ms: u16 = 0;
    if (pos < data.len && data[pos] == '.') {
        pos += 1;
        let scale: u16 = 100;
        let fdigits: usize = 0;
        while (pos < data.len && isDigit(data[pos])) : (pos += 1) {
            if (scale > 0) {
                ms += u16(data[pos] - '0') * scale;
                scale /= 10;
            }
            fdigits += 1;
        }
        if (fdigits == 0) return error.InvalidTimestamp;
    }

    while (pos < data.len && data[pos] == ' ') : (pos += 1) {}

    let tz_mins: i32 = 0;
    if (pos < data.len) {
        if (data[pos] == 'Z' || data[pos] == 'z') {
            pos += 1;
        } else if (data[pos] == '+' || data[pos] == '-') {
            const tz_sign: i32 = if (data[pos] == '-') -1 else 1;
            pos += 1;
            if (pos >= data.len || !isDigit(data[pos])) return error.InvalidTimestamp;
            let tz_h: i32 = i32(data[pos] - '0');
            pos += 1;
            if (pos < data.len && isDigit(data[pos])) {
                tz_h = tz_h * 10 + i32(data[pos] - '0');
                pos += 1;
            }
            let tz_m: i32 = 0;
            if (pos < data.len && data[pos] == ':') {
                pos += 1;
                const m2 = parse2Digits(data, pos) orelse return error.InvalidTimestamp;
                tz_m = i32(m2);
                pos += 2;
            }
            tz_mins = tz_sign * (tz_h * 60 + tz_m);
        } else {
            return error.InvalidTimestamp;
        }
    }
    if (pos != data.len) return error.InvalidTimestamp;

    return YamlTimestamp{
        year: year,
        month: month,
        day: day,
        hour: hour,
        minute: minute,
        second: second,
        millisecond: ms,
        tz_offset_minutes: tz_mins,
        has_time: true,
    };
}

pub fn resolveYamlTimestamp(data: []const u8): bool {
    * = parseTimestamp(data) catch return false;
    return true;
}

// --- Binary type (Base64 encode/decode with YAML whitespace stripping) ---
const BASE64_MAP: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=";

fn base64Val(c: u8): i8 {
    if (c >= 'A' && c <= 'Z') return i8(c - 'A');
    if (c >= 'a' && c <= 'z') return i8(c - 'a' + 26);
    if (c >= '0' && c <= '9') return i8(c - '0' + 52);
    if (c == '+') return 62;
    if (c == '/') return 63;
    if (c == '=') return 64;
    return -1;
}

pub fn resolveYamlBinary(data: []const u8): bool {
    let bits: usize = 0;
    let pad: usize = 0;
    for (c of data) {
        if (c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
        const v = base64Val(c);
        if (v < 0) return false;
        if (v == 64) {
            pad += 1;
            if (pad > 2) return false;
        } else {
            if (pad > 0) return false;
            bits += 6;
        }
    }
    return ((bits + pad * 6) % 8) == 0;
}

pub fn decodeBase64(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let bitlen: usize = 0;
    let bitbuf: u32 = 0;
    for (c of data) {
        if (c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
        const v = base64Val(c);
        if (v < 0) return error.InvalidBase64;
        if (v == 64) break;
        bitbuf = (bitbuf << 6) | u32(v);
        bitlen += 6;
        if (bitlen >= 8) {
            bitlen -= 8;
            const byte_val: u8 = u8((bitbuf >> u5(bitlen)) & 0xFF);
            try out.append(allocator, byte_val);
        }
    }
    return out.toOwnedSlice(allocator);
}

pub fn encodeBase64(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < bytes.len) {
        const b0: u32 = bytes[i];
        const has1 = (i + 1) < bytes.len;
        const has2 = (i + 2) < bytes.len;
        const b1: u32 = if (has1) bytes[i + 1] else 0;
        const b2: u32 = if (has2) bytes[i + 2] else 0;
        const triple: u32 = (b0 << 16) | (b1 << 8) | b2;
        try out.append(allocator, BASE64_MAP[(triple >> 18) & 0x3F]);
        try out.append(allocator, BASE64_MAP[(triple >> 12) & 0x3F]);
        try out.append(allocator, if (has1) BASE64_MAP[(triple >> 6) & 0x3F] else '=');
        try out.append(allocator, if (has2) BASE64_MAP[triple & 0x3F] else '=');
        i += 3;
    }
    return out.toOwnedSlice(allocator);
}

// --- Merge, Omap, Pairs, Set validators ---
pub fn resolveYamlMerge(data: []const u8): bool {
    return std.mem.eql(u8, data, "<<");
}

pub fn validateOmap(node: &YAMLNode): bool {
    if (node.kind != .SEQ) return false;
    for (i of 0..node.items.items.len) {
        const item = node.items.items[i];
        if (item.kind != .MAP || item.mappings.items.len != 1) return false;
        const ki = item.mappings.items[0].key orelse return false;
        for (j of 0..i) {
            const kj = node.items.items[j].mappings.items[0].key orelse return false;
            if (std.mem.eql(u8, ki.value, kj.value)) return false;
        }
    }
    return true;
}

pub fn validatePairs(node: &YAMLNode): bool {
    if (node.kind != .SEQ) return false;
    for (item of node.items.items) {
        if (item.kind != .MAP || item.mappings.items.len != 1) return false;
    }
    return true;
}

pub fn validateSet(node: &YAMLNode): bool {
    if (node.kind != .MAP) return false;
    for (m of node.mappings.items) {
        if (v := m.map_value) {
            if (v.kind == .SCALAR && !resolveYamlNull(v.value) && v.value.len > 0) return false;
        }
    }
    return true;
}

// --- Schema Tag Resolution ---
pub fn resolveTagKind(tag: []const u8): YamlTagKind {
    if (std.mem.eql(u8, tag, "tag:yaml.org,2002:str") || std.mem.eql(u8, tag, "!!str")) return .tag_str;
    if (std.mem.eql(u8, tag, "tag:yaml.org,2002:seq") || std.mem.eql(u8, tag, "!!seq")) return .tag_seq;
    if (std.mem.eql(u8, tag, "tag:yaml.org,2002:map") || std.mem.eql(u8, tag, "!!map")) return .tag_map;
    if (std.mem.eql(u8, tag, "tag:yaml.org,2002:null") || std.mem.eql(u8, tag, "!!null")) return .tag_null;
    if (std.mem.eql(u8, tag, "tag:yaml.org,2002:bool") || std.mem.eql(u8, tag, "!!bool")) return .tag_bool;
    if (std.mem.eql(u8, tag, "tag:yaml.org,2002:int") || std.mem.eql(u8, tag, "!!int")) return .tag_int;
    if (std.mem.eql(u8, tag, "tag:yaml.org,2002:float") || std.mem.eql(u8, tag, "!!float")) return .tag_float;
    if (std.mem.eql(u8, tag, "tag:yaml.org,2002:timestamp") || std.mem.eql(u8, tag, "!!timestamp")) return .tag_timestamp;
    if (std.mem.eql(u8, tag, "tag:yaml.org,2002:binary") || std.mem.eql(u8, tag, "!!binary")) return .tag_binary;
    if (std.mem.eql(u8, tag, "tag:yaml.org,2002:merge") || std.mem.eql(u8, tag, "!!merge")) return .tag_merge;
    if (std.mem.eql(u8, tag, "tag:yaml.org,2002:omap") || std.mem.eql(u8, tag, "!!omap")) return .tag_omap;
    if (std.mem.eql(u8, tag, "tag:yaml.org,2002:pairs") || std.mem.eql(u8, tag, "!!pairs")) return .tag_pairs;
    if (std.mem.eql(u8, tag, "tag:yaml.org,2002:set") || std.mem.eql(u8, tag, "!!set")) return .tag_set;
    return .tag_custom;
}

pub fn schemaSupportsTag(schema: SchemaKind, kind: YamlTagKind): bool {
    return switch (schema) {
        .FAILSAFE => kind == .tag_str || kind == .tag_seq || kind == .tag_map,
        .JSON, .CORE => kind == .tag_str || kind == .tag_seq || kind == .tag_map ||
            kind == .tag_null || kind == .tag_bool || kind == .tag_int || kind == .tag_float,
        .DEFAULT_SAFE, .DEFAULT_FULL => kind != .tag_custom,
    };
}
