// packages/httpmock/src/common_util.cp
// Utilities, JsonValue DOM (parse, serialize, exact equality, partial/subset inclusion),
// generic Pool<T>, HTTP/1.1 wire codec, and string/file helpers.
// Mirrors crates.io/httpmock@0.9.0 src/common/{util.rs, pool.rs, http.rs}.
const std = @import("std");
import { isSpace, isDigit } from "cap:ascii";
import { encodeCodepoint } from "cap:utf8";
import { KeyValuePair, HttpMockRequest, HttpMockResponse, HttpMockBytes, statusReasonPhrase } from "./common_types.cp";

// ============================================================================
// JsonValue DOM with Parser, Serializer, Exact Equality, and Partial Inclusion
// ============================================================================

pub enum JsonTag: u8 {
    Null,
    Bool,
    Int,
    Float,
    String,
    Array,
    Object,
}

pub struct JsonField {
    key: []u8,
    value: JsonValue,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) alloc.free(_.key);
        _.key = "";
        _.value.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): JsonField! {
        const k = try alloc.dupe(u8, _.key);
        errdefer alloc.free(k);
        const v = try _.value.clone(alloc);
        return JsonField { key: k, value: v };
    }
}

pub struct JsonValue {
    tag: JsonTag = JsonTag.Null,
    bool_val: bool = false,
    int_val: i64 = 0,
    float_val: f64 = 0.0,
    str_val: []u8 = "",
    arr_val: std.ArrayListUnmanaged(JsonValue) = .empty,
    obj_val: std.ArrayListUnmanaged(JsonField) = .empty,

    pub static fn makeNull(): JsonValue {
        return JsonValue { tag: JsonTag.Null };
    }

    pub static fn makeBool(b: bool): JsonValue {
        return JsonValue { tag: JsonTag.Bool, bool_val: b };
    }

    pub static fn makeInt(n: i64): JsonValue {
        return JsonValue { tag: JsonTag.Int, int_val: n };
    }

    pub static fn makeFloat(f: f64): JsonValue {
        return JsonValue { tag: JsonTag.Float, float_val: f };
    }

    pub static fn makeString(alloc: std.mem.Allocator, s: []const u8): JsonValue! {
        return JsonValue {
            tag: JsonTag.String,
            str_val: try alloc.dupe(u8, s),
        };
    }

    pub static fn makeArray(): JsonValue {
        return JsonValue { tag: JsonTag.Array };
    }

    pub static fn makeObject(): JsonValue {
        return JsonValue { tag: JsonTag.Object };
    }

