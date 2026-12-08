import { isSpace, isDigit, strEq, hexVal } from "cap:ascii";
const std = @import("std");

pub enum JsonKind {
    undef_val,
    null_val,
    bool_val,
    int_val,
    float_val,
    str_val,
    date_val,
    array_val,
    object_val,
}

pub struct JsonEntry {
    pub key: []const u8,
    pub value: JsonValue,
}

pub struct JsonValue {
    pub kind: JsonKind = JsonKind.null_val,
    pub bool_v: bool = false,
    pub int_v: i64 = 0,
    pub float_v: f64 = 0.0,
    pub str_v: []const u8 = "",
    pub date_ms: i64 = 0,
    pub arr_v: []const JsonValue = &.{},
    pub obj_v: []const JsonEntry = &.{},

    pub static fn undef(): JsonValue {
        return JsonValue{ .kind = JsonKind.undef_val };
    }

    pub static fn nullVal(): JsonValue {
        return JsonValue{ .kind = JsonKind.null_val };
    }

    pub static fn boolean(b: bool): JsonValue {
        return JsonValue{ .kind = JsonKind.bool_val, .bool_v = b };
    }

    pub static fn int(v: i64): JsonValue {
        return JsonValue{ .kind = JsonKind.int_val, .int_v = v, .float_v = @floatFromInt(v) };
    }

    pub static fn num(v: f64): JsonValue {
        return JsonValue{ .kind = JsonKind.float_val, .float_v = v };
    }

    pub static fn str(s: []const u8): JsonValue {
        return JsonValue{ .kind = JsonKind.str_val, .str_v = s };
    }

    pub static fn dateMs(ms: i64): JsonValue {
        return JsonValue{ .kind = JsonKind.date_val, .date_ms = ms };
    }

    pub static fn arr(items: []const JsonValue): JsonValue {
        return JsonValue{ .kind = JsonKind.array_val, .arr_v = items };
    }

    pub static fn obj(entries: []const JsonEntry): JsonValue {
        return JsonValue{ .kind = JsonKind.object_val, .obj_v = entries };
    }

    pub fn isNullOrUndef(): bool {
        return _.kind == JsonKind.null_val or _.kind == JsonKind.undef_val;
    }

    pub fn getField(key: []const u8): JsonValue? {
        if (_.kind != JsonKind.object_val) return null;
        for (e of _.obj_v) {
            if (strEq(e.key, key)) return e.value;
        }
        return null;
    }

    pub fn hasField(key: []const u8): bool {
        return _.getField(key) != null;
    }

    pub fn equal(other: JsonValue): bool {
        if (_.kind != other.kind) {
            if ((_.kind == JsonKind.int_val and other.kind == JsonKind.float_val) or
                (_.kind == JsonKind.float_val and other.kind == JsonKind.int_val))
            {
                const a = if (_.kind == JsonKind.int_val) @as(f64, @floatFromInt(_.int_v)) else _.float_v;
                const b = if (other.kind == JsonKind.int_val) @as(f64, @floatFromInt(other.int_v)) else other.float_v;
                return a == b;
            }
            return false;
        }
        return switch (_.kind) {
            .undef_val, .null_val => true,
            .bool_val => _.bool_v == other.bool_v,
            .int_val => _.int_v == other.int_v,
            .float_val => _.float_v == other.float_v,
            .str_val => strEq(_.str_v, other.str_v),
            .date_val => _.date_ms == other.date_ms,
            .array_val => blk: {
                if (_.arr_v.len != other.arr_v.len) break :blk false;
                for (i of 0.._.arr_v.len) {
                    const ui: usize = @intCast(i);
                    if (!_.arr_v[ui].equal(other.arr_v[ui])) break :blk false;
                }
                break :blk true;
            },
            .object_val => blk: {
                if (_.obj_v.len != other.obj_v.len) break :blk false;
                for (e of _.obj_v) {
                    const ov = other.getField(e.key) orelse break :blk false;
                    if (!e.value.equal(ov)) break :blk false;
                }
                break :blk true;
            },
        };
    }
}

pub struct SchemaLocation {
    pub schema_id: []const u8,
    pub json_pointer: []const u8,

    pub static fn root(schema_id: []const u8): SchemaLocation {
        return SchemaLocation{ .schema_id = schema_id, .json_pointer = "#" };
    }

    pub fn child(alloc: std.mem.Allocator, segment: []const u8): !SchemaLocation {
        let out: std.ArrayList(u8) = .empty;
        try out.appendSlice(alloc, _.json_pointer);
        try out.append(alloc, '/');
        for (c of segment) {
            if (c == '~') try out.appendSlice(alloc, "~0")
            else if (c == '/') try out.appendSlice(alloc, "~1")
            else try out.append(alloc, c);
        }
        return SchemaLocation{
            .schema_id = _.schema_id,
            .json_pointer = try out.toOwnedSlice(alloc),
        };
    }

    pub fn childIndex(alloc: std.mem.Allocator, idx: usize): !SchemaLocation {
        const ptr = try std.fmt.allocPrint(alloc, "{s}/{d}", .{ _.json_pointer, idx });
        return SchemaLocation{
            .schema_id = _.schema_id,
            .json_pointer = ptr,
        };
    }

    pub fn formatId(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ _.schema_id, _.json_pointer });
    }
}

