// JSON serialization and deserialization for ConstValue and Value.
// Mirrors crates.io/async-graphql-value value_serde.rs.
const std = @import("std");
import { encodeCodepoint } from "cap:utf8";
import { Name, Number } from "./name.cp";
import { ConstValue, ConstValueKind, writeQuoted, writeBinary } from "./const_value.cp";
import { Value, ValueKind } from "./value.cp";

pub const RAW_VALUE_TOKEN: []const u8 = "$async_graphql::private::RawValue";

/// Serialize a ConstValue into standard JSON text (enums become JSON strings, binary becomes byte array).
pub fn constValueToJson(alloc: std.mem.Allocator, val: *const ConstValue): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try writeConstValueJson(alloc, val, &out);
    return try out.toOwnedSlice(alloc);
}

fn writeConstValueJson(alloc: std.mem.Allocator, val: *const ConstValue, out: *std.ArrayListUnmanaged(u8)): !void {
    switch (val.kind) {
        ConstValueKind.Null => try out.appendSlice(alloc, "null"),
        ConstValueKind.Number => try val.num_val.formatTo(alloc, out),
        ConstValueKind.Boolean => try out.appendSlice(alloc, if (val.bool_val) "true" else "false"),
        ConstValueKind.String => try writeQuoted(alloc, val.str_val, out),
        ConstValueKind.Enum => try writeQuoted(alloc, val.enum_val.asStr(), out),
        ConstValueKind.Binary => try writeBinary(alloc, val.bin_val, out),
        ConstValueKind.List => {
            try out.append(alloc, '[');
            let i: usize = 0;
            while (i < val.list_val.items.len) {
                if (i > 0) try out.append(alloc, ',');
                try writeConstValueJson(alloc, &val.list_val.items[i], out);
                i += 1;
            }
            try out.append(alloc, ']');
        },
        ConstValueKind.Object => {
            try out.append(alloc, '{');
            let i: usize = 0;
            while (i < val.obj_val.items.len) {
                if (i > 0) try out.append(alloc, ',');
                try writeQuoted(alloc, val.obj_val.items[i].key.asStr(), out);
                try out.append(alloc, ':');
                try writeConstValueJson(alloc, &val.obj_val.items[i].value, out);
                i += 1;
            }
            try out.append(alloc, '}');
        },
    }
}

/// Serialize a Value into JSON text (variables serialize as `{"$var": "<name>"}` or error if strict).
pub fn valueToJson(alloc: std.mem.Allocator, val: *const Value, allow_variables: bool): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try writeValueJson(alloc, val, allow_variables, &out);
    return try out.toOwnedSlice(alloc);
}

fn writeValueJson(alloc: std.mem.Allocator, val: *const Value, allow_variables: bool, out: *std.ArrayListUnmanaged(u8)): !void {
    switch (val.kind) {
        ValueKind.Variable => {
            if (!allow_variables) return error.CannotSerializeVariable;
            try out.appendSlice(alloc, "{\"$var\":");
            try writeQuoted(alloc, val.var_name.asStr(), out);
            try out.append(alloc, '}');
        },
        ValueKind.Null => try out.appendSlice(alloc, "null"),
        ValueKind.Number => try val.num_val.formatTo(alloc, out),
        ValueKind.Boolean => try out.appendSlice(alloc, if (val.bool_val) "true" else "false"),
        ValueKind.String => try writeQuoted(alloc, val.str_val, out),
        ValueKind.Enum => try writeQuoted(alloc, val.enum_val.asStr(), out),
        ValueKind.Binary => try writeBinary(alloc, val.bin_val, out),
        ValueKind.List => {
            try out.append(alloc, '[');
            let i: usize = 0;
            while (i < val.list_val.items.len) {
                if (i > 0) try out.append(alloc, ',');
                try writeValueJson(alloc, &val.list_val.items[i], allow_variables, out);
                i += 1;
            }
            try out.append(alloc, ']');
        },
        ValueKind.Object => {
            try out.append(alloc, '{');
            let i: usize = 0;
            while (i < val.obj_val.items.len) {
                if (i > 0) try out.append(alloc, ',');
                try writeQuoted(alloc, val.obj_val.items[i].key.asStr(), out);
                try out.append(alloc, ':');
                try writeValueJson(alloc, &val.obj_val.items[i].value, allow_variables, out);
                i += 1;
            }
            try out.append(alloc, '}');
        },
    }
}