    pub static fn parse(alloc: std.mem.Allocator, src: []const u8): JsonValue! {
        let p = JsonParser { alloc: alloc, src: src, pos: 0, depth: 0 };
        p.skipWs();
        let val = try p.parseValue();
        errdefer val.deinit(alloc);
        p.skipWs();
        if (p.pos != p.src.len) {
            return error.InvalidJson;
        }
        return val;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.tag) {
            JsonTag.String => {
                if (_.str_val.len > 0) alloc.free(_.str_val);
                _.str_val = "";
            },
            JsonTag.Array => {
                for (*elem of _.arr_val.items) elem.deinit(alloc);
                _.arr_val.deinit(alloc);
            },
            JsonTag.Object => {
                for (*fld of _.obj_val.items) fld.deinit(alloc);
                _.obj_val.deinit(alloc);
            },
            else => {},
        }
        _.tag = JsonTag.Null;
    }

    pub fn clone(alloc: std.mem.Allocator): JsonValue! {
        switch (_.tag) {
            JsonTag.Null => return JsonValue.makeNull(),
            JsonTag.Bool => return JsonValue.makeBool(_.bool_val),
            JsonTag.Int => return JsonValue.makeInt(_.int_val),
            JsonTag.Float => return JsonValue.makeFloat(_.float_val),
            JsonTag.String => return try JsonValue.makeString(alloc, _.str_val),
            JsonTag.Array => {
                let out = JsonValue.makeArray();
                errdefer out.deinit(alloc);
                for (elem of _.arr_val.items) {
                    try out.arr_val.append(alloc, try elem.clone(alloc));
                }
                return out;
            },
            JsonTag.Object => {
                let out = JsonValue.makeObject();
                errdefer out.deinit(alloc);
                for (fld of _.obj_val.items) {
                    try out.obj_val.append(alloc, try fld.clone(alloc));
                }
                return out;
            },
        }
    }

    pub fn objectGet(key: []const u8): (*const JsonValue)? {
        if (_.tag != JsonTag.Object) return null;
        const items = _.obj_val.items;
        for (i of 0..items.len) {
            if (std.mem.eql(u8, items[i].key, key)) {
                return &items[i].value;
            }
        }
        return null;
    }

    pub fn objectPut(*_, alloc: std.mem.Allocator, key: []const u8, val: JsonValue): void! {
        if (_.tag != JsonTag.Object) return error.InvalidJson;
        for (*fld of _.obj_val.items) {
            if (std.mem.eql(u8, fld.key, key)) {
                fld.value.deinit(alloc);
                fld.value = val;
                return;
            }
        }
        const k = try alloc.dupe(u8, key);
        try _.obj_val.append(alloc, JsonField { key: k, value: val });
    }

    pub fn arrayPush(*_, alloc: std.mem.Allocator, val: JsonValue): void! {
        if (_.tag != JsonTag.Array) return error.InvalidJson;
        try _.arr_val.append(alloc, val);
    }

    /// Deep structural equality (JSON numbers compare numerically across Int/Float).
    pub fn equals(other: *const JsonValue): bool {
        if (_.tag == JsonTag.Int && other.tag == JsonTag.Float) {
            return (@as(f64, @floatFromInt(_.int_val))) == other.float_val;
        }
        if (_.tag == JsonTag.Float && other.tag == JsonTag.Int) {
            return _.float_val == (@as(f64, @floatFromInt(other.int_val)));
        }
        if (_.tag != other.tag) return false;
        switch (_.tag) {
            JsonTag.Null => return true,
            JsonTag.Bool => return _.bool_val == other.bool_val,
            JsonTag.Int => return _.int_val == other.int_val,
            JsonTag.Float => return _.float_val == other.float_val,
            JsonTag.String => return std.mem.eql(u8, _.str_val, other.str_val),
            JsonTag.Array => {
                if (_.arr_val.items.len != other.arr_val.items.len) return false;
                for (i of 0.._.arr_val.items.len) {
                    if (!_.arr_val.items[i].equals(&other.arr_val.items[i])) return false;
                }
                return true;
            },
            JsonTag.Object => {
                if (_.obj_val.items.len != other.obj_val.items.len) return false;
                for (fld of _.obj_val.items) {
                    const ov = other.objectGet(fld.key) ?? return false;
                    if (!fld.value.equals(ov)) return false;
                }
                return true;
            },
        }
    }

    /// Partial/subset JSON containment matching (`expected` is contained in `actual`).
    /// Mirrors `assert_json_diff::assert_json_include` used by `httpmock::JsonIncludesComparator`.
    pub fn isIncludedIn(actual: *const JsonValue): bool {
        switch (_.tag) {
            JsonTag.Null, JsonTag.Bool, JsonTag.Int, JsonTag.Float, JsonTag.String => {
                return _.equals(actual);
            },
            JsonTag.Object => {
                if (actual.tag != JsonTag.Object) return false;
                for (fld of _.obj_val.items) {
                    const av = actual.objectGet(fld.key) ?? return false;
                    if (!fld.value.isIncludedIn(av)) return false;
                }
                return true;
            },
            JsonTag.Array => {
                if (actual.tag != JsonTag.Array) return false;
                // Every expected element must be included in at least one actual element (order-agnostic subset)
                for (exp_elem of _.arr_val.items) {
                    let found = false;
                    for (act_elem of actual.arr_val.items) {
                        if (exp_elem.isIncludedIn(&act_elem)) {
                            found = true;
                            break;
                        }
                    }
                    if (!found) return false;
                }
                return true;
            },
        }
    }

    /// Serialize compact JSON string.
    pub fn stringify(alloc: std.mem.Allocator): []u8! {
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(alloc);
        try _.writeInto(alloc, &buf, false, 0);
        return try buf.toOwnedSlice(alloc);
    }

    /// Serialize pretty-printed JSON string (2-space indent, sorted keys for deterministic diffing).
    pub fn stringifyPretty(alloc: std.mem.Allocator): []u8! {
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(alloc);
        try _.writeInto(alloc, &buf, true, 0);
        return try buf.toOwnedSlice(alloc);
    }

    fn writeInto(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        pretty: bool,
        indent: usize,
    ): void! {
        switch (_.tag) {
            JsonTag.Null => try out.appendSlice(alloc, "null"),
            JsonTag.Bool => try out.appendSlice(alloc, if (_.bool_val) "true" else "false"),
            JsonTag.Int => {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{_.int_val});
                defer alloc.free(s);
                try out.appendSlice(alloc, s);
            },
            JsonTag.Float => {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{_.float_val});
                defer alloc.free(s);
                try out.appendSlice(alloc, s);
            },
            JsonTag.String => {
                try writeJsonEscapedString(alloc, out, _.str_val);
            },
            JsonTag.Array => {
                try out.append(alloc, '[');
                if (_.arr_val.items.len > 0) {
                    for (i of 0.._.arr_val.items.len) {
                        if (i > 0) try out.append(alloc, ',');
                        if (pretty) {
                            try out.append(alloc, '\n');
                            try appendSpaces(alloc, out, indent + 2);
                        }
                        try _.arr_val.items[i].writeInto(alloc, out, pretty, indent + 2);
                    }
                    if (pretty) {
                        try out.append(alloc, '\n');
                        try appendSpaces(alloc, out, indent);
                    }
                }
                try out.append(alloc, ']');
            },
            JsonTag.Object => {
                try out.append(alloc, '{');
                if (_.obj_val.items.len > 0) {
                    // Sort key indices for deterministic pretty output
                    let idxs = try alloc.alloc(usize, _.obj_val.items.len);
                    defer alloc.free(idxs);
                    for (i of 0.._.obj_val.items.len) idxs[i] = @as(usize, @intCast(i));
                    if (pretty && idxs.len > 1) {
                        let a: usize = 0;
                        while (a < idxs.len) : (a += 1) {
                            let b: usize = a + 1;
                            while (b < idxs.len) : (b += 1) {
                                if (std.mem.order(u8, _.obj_val.items[idxs[b]].key, _.obj_val.items[idxs[a]].key) == .lt) {
                                    const tmp = idxs[a];
                                    idxs[a] = idxs[b];
                                    idxs[b] = tmp;
                                }
                            }
                        }
                    }
                    for (pos of 0..idxs.len) {
                        if (pos > 0) try out.append(alloc, ',');
                        if (pretty) {
                            try out.append(alloc, '\n');
                            try appendSpaces(alloc, out, indent + 2);
                        }
                        const fld = _.obj_val.items[idxs[pos]];
                        try writeJsonEscapedString(alloc, out, fld.key);
                        try out.appendSlice(alloc, if (pretty) ": " else ":");
                        try fld.value.writeInto(alloc, out, pretty, indent + 2);
                    }
                    if (pretty) {
                        try out.append(alloc, '\n');
                        try appendSpaces(alloc, out, indent);
                    }
                }
                try out.append(alloc, '}');
            },
        }
    }
}