struct JsonParser {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len and isSpace(_.src[_.pos])) _.pos += 1;
    }

    fn parseString(*_, alloc: std.mem.Allocator): ![]u8 {
        if (_.pos >= _.src.len or _.src[_.pos] != '"') return error.InvalidJson;
        _.pos += 1;
        let out: std.ArrayList(u8) = .empty;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') return out.toOwnedSlice(alloc);
            if (c == '\\') {
                if (_.pos >= _.src.len) return error.InvalidJson;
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
                        if (_.pos + 4 > _.src.len) return error.InvalidJson;
                        const h0 = hexVal(_.src[_.pos]) orelse return error.InvalidJson;
                        const h1 = hexVal(_.src[_.pos + 1]) orelse return error.InvalidJson;
                        const h2 = hexVal(_.src[_.pos + 2]) orelse return error.InvalidJson;
                        const h3 = hexVal(_.src[_.pos + 3]) orelse return error.InvalidJson;
                        const cp: u21 = (@as(u21, h0) << 12) | (@as(u21, h1) << 8) | (@as(u21, h2) << 4) | @as(u21, h3);
                        _.pos += 4;
                        let buf: [4]u8 = .{ @as(u8, 0), @as(u8, 0), @as(u8, 0), @as(u8, 0) };
                        const n = std.unicode.utf8Encode(cp, &buf) catch return error.InvalidJson;
                        try out.appendSlice(alloc, buf[0..n]);
                    },
                    else => return error.InvalidJson,
                }
            } else {
                try out.append(alloc, c);
            }
        }
        return error.InvalidJson;
    }

    fn parseNumber(*_): !JsonValue {
        const start = _.pos;
        if (_.pos < _.src.len and _.src[_.pos] == '-') _.pos += 1;
        while (_.pos < _.src.len and isDigit(_.src[_.pos])) _.pos += 1;
        let is_float = false;
        if (_.pos < _.src.len and _.src[_.pos] == '.') {
            is_float = true;
            _.pos += 1;
            while (_.pos < _.src.len and isDigit(_.src[_.pos])) _.pos += 1;
        }
        if (_.pos < _.src.len and (_.src[_.pos] == 'e' or _.src[_.pos] == 'E')) {
            is_float = true;
            _.pos += 1;
            if (_.pos < _.src.len and (_.src[_.pos] == '+' or _.src[_.pos] == '-')) _.pos += 1;
            while (_.pos < _.src.len and isDigit(_.src[_.pos])) _.pos += 1;
        }
        const slice = _.src[start.._.pos];
        if (!is_float) {
            const iv = std.fmt.parseInt(i64, slice, 10) catch {
                const fv = std.fmt.parseFloat(f64, slice) catch return error.InvalidJson;
                return JsonValue.num(fv);
            };
            return JsonValue.int(iv);
        }
        const fv = std.fmt.parseFloat(f64, slice) catch return error.InvalidJson;
        return JsonValue.num(fv);
    }

    fn parseValue(*_, alloc: std.mem.Allocator): !JsonValue {
        _.skipWs();
        if (_.pos >= _.src.len) return error.InvalidJson;
        const c = _.src[_.pos];
        if (c == '"') return JsonValue.str(try _.parseString(alloc));
        if (c == '{') {
            _.pos += 1;
            _.skipWs();
            let entries: std.ArrayList(JsonEntry) = .empty;
            if (_.pos < _.src.len and _.src[_.pos] == '}') {
                _.pos += 1;
                return JsonValue.obj(try entries.toOwnedSlice(alloc));
            }
            while (true) {
                _.skipWs();
                const k = try _.parseString(alloc);
                _.skipWs();
                if (_.pos >= _.src.len or _.src[_.pos] != ':') return error.InvalidJson;
                _.pos += 1;
                const v = try _.parseValue(alloc);
                try entries.append(alloc, JsonEntry{ .key = k, .value = v });
                _.skipWs();
                if (_.pos >= _.src.len) return error.InvalidJson;
                if (_.src[_.pos] == '}') { _.pos += 1; break; }
                if (_.src[_.pos] != ',') return error.InvalidJson;
                _.pos += 1;
            }
            return JsonValue.obj(try entries.toOwnedSlice(alloc));
        }
        if (c == '[') {
            _.pos += 1;
            _.skipWs();
            let items: std.ArrayList(JsonValue) = .empty;
            if (_.pos < _.src.len and _.src[_.pos] == ']') {
                _.pos += 1;
                return JsonValue.arr(try items.toOwnedSlice(alloc));
            }
            while (true) {
                const v = try _.parseValue(alloc);
                try items.append(alloc, v);
                _.skipWs();
                if (_.pos >= _.src.len) return error.InvalidJson;
                if (_.src[_.pos] == ']') { _.pos += 1; break; }
                if (_.src[_.pos] != ',') return error.InvalidJson;
                _.pos += 1;
            }
            return JsonValue.arr(try items.toOwnedSlice(alloc));
        }
        if (c == 't' and _.pos + 4 <= _.src.len and strEq(_.src[_.pos .. _.pos + 4], "true")) {
            _.pos += 4;
            return JsonValue.boolean(true);
        }
        if (c == 'f' and _.pos + 5 <= _.src.len and strEq(_.src[_.pos .. _.pos + 5], "false")) {
            _.pos += 5;
            return JsonValue.boolean(false);
        }
        if (c == 'n' and _.pos + 4 <= _.src.len and strEq(_.src[_.pos .. _.pos + 4], "null")) {
            _.pos += 4;
            return JsonValue.nullVal();
        }
        if (c == '-' or isDigit(c)) return _.parseNumber();
        return error.InvalidJson;
    }
}

pub fn parseJsonValue(alloc: std.mem.Allocator, src: []const u8): !JsonValue {
    let p = JsonParser{ .src = src, .pos = 0 };
    return p.parseValue(alloc);
}