/// Recursive-descent JSON parser producing `ConstValue`.
struct JsonReader {
    src: []const u8,
    pos: usize,

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn peek(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    fn parseHex4(*_): !u16 {
        if (_.pos + 4 > _.src.len) return error.InvalidEscape;
        let val: u16 = 0;
        let i: usize = 0;
        while (i < 4) {
            const c = _.src[_.pos + i];
            const d: u16 = if (c >= '0' && c <= '9') c - '0'
                else if (c >= 'a' && c <= 'f') c - 'a' + 10
                else if (c >= 'A' && c <= 'F') c - 'A' + 10
                else return error.InvalidEscape;
            val = (val << 4) | d;
            i += 1;
        }
        _.pos += 4;
        return val;
    }

    fn parseString(*_, alloc: std.mem.Allocator): ![]u8 {
        if (_.pos >= _.src.len || _.src[_.pos] != '"') return error.ExpectedString;
        _.pos += 1;
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') return try out.toOwnedSlice(alloc);
            if (c == '\\') {
                if (_.pos >= _.src.len) return error.UnexpectedEof;
                const esc = _.src[_.pos];
                _.pos += 1;
                switch (esc) {
                    '"' => try out.append(alloc, '"'),
                    '\\' => try out.append(alloc, '\\'),
                    '/' => try out.append(alloc, '/'),
                    'b' => try out.append(alloc, 0x08),
                    'f' => try out.append(alloc, 0x0c),
                    'n' => try out.append(alloc, '\n'),
                    'r' => try out.append(alloc, '\r'),
                    't' => try out.append(alloc, '\t'),
                    'u' => {
                        const hi = try _.parseHex4();
                        let cp: u32 = u32(hi);
                        if (hi >= 0xD800 && hi <= 0xDBFF) {
                            if (_.pos + 2 <= _.src.len && _.src[_.pos] == '\\' && _.src[_.pos + 1] == 'u') {
                                _.pos += 2;
                                const lo = try _.parseHex4();
                                if (lo >= 0xDC00 && lo <= 0xDFFF) {
                                    cp = 0x10000 + ((u32(hi - 0xD800) << 10) | u32(lo - 0xDC00));
                                }
                            }
                        }
                        let ubuf: [4]u8 = undefined;
                        const n = encodeCodepoint(cp, &ubuf);
                        try out.appendSlice(alloc, ubuf[0..n]);
                    },
                    else => return error.InvalidEscape,
                }
            } else {
                try out.append(alloc, c);
            }
        }
        return error.UnterminatedString;
    }

    fn parseNumber(*_): !Number {
        const start = _.pos;
        if (_.pos < _.src.len && _.src[_.pos] == '-') _.pos += 1;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if ((c >= '0' && c <= '9') || c == '.' || c == 'e' || c == 'E' || c == '+' || c == '-') {
                _.pos += 1;
            } else {
                break;
            }
        }
        return try Number.parse(_.src[start.._.pos]);
    }

    fn parseConstValue(*_, alloc: std.mem.Allocator, depth: usize): !ConstValue {
        if (depth > 128) return error.RecursionLimitExceeded;
        _.skipWs();
        const ch = _.peek() orelse return error.UnexpectedEof;

        if (ch == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos.._.pos + 4], "null")) {
                _.pos += 4;
                return ConstValue.nullValue();
            }
            return error.InvalidToken;
        }
        if (ch == 't') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos.._.pos + 4], "true")) {
                _.pos += 4;
                return ConstValue.fromBool(true);
            }
            return error.InvalidToken;
        }
        if (ch == 'f') {
            if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos.._.pos + 5], "false")) {
                _.pos += 5;
                return ConstValue.fromBool(false);
            }
            return error.InvalidToken;
        }
        if (ch == '"') {
            const s = try _.parseString(alloc);
            let v = ConstValue.nullValue();
            v.kind = ConstValueKind.String;
            v.str_val = s;
            return v;
        }
        if (ch == '[') {
            _.pos += 1;
            let list = ConstValue.emptyList();
            errdefer list.deinit(alloc);
            _.skipWs();
            if (_.peek() == ']') {
                _.pos += 1;
                return list;
            }
            while (true) {
                const elem = try _.parseConstValue(alloc, depth + 1);
                try list.listPush(alloc, elem);
                _.skipWs();
                const next = _.peek() orelse return error.UnexpectedEof;
                if (next == ']') {
                    _.pos += 1;
                    return list;
                }
                if (next != ',') return error.ExpectedComma;
                _.pos += 1;
            }
        }
        if (ch == '{') {
            _.pos += 1;
            let obj = ConstValue.emptyObject();
            errdefer obj.deinit(alloc);
            _.skipWs();
            if (_.peek() == '}') {
                _.pos += 1;
                return obj;
            }
            while (true) {
                _.skipWs();
                const key_s = try _.parseString(alloc);
                defer alloc.free(key_s);
                _.skipWs();
                if (_.peek() != ':') return error.ExpectedColon;
                _.pos += 1;
                let val = try _.parseConstValue(alloc, depth + 1);
                errdefer val.deinit(alloc);
                try obj.objectInsert(alloc, key_s, val);
                _.skipWs();
                const next = _.peek() orelse return error.UnexpectedEof;
                if (next == '}') {
                    _.pos += 1;
                    return obj;
                }
                if (next != ',') return error.ExpectedComma;
                _.pos += 1;
            }
        }
        if (ch == '-' || (ch >= '0' && ch <= '9')) {
            const num = try _.parseNumber();
            return ConstValue.fromNumber(num);
        }
        return error.InvalidToken;
    }
}

/// Parse a JSON string into a `ConstValue`.
pub fn constValueFromJson(alloc: std.mem.Allocator, json_str: []const u8): !ConstValue {
    let reader = JsonReader { src: json_str, pos: 0 };
    let val = try reader.parseConstValue(alloc, 0);
    errdefer val.deinit(alloc);
    reader.skipWs();
    if (reader.pos != reader.src.len) return error.TrailingCharacters;
    return val;
}

/// Parse a JSON string into a `Value`.
pub fn valueFromJson(alloc: std.mem.Allocator, json_str: []const u8): !Value {
    let cv = try constValueFromJson(alloc, json_str);
    defer cv.deinit(alloc);
    return try Value.fromConst(alloc, &cv);
}