fn appendSpaces(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), count: usize): void! {
    let i: usize = 0;
    while (i < count) : (i += 1) {
        try out.append(alloc, ' ');
    }
}

pub fn writeJsonEscapedString(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    s: []const u8,
): void! {
    try out.append(alloc, '"');
    for (c of s) {
        switch (c) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            0x08 => try out.appendSlice(alloc, "\\b"),
            0x0C => try out.appendSlice(alloc, "\\f"),
            else => {
                if (c < 0x20) {
                    const hex = "0123456789abcdef";
                    try out.appendSlice(alloc, "\\u00");
                    try out.append(alloc, hex[c >> 4]);
                    try out.append(alloc, hex[c & 0x0F]);
                } else {
                    try out.append(alloc, c);
                }
            },
        }
    }
    try out.append(alloc, '"');
}

const JsonParser = struct {
    alloc: std.mem.Allocator,
    src: []const u8,
    pos: usize,
    depth: usize,

    fn skipWs(*_) {
        while (_.pos < _.src.len && isSpace(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    fn parseValue(*_): JsonValue! {
        _.depth += 1;
        if (_.depth > 128) return error.InvalidJson;
        defer _.depth -= 1;

        _.skipWs();
        if (_.pos >= _.src.len) return error.InvalidJson;
        const c = _.src[_.pos];
        switch (c) {
            'n' => {
                if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
                    _.pos += 4;
                    return JsonValue.makeNull();
                }
                return error.InvalidJson;
            },
            't' => {
                if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
                    _.pos += 4;
                    return JsonValue.makeBool(true);
                }
                return error.InvalidJson;
            },
            'f' => {
                if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
                    _.pos += 5;
                    return JsonValue.makeBool(false);
                }
                return error.InvalidJson;
            },
            '"' => {
                const s = try _.parseStringRaw();
                return JsonValue { tag: JsonTag.String, str_val: s };
            },
            '[' => return try _.parseArray(),
            '{' => return try _.parseObject(),
            '-', '0'...'9' => return try _.parseNumber(),
            else => return error.InvalidJson,
        }
    }

    fn parseStringRaw(*_): []u8! {
        if (_.pos >= _.src.len || _.src[_.pos] != '"') return error.InvalidJson;
        _.pos += 1;
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(_.alloc);

        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') {
                return try out.toOwnedSlice(_.alloc);
            }
            if (c == '\\') {
                if (_.pos >= _.src.len) return error.InvalidJson;
                const esc = _.src[_.pos];
                _.pos += 1;
                switch (esc) {
                    '"' => try out.append(_.alloc, '"'),
                    '\\' => try out.append(_.alloc, '\\'),
                    '/' => try out.append(_.alloc, '/'),
                    'b' => try out.append(_.alloc, 0x08),
                    'f' => try out.append(_.alloc, 0x0C),
                    'n' => try out.append(_.alloc, '\n'),
                    'r' => try out.append(_.alloc, '\r'),
                    't' => try out.append(_.alloc, '\t'),
                    'u' => {
                        if (_.pos + 4 > _.src.len) return error.InvalidJson;
                        const cp = std.fmt.parseInt(u21, _.src[_.pos .. _.pos + 4], 16) catch return error.InvalidJson;
                        _.pos += 4;
                        let ubuf: [4]u8 = undefined;
                        const n = encodeCodepoint(cp, &ubuf);
                        try out.appendSlice(_.alloc, ubuf[0..n]);
                    },
                    else => return error.InvalidJson,
                }
            } else {
                try out.append(_.alloc, c);
            }
        }
        return error.InvalidJson;
    }

    fn parseArray(*_): JsonValue! {
        _.pos += 1; // skip '['
        let arr = JsonValue.makeArray();
        errdefer arr.deinit(_.alloc);

        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == ']') {
            _.pos += 1;
            return arr;
        }
        while (true) {
            _.skipWs();
            const elem = try _.parseValue();
            try arr.arr_val.append(_.alloc, elem);
            _.skipWs();
            if (_.pos >= _.src.len) return error.InvalidJson;
            if (_.src[_.pos] == ',') {
                _.pos += 1;
                continue;
            }
            if (_.src[_.pos] == ']') {
                _.pos += 1;
                return arr;
            }
            return error.InvalidJson;
        }
    }

    fn parseObject(*_): JsonValue! {
        _.pos += 1; // skip '{'
        let obj = JsonValue.makeObject();
        errdefer obj.deinit(_.alloc);

        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == '}') {
            _.pos += 1;
            return obj;
        }
        while (true) {
            _.skipWs();
            const key = try _.parseStringRaw();
            errdefer _.alloc.free(key);
            _.skipWs();
            if (_.pos >= _.src.len || _.src[_.pos] != ':') return error.InvalidJson;
            _.pos += 1;
            _.skipWs();
            const val = try _.parseValue();
            try obj.obj_val.append(_.alloc, JsonField { key: key, value: val });
            _.skipWs();
            if (_.pos >= _.src.len) return error.InvalidJson;
            if (_.src[_.pos] == ',') {
                _.pos += 1;
                continue;
            }
            if (_.src[_.pos] == '}') {
                _.pos += 1;
                return obj;
            }
            return error.InvalidJson;
        }
    }

    fn parseNumber(*_): JsonValue! {
        const start = _.pos;
        let is_float = false;
        if (_.pos < _.src.len && _.src[_.pos] == '-') _.pos += 1;
        while (_.pos < _.src.len && isDigit(_.src[_.pos])) _.pos += 1;
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            is_float = true;
            _.pos += 1;
            while (_.pos < _.src.len && isDigit(_.src[_.pos])) _.pos += 1;
        }
        if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
            is_float = true;
            _.pos += 1;
            if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) _.pos += 1;
            while (_.pos < _.src.len && isDigit(_.src[_.pos])) _.pos += 1;
        }
        const slice = _.src[start.._.pos];
        if (slice.len == 0) return error.InvalidJson;
        if (is_float) {
            const f = std.fmt.parseFloat(f64, slice) catch return error.InvalidJson;
            return JsonValue.makeFloat(f);
        }
        if (iv := std.fmt.parseInt(i64, slice, 10) catch null) {
            return JsonValue.makeInt(iv);
        }
        const f = std.fmt.parseFloat(f64, slice) catch return error.InvalidJson;
        return JsonValue.makeFloat(f);
    }
};

// ============================================================================
// General Utilities (mirrors common/util.rs)
// ============================================================================

/// Convert a string to Title Case (e.g., "query parameter" -> "Query Parameter").
pub fn titleCase(alloc: std.mem.Allocator, s: []const u8): []u8! {
    let out = try alloc.alloc(u8, s.len);
    let cap_next = true;
    for (i of 0..s.len) {
        const c = s[i];
        if (isSpace(c) || c == '-' || c == '_') {
            out[i] = c;
            cap_next = true;
        } else if (cap_next) {
            out[i] = std.ascii.toUpper(c);
            cap_next = false;
        } else {
            out[i] = std.ascii.toLower(c);
        }
    }
    return out;
}

/// Returns true if an optional slice is null or empty.
pub fn isNoneOrEmpty(opt: ([]const u8)?): bool {
    if (s := opt) return s.len == 0;
    return true;
}

/// Resolve a test resource file path relative to current directory.
pub fn getTestResourceFilePath(alloc: std.mem.Allocator, relative_path: []const u8): []u8! {
    if (relative_path.len > 0 && relative_path[0] == '/') {
        return try alloc.dupe(u8, relative_path);
    }
    return try alloc.dupe(u8, relative_path);
}

// ============================================================================
// Object Pool (mirrors common/pool.rs)
// ============================================================================

/// Fixed-capacity reusable pool for `MockServer` instances or generic resources.
pub struct ServerSlotPool {
    alloc: std.mem.Allocator,
    available: std.ArrayListUnmanaged(usize) = .empty,
    next_id: usize = 0,
    max_size: usize = 16,

    pub static fn init(alloc: std.mem.Allocator, max_size: usize): ServerSlotPool {
        return ServerSlotPool {
            alloc: alloc,
            available: .empty,
            next_id: 0,
            max_size: if (max_size == 0) 1 else max_size,
        };
    }

    pub fn deinit(*_) {
        _.available.deinit(_.alloc);
    }

    pub fn acquire(*_): usize! {
        if (_.available.items.len > 0) {
            const last = _.available.items[_.available.items.len - 1];
            _.available.items.len -= 1;
            return last;
        }
        const id = _.next_id;
        _.next_id += 1;
        return id;
    }

    pub fn release(*_, slot_id: usize): void! {
        if (_.available.items.len < _.max_size) {
            try _.available.append(_.alloc, slot_id);
        }
    }

    pub fn availableCount(): usize {
        return _.available.items.len;
    }

    pub fn totalCreated(): usize {
        return _.next_id;
    }
}

// ============================================================================
// HTTP/1.1 Wire Format Codec & Client Helper (mirrors common/http.rs)
// ============================================================================

/// Serialize an `HttpMockRequest` to HTTP/1.1 wire format.
pub fn serializeHttp1Request(alloc: std.mem.Allocator, req: *const HttpMockRequest): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    const origin = try req.uri.formatOriginForm(alloc);
    defer alloc.free(origin);

    try out.appendSlice(alloc, req.method);
    try out.append(alloc, ' ');
    try out.appendSlice(alloc, origin);
    try out.appendSlice(alloc, " HTTP/1.1\r\n");

    let has_host = false;
    let has_cl = false;
    for (h of req.headers.items) {
        if (std.ascii.eqlIgnoreCase(h.key, "host")) has_host = true;
        if (std.ascii.eqlIgnoreCase(h.key, "content-length")) has_cl = true;
        try out.appendSlice(alloc, h.key);
        try out.appendSlice(alloc, ": ");
        try out.appendSlice(alloc, h.value);
        try out.appendSlice(alloc, "\r\n");
    }

    if (!has_host) {
        if (h := req.host()) {
            try out.appendSlice(alloc, "Host: ");
            try out.appendSlice(alloc, h);
            if (p := req.uri.port) {
                const ps = try std.fmt.allocPrint(alloc, ":{d}", .{p});
                defer alloc.free(ps);
                try out.appendSlice(alloc, ps);
            }
            try out.appendSlice(alloc, "\r\n");
        }
    }

    const body_slice = req.body.asSlice();
    if (!has_cl && body_slice.len > 0) {
        const cls = try std.fmt.allocPrint(alloc, "Content-Length: {d}\r\n", .{body_slice.len});
        defer alloc.free(cls);
        try out.appendSlice(alloc, cls);
    }

    try out.appendSlice(alloc, "\r\n");
    try out.appendSlice(alloc, body_slice);
    return try out.toOwnedSlice(alloc);
}

/// Parse an HTTP/1.1 wire request buffer into `HttpMockRequest`.
pub fn parseHttp1Request(alloc: std.mem.Allocator, raw: []const u8): HttpMockRequest! {
    const header_end = std.mem.indexOf(u8, raw, "\r\n\r\n") ?? return error.ProtocolError;
    const head = raw[0..header_end];
    const body = raw[header_end + 4 ..];

    const first_crlf = std.mem.indexOf(u8, head, "\r\n") ?? head.len;
    const req_line = head[0..first_crlf];

    const sp1 = std.mem.indexOfScalar(u8, req_line, ' ') ?? return error.ProtocolError;
    const method_str = req_line[0..sp1];
    const rest1 = req_line[sp1 + 1 ..];
    const sp2 = std.mem.indexOfScalar(u8, rest1, ' ') ?? rest1.len;
    const target = rest1[0..sp2];

    let req = try HttpMockRequest.init(alloc, method_str, target);
    errdefer req.deinit(alloc);

    if (first_crlf + 2 <= head.len) {
        let pos = first_crlf + 2;
        while (pos < head.len) {
            const next_crlf = std.mem.indexOfPos(u8, head, pos, "\r\n") ?? head.len;
            const line = head[pos..next_crlf];
            if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                const k = trimLineSpaces(line[0..colon]);
                const v = trimLineSpaces(line[colon + 1 ..]);
                try req.withHeader(alloc, k, v);
            }
            if (next_crlf >= head.len) break;
            pos = next_crlf + 2;
        }
    }

    if (body.len > 0) {
        try req.setBody(alloc, body);
    }
    return req;
}

/// Serialize an `HttpMockResponse` to HTTP/1.1 wire format.
pub fn serializeHttp1Response(alloc: std.mem.Allocator, resp: *const HttpMockResponse): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    const status_line = try std.fmt.allocPrint(
        alloc,
        "HTTP/1.1 {d} {s}\r\n",
        .{ resp.status, statusReasonPhrase(resp.status) },
    );
    defer alloc.free(status_line);
    try out.appendSlice(alloc, status_line);

    let has_cl = false;
    for (h of resp.headers.items) {
        if (std.ascii.eqlIgnoreCase(h.key, "content-length")) has_cl = true;
        try out.appendSlice(alloc, h.key);
        try out.appendSlice(alloc, ": ");
        try out.appendSlice(alloc, h.value);
        try out.appendSlice(alloc, "\r\n");
    }

    const body_slice = resp.body.asSlice();
    if (!has_cl) {
        const cls = try std.fmt.allocPrint(alloc, "Content-Length: {d}\r\n", .{body_slice.len});
        defer alloc.free(cls);
        try out.appendSlice(alloc, cls);
    }

    try out.appendSlice(alloc, "\r\n");
    try out.appendSlice(alloc, body_slice);
    return try out.toOwnedSlice(alloc);
}

/// Parse an HTTP/1.1 wire response buffer into `HttpMockResponse`.
pub fn parseHttp1Response(alloc: std.mem.Allocator, raw: []const u8): HttpMockResponse! {
    const header_end = std.mem.indexOf(u8, raw, "\r\n\r\n") ?? return error.ProtocolError;
    const head = raw[0..header_end];
    const body = raw[header_end + 4 ..];

    const first_crlf = std.mem.indexOf(u8, head, "\r\n") ?? head.len;
    const status_line = head[0..first_crlf];

    const sp1 = std.mem.indexOfScalar(u8, status_line, ' ') ?? return error.ProtocolError;
    const after_ver = status_line[sp1 + 1 ..];
    const sp2 = std.mem.indexOfScalar(u8, after_ver, ' ') ?? after_ver.len;
    const code = std.fmt.parseInt(u16, after_ver[0..sp2], 10) catch return error.InvalidStatusCode;

    let resp = HttpMockResponse {
        status: code,
        headers: .empty,
        body: HttpMockBytes.empty(),
    };
    errdefer resp.deinit(alloc);

    if (first_crlf + 2 <= head.len) {
        let pos = first_crlf + 2;
        while (pos < head.len) {
            const next_crlf = std.mem.indexOfPos(u8, head, pos, "\r\n") ?? head.len;
            const line = head[pos..next_crlf];
            if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                const k = trimLineSpaces(line[0..colon]);
                const v = trimLineSpaces(line[colon + 1 ..]);
                try resp.headers.append(alloc, try KeyValuePair.init(alloc, k, v));
            }
            if (next_crlf >= head.len) break;
            pos = next_crlf + 2;
        }
    }

    if (body.len > 0) {
        resp.body = try HttpMockBytes.fromSlice(alloc, body);
    }
    return resp;
}

fn trimLineSpaces(s: []const u8): []const u8 {
    let a: usize = 0;
    let b: usize = s.len;
    while (a < b && (s[a] == ' ' || s[a] == '\t')) a += 1;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) b -= 1;
    return s[a..b];
}
