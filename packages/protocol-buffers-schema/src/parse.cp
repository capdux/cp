// protocol-buffers-schema/src/parse.cp — 1:1 port of parse.js
const std = @import("std");
import { ManagedVec } from "cap:col";

import { tokenize } from "./tokenize.cp";

pub const MAX_RANGE: i64 = 0x1FFFFFFF;

pub const ParseError = error{
    UnexpectedToken,
    UnexpectedEof,
    MissingFieldName,
    MissingFieldType,
    MissingFieldTag,
    MissingClosingTag,
    InvalidSyntaxVersion,
    SyntaxNotFirst,
    InvalidEnumValue,
    InvalidExtensionsRange,
    DuplicateOption,
    InvalidOptimizeFor,
    ExtensionOutOfRange,
    InvalidPackedField,
    InvalidQualifiedType,
};

pub const PACKABLE_TYPES: [13][]const u8 = .{
    "int32", "int64", "uint32", "uint64", "sint32", "sint64", "bool",
    "fixed64", "sfixed64", "double",
    "fixed32", "sfixed32", "float",
};

pub const OptionValue = union(enum) {
    str: []const u8,
    boolean: bool,
    map: []const OptionEntry,
    list: []const []const OptionEntry,
};

pub struct OptionEntry { pub key: []const u8, pub value: OptionValue }
pub struct MapType { pub from: []const u8, pub to: []const u8 }
pub struct Extensions { pub from: i64, pub to: i64 }

pub struct Field {
    pub name: []const u8,
    pub field_type: []const u8,
    pub tag: i64,
    pub map: MapType? = null,
    pub oneof: ([]const u8)? = null,
    pub required: bool = false,
    pub repeated: bool = false,
    pub options: []const OptionEntry = &.{},
}

pub struct EnumValue { pub name: []const u8, pub value: i64, pub options: []const OptionEntry = &.{} }
pub struct Enum { pub name: []const u8, pub values: []const EnumValue = &.{}, pub options: []const OptionEntry = &.{} }
pub struct Extend { pub name: []const u8, pub message: ProtoMessage }

pub struct ProtoMessage {
    pub name: []const u8,
    pub options: []const OptionEntry = &.{},
    pub enums: []const Enum = &.{},
    pub extends_list: []const Extend = &.{},
    pub messages: []const ProtoMessage = &.{},
    pub fields: []const Field = &.{},
    pub extensions: Extensions? = null,
}

pub struct RpcMethod {
    pub name: []const u8,
    pub input_type: []const u8,
    pub output_type: []const u8,
    pub client_streaming: bool = false,
    pub server_streaming: bool = false,
    pub options: []const OptionEntry = &.{},
}

pub struct Service { pub name: []const u8, pub methods: []const RpcMethod = &.{}, pub options: []const OptionEntry = &.{} }

pub struct Schema {
    pub syntax: u8 = 3,
    pub package: ([]const u8)? = null,
    pub imports: []const []const u8 = &.{},
    pub enums: []const Enum = &.{},
    pub messages: []const ProtoMessage = &.{},
    pub options: []const OptionEntry = &.{},
    pub extends_list: []const Extend = &.{},
    pub services: []const Service = &.{},
    arena: *std.heap.ArenaAllocator,
    backing: std.mem.Allocator,

    pub fn deinit(*_) { _.arena.deinit(); _.backing.destroy(_.arena); }
}

struct TokenStream {
    items: std.ArrayListUnmanaged([]const u8),
    pos: usize = 0,
    alloc: std.mem.Allocator,

    pub fn len(): usize { return if (_.pos >= _.items.items.len) 0 else _.items.items.len - _.pos; }

    pub fn peek(): ([]const u8)? {
        if (_.pos >= _.items.items.len) return null;
        return _.items.items[_.pos];
    }

    pub fn peekAt(offset: usize): ([]const u8)? {
        if (_.pos + offset >= _.items.items.len) return null;
        return _.items.items[_.pos + offset];
    }

    pub fn shift(*_): ![]const u8 {
        if (_.pos >= _.items.items.len) return ParseError.UnexpectedEof;
        const tok = _.items.items[_.pos];
        _.pos += 1;
        return tok;
    }

    pub fn unshift(*_, tok: []const u8): !void {
        if (_.pos > 0) {
            _.pos -= 1;
            _.items.items[_.pos] = tok;
        } else {
            try _.items.insert(_.alloc, 0, tok);
        }
    }
}

fn eql(a: []const u8, b: []const u8): bool { return std.mem.eql(u8, a, b); }

fn copyTrimQuotes(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && s[start] == '"') start += 1;
    while (end > start && s[end - 1] == '"') end -= 1;
    let buf = try unsafe { alloc.alloc(u8, end - start) };
    @memcpy(buf, s[start..end]);
    return buf;
}

fn parseScalarOption(alloc: std.mem.Allocator, raw: []const u8): !OptionValue {
    if (eql(raw, "true")) return OptionValue{ .boolean = true };
    if (eql(raw, "false")) return OptionValue{ .boolean = false };
    const duped = try copyTrimQuotes(alloc, raw);
    return OptionValue{ .str = duped };
}

pub fn findOption(entries: []const OptionEntry, key: []const u8): OptionValue? {
    for (e of entries) {
        if (eql(e.key, key)) return e.value;
    }
    return null;
}

fn hasOptionKey(entries: []const OptionEntry, key: []const u8): bool {
    return findOption(entries, key) != null;
}

fn isPackablePrimitive(t: []const u8): bool {
    for (p of PACKABLE_TYPES) {
        if (eql(p, t)) return true;
    }
    return false;
}

fn setNestedOption(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(OptionEntry), path: []const []const u8, val: OptionValue): !void {
    if (path.len == 1) {
        for (i of 0..list.items.len) {
            if (eql(list.items[i].key, path[0])) {
                list.items[i].value = val;
                return;
            }
        }
        try list.append(alloc, OptionEntry{ .key = path[0], .value = val });
        return;
    }
    for (i of 0..list.items.len) {
        if (eql(list.items[i].key, path[0])) {
            let sub: std.ArrayListUnmanaged(OptionEntry) = .empty;
            switch (list.items[i].value) {
                .map => |existing| try sub.appendSlice(alloc, existing),
                else => {},
            }
            try setNestedOption(alloc, &sub, path[1..], val);
            list.items[i].value = OptionValue{ .map = try sub.toOwnedSlice(alloc) };
            return;
        }
    }
    let sub: std.ArrayListUnmanaged(OptionEntry) = .empty;
    try setNestedOption(alloc, &sub, path[1..], val);
    try list.append(alloc, OptionEntry{ .key = path[0], .value = OptionValue{ .map = try sub.toOwnedSlice(alloc) } });
}

fn onFieldOptionValue(alloc: std.mem.Allocator, ts: *TokenStream): !OptionValue {
    const first = try ts.shift();
    if (!eql(first, "{")) return OptionValue{ .str = first };
    let entries: std.ArrayListUnmanaged(OptionEntry) = .empty;
    let field_name: []const u8 = "";
    while (ts.len() > 0) {
        const tok = ts.peek() orelse break;
        if (eql(tok, "}")) {
            * = try ts.shift();
            return OptionValue{ .map = try entries.toOwnedSlice(alloc) };
        }
        if (eql(tok, ":")) {
            * = try ts.shift();
            const v = try onFieldOptionValue(alloc, ts);
            try entries.append(alloc, OptionEntry{ .key = field_name, .value = v });
        } else {
            field_name = try ts.shift();
        }
    }
    return OptionValue{ .map = try entries.toOwnedSlice(alloc) };
}

fn onFieldOptions(alloc: std.mem.Allocator, ts: *TokenStream): ![]OptionEntry {
    let opts: std.ArrayListUnmanaged(OptionEntry) = .empty;
    while (ts.len() > 0) {
        const tok = ts.peek() orelse break;
        if (eql(tok, "[") || eql(tok, ",")) {
            * = try ts.shift();
            let name = try ts.shift();
            if (eql(name, "(")) {
                name = try ts.shift();
                * = try ts.shift();
            }
            let path = ManagedVec<[]const u8>.init(alloc);
            try path.push(name);
            if (next := ts.peek()) {
                if (next.len > 0 && next[0] == '.') {
                    let it = std.mem.splitScalar(u8, next[1..], '.');
                    while (seg := it.next()) try path.push(seg);
                    * = try ts.shift();
                }
            }
            const eq = ts.peek() orelse return ParseError.UnexpectedEof;
            if (!eql(eq, "=")) return ParseError.UnexpectedToken;
            * = try ts.shift();
            const nextVal = ts.peek() orelse return ParseError.UnexpectedEof;
            if (eql(nextVal, "]")) return ParseError.UnexpectedToken;
            const val = try onFieldOptionValue(alloc, ts);
            try setNestedOption(alloc, &opts, path.items, val);
        } else if (eql(tok, "]")) {
            * = try ts.shift();
            return opts.toOwnedSlice(alloc);
        } else {
            return ParseError.UnexpectedToken;
        }
    }
    return ParseError.MissingClosingTag;
}

fn onField(alloc: std.mem.Allocator, ts: *TokenStream): !Field {
    let name: ([]const u8)? = null;
    let ftype: ([]const u8)? = null;
    let tag: i64 = -1;
    let map_info: MapType? = null;
    let required = false;
    let repeated = false;
    let options: []const OptionEntry = try unsafe { alloc.alloc(OptionEntry, 0) };

    while (ts.len() > 0) {
        const tok = ts.peek() orelse break;
        if (eql(tok, "=")) {
            * = try ts.shift();
            const num_s = try ts.shift();
            tag = std.fmt.parseInt(i64, num_s, 10) catch return ParseError.MissingFieldTag;
        } else if (eql(tok, "map")) {
            ftype = "map";
            * = try ts.shift();
            if (!eql(try ts.shift(), "<")) return ParseError.UnexpectedToken;
            const from_t = try ts.shift();
            if (!eql(try ts.shift(), ",")) return ParseError.UnexpectedToken;
            const to_t = try ts.shift();
            if (!eql(try ts.shift(), ">")) return ParseError.UnexpectedToken;
            map_info = MapType{ .from = from_t, .to = to_t };
            name = try ts.shift();
        } else if (eql(tok, "repeated") || eql(tok, "required") || eql(tok, "optional")) {
            const mod = try ts.shift();
            required = eql(mod, "required");
            repeated = eql(mod, "repeated");
            ftype = try ts.shift();
            name = try ts.shift();
        } else if (eql(tok, "[")) {
            options = try onFieldOptions(alloc, ts);
        } else if (eql(tok, ";")) {
            const final_name = name orelse return ParseError.MissingFieldName;
            const final_type = ftype orelse return ParseError.MissingFieldType;
            if (tag == -1) return ParseError.MissingFieldTag;
            * = try ts.shift();
            return Field{
                .name = final_name,
                .field_type = final_type,
                .tag = tag,
                .map = map_info,
                .oneof = null,
                .required = required,
                .repeated = repeated,
                .options = options,
            };
        } else {
            return ParseError.UnexpectedToken;
        }
    }
    return ParseError.MissingClosingTag;
}

fn onExtensions(ts: *TokenStream): !Extensions {
    * = try ts.shift();
    const from_s = try ts.shift();
    const from_v = std.fmt.parseInt(i64, from_s, 10) catch return ParseError.InvalidExtensionsRange;
    if (!eql(try ts.shift(), "to")) return ParseError.InvalidExtensionsRange;
    const to_s = try ts.shift();
    const to_v: i64 = if (eql(to_s, "max")) MAX_RANGE else (std.fmt.parseInt(i64, to_s, 10) catch return ParseError.InvalidExtensionsRange);
    if (!eql(try ts.shift(), ";")) return ParseError.InvalidExtensionsRange;
    return Extensions{ .from = from_v, .to = to_v };
}

fn onOptionMap(alloc: std.mem.Allocator, ts: *TokenStream): ![]OptionEntry {
    let entries: std.ArrayListUnmanaged(OptionEntry) = .empty;
    while (ts.len() > 0) {
        const tok = ts.peek() orelse break;
        if (eql(tok, "}")) {
            * = try ts.shift();
            return entries.toOwnedSlice(alloc);
        }
        const has_paren = eql(tok, "(");
        if (has_paren) * = try ts.shift();
        const key = try ts.shift();
        if (has_paren) {
            if (!eql(try ts.shift(), ")")) return ParseError.UnexpectedToken;
        }
        const sep = ts.peek() orelse return ParseError.UnexpectedEof;
        if (eql(sep, ":")) {
            if (hasOptionKey(entries.items, key)) return ParseError.DuplicateOption;
            * = try ts.shift();
            const raw = try ts.shift();
            const val: OptionValue = if (eql(raw, "{")) OptionValue{ .map = try onOptionMap(alloc, ts) } else try parseScalarOption(alloc, raw);
            try entries.append(alloc, OptionEntry{ .key = key, .value = val });
            if (semi := ts.peek()) {
                if (eql(semi, ";")) * = try ts.shift();
            }
        } else if (eql(sep, "{")) {
            * = try ts.shift();
            const sub = try onOptionMap(alloc, ts);
            let found_idx: usize? = null;
            for (i of 0..entries.items.len) {
                if (eql(entries.items[i].key, key)) { found_idx = i; break; }
            }
            if (idx := found_idx) {
                switch (entries.items[idx].value) {
                    .list => |existing| {
                        let lst: std.ArrayListUnmanaged([]const OptionEntry) = .empty;
                        try lst.appendSlice(alloc, existing);
                        try lst.append(alloc, sub);
                        entries.items[idx].value = OptionValue{ .list = try lst.toOwnedSlice(alloc) };
                    },
                    else => return ParseError.DuplicateOption,
                }
            } else {
                let lst = try unsafe { alloc.alloc([]const OptionEntry, 1) };
                lst[0] = sub;
                try entries.append(alloc, OptionEntry{ .key = key, .value = OptionValue{ .list = lst } });
            }
        } else {
            return ParseError.UnexpectedToken;
        }
    }
    return ParseError.MissingClosingTag;
}

fn onOption(alloc: std.mem.Allocator, ts: *TokenStream): !OptionEntry {
    let name: ([]const u8)? = null;
    let val: OptionValue = OptionValue{ .str = "" };

    while (ts.len() > 0) {
        const tok = ts.peek() orelse break;
        if (eql(tok, ";")) {
            * = try ts.shift();
            const final_name = name orelse return ParseError.UnexpectedToken;
            return OptionEntry{ .key = final_name, .value = val };
        }
        if (eql(tok, "option")) {
            * = try ts.shift();
            const has_paren = if (p := ts.peek()) eql(p, "(") else false;
            if (has_paren) * = try ts.shift();
            let opt_name = try ts.shift();
            if (has_paren) {
                if (!eql(try ts.shift(), ")")) return ParseError.UnexpectedToken;
            }
            if (next := ts.peek()) {
                if (next.len > 0 && next[0] == '.') {
                    const suffix = try ts.shift();
                    opt_name = try std.fmt.allocPrint(alloc, "{s}{s}", .{ opt_name, suffix });
                }
            }
            name = opt_name;
        } else if (eql(tok, "=")) {
            * = try ts.shift();
            const cur_name = name orelse return ParseError.UnexpectedToken;
            const raw = try ts.shift();
            if (eql(raw, "{")) {
                val = OptionValue{ .map = try onOptionMap(alloc, ts) };
            } else {
                val = try parseScalarOption(alloc, raw);
                if (eql(cur_name, "optimize_for")) {
                    switch (val) {
                        .str => |s| {
                            if (!eql(s, "SPEED") && !eql(s, "CODE_SIZE") && !eql(s, "LITE_RUNTIME")) {
                                return ParseError.InvalidOptimizeFor;
                            }
                        },
                        else => return ParseError.InvalidOptimizeFor,
                    }
                }
            }
        } else {
            return ParseError.UnexpectedToken;
        }
    }
    return ParseError.MissingClosingTag;
}

fn onEnumValue(alloc: std.mem.Allocator, ts: *TokenStream): !EnumValue? {
    if (ts.len() < 4) return ParseError.InvalidEnumValue;
    const t0 = ts.peek() orelse return ParseError.InvalidEnumValue;
    if (eql(t0, "reserved")) {
        * = try ts.shift();
        while (ts.len() > 0) {
            const cur = try ts.shift();
            if (eql(cur, ";")) return null;
        }
        return ParseError.MissingClosingTag;
    }
    const t1 = ts.peekAt(1) orelse return ParseError.InvalidEnumValue;
    const t3 = ts.peekAt(3) orelse return ParseError.InvalidEnumValue;
    if (!eql(t1, "=")) return ParseError.InvalidEnumValue;
    if (!eql(t3, ";") && !eql(t3, "[")) return ParseError.InvalidEnumValue;

    const name = try ts.shift();
    * = try ts.shift();
    const num_s = try ts.shift();
    const num_v = std.fmt.parseInt(i64, num_s, 10) catch return ParseError.InvalidEnumValue;
    let options: []const OptionEntry = try unsafe { alloc.alloc(OptionEntry, 0) };
    if (p := ts.peek()) {
        if (eql(p, "[")) options = try onFieldOptions(alloc, ts);
    }
    * = try ts.shift();
    return EnumValue{ .name = name, .value = num_v, .options = options };
}

fn onEnum(alloc: std.mem.Allocator, ts: *TokenStream): !Enum {
    * = try ts.shift();
    const name = try ts.shift();
    if (!eql(try ts.shift(), "{")) return ParseError.UnexpectedToken;
    let values: std.ArrayListUnmanaged(EnumValue) = .empty;
    let options: std.ArrayListUnmanaged(OptionEntry) = .empty;

    while (ts.len() > 0) {
        const tok = ts.peek() orelse break;
        if (eql(tok, "}")) {
            * = try ts.shift();
            if (semi := ts.peek()) {
                if (eql(semi, ";")) * = try ts.shift();
            }
            return Enum{
                .name = name,
                .values = try values.toOwnedSlice(alloc),
                .options = try options.toOwnedSlice(alloc),
            };
        }
        if (eql(tok, "option")) {
            const opt = try onOption(alloc, ts);
            try options.append(alloc, opt);
            continue;
        }
        if (ev := try onEnumValue(alloc, ts)) {
            try values.append(alloc, ev);
        }
    }
    return ParseError.MissingClosingTag;
}

fn onExtend(alloc: std.mem.Allocator, ts: *TokenStream): !Extend {
    const ext_name = ts.peekAt(1) orelse return ParseError.UnexpectedEof;
    const msg = try onMessage(alloc, ts);
    return Extend{ .name = ext_name, .message = msg };
}

fn onMessageBody(alloc: std.mem.Allocator, ts: *TokenStream, msg: *ProtoMessage): !void {
    let enums: std.ArrayListUnmanaged(Enum) = .empty;
    let options: std.ArrayListUnmanaged(OptionEntry) = .empty;
    let messages: std.ArrayListUnmanaged(ProtoMessage) = .empty;
    let fields: std.ArrayListUnmanaged(Field) = .empty;
    let ext_list: std.ArrayListUnmanaged(Extend) = .empty;
    let extensions: Extensions? = null;

    while (ts.len() > 0) {
        const tok = ts.peek() orelse break;
        if (eql(tok, "map") || eql(tok, "repeated") || eql(tok, "optional") || eql(tok, "required")) {
            try fields.append(alloc, try onField(alloc, ts));
        } else if (eql(tok, "enum")) {
            try enums.append(alloc, try onEnum(alloc, ts));
        } else if (eql(tok, "message")) {
            try messages.append(alloc, try onMessage(alloc, ts));
        } else if (eql(tok, "extensions")) {
            extensions = try onExtensions(ts);
        } else if (eql(tok, "oneof")) {
            * = try ts.shift();
            const oneof_name = try ts.shift();
            if (!eql(try ts.shift(), "{")) return ParseError.UnexpectedToken;
            while (ts.len() > 0) {
                const cur = ts.peek() orelse return ParseError.MissingClosingTag;
                if (eql(cur, "}")) break;
                try ts.unshift("optional");
                let f = try onField(alloc, ts);
                f.oneof = oneof_name;
                try fields.append(alloc, f);
            }
            if (!eql(try ts.shift(), "}")) return ParseError.MissingClosingTag;
        } else if (eql(tok, "extend")) {
            try ext_list.append(alloc, try onExtend(alloc, ts));
        } else if (eql(tok, ";")) {
            * = try ts.shift();
        } else if (eql(tok, "reserved")) {
            * = try ts.shift();
            while (ts.len() > 0) {
                const cur = ts.peek() orelse break;
                if (eql(cur, ";")) break;
                * = try ts.shift();
            }
        } else if (eql(tok, "option")) {
            const opt = try onOption(alloc, ts);
            if (hasOptionKey(options.items, opt.key)) return ParseError.DuplicateOption;
            try options.append(alloc, opt);
        } else {
            try ts.unshift("optional");
            try fields.append(alloc, try onField(alloc, ts));
        }
    }

    msg.enums = try enums.toOwnedSlice(alloc);
    msg.options = try options.toOwnedSlice(alloc);
    msg.messages = try messages.toOwnedSlice(alloc);
    msg.fields = try fields.toOwnedSlice(alloc);
    msg.extends_list = try ext_list.toOwnedSlice(alloc);
    msg.extensions = extensions;
}

fn onMessage(alloc: std.mem.Allocator, ts: *TokenStream): !ProtoMessage {
    * = try ts.shift();
    const name = try ts.shift();
    if (!eql(try ts.shift(), "{")) return ParseError.UnexpectedToken;

    let body_tokens = ManagedVec<[]const u8>.init(alloc);
    let lvl: usize = 1;
    while (ts.len() > 0) {
        const cur = ts.peek() orelse break;
        if (eql(cur, "{")) {
            lvl += 1;
        } else if (eql(cur, "}")) {
            lvl -= 1;
        }
        if (lvl == 0) {
            * = try ts.shift();
            let sub = TokenStream{ .items = body_tokens, .pos = 0, .alloc = alloc };
            let msg = ProtoMessage{ .name = name };
            try onMessageBody(alloc, &sub, &msg);
            return msg;
        }
        try body_tokens.push(try ts.shift());
    }
    return ParseError.MissingClosingTag;
}

fn onPackageName(ts: *TokenStream): ![]const u8 {
    * = try ts.shift();
    const name = try ts.shift();
    if (!eql(try ts.shift(), ";")) return ParseError.UnexpectedToken;
    return name;
}

fn onSyntaxVersion(ts: *TokenStream): !u8 {
    * = try ts.shift();
    if (!eql(try ts.shift(), "=")) return ParseError.UnexpectedToken;
    const ver = try ts.shift();
    let v: u8 = 0;
    if (eql(ver, "\"proto2\"")) {
        v = 2;
    } else if (eql(ver, "\"proto3\"")) {
        v = 3;
    } else {
        return ParseError.InvalidSyntaxVersion;
    }
    if (!eql(try ts.shift(), ";")) return ParseError.UnexpectedToken;
    return v;
}

fn onImport(alloc: std.mem.Allocator, ts: *TokenStream): ![]const u8 {
    * = try ts.shift();
    const raw = try ts.shift();
    const file = try copyTrimQuotes(alloc, raw);
    if (!eql(try ts.shift(), ";")) return ParseError.UnexpectedToken;
    return file;
}

fn onRpc(alloc: std.mem.Allocator, ts: *TokenStream): !RpcMethod {
    * = try ts.shift();
    const name = try ts.shift();
    let client_streaming = false;
    let server_streaming = false;

    if (!eql(try ts.shift(), "(")) return ParseError.UnexpectedToken;
    if (p := ts.peek()) {
        if (eql(p, "stream")) { * = try ts.shift(); client_streaming = true; }
    }
    const input_type = try ts.shift();
    if (!eql(try ts.shift(), ")")) return ParseError.UnexpectedToken;
    if (!eql(try ts.shift(), "returns")) return ParseError.UnexpectedToken;
    if (!eql(try ts.shift(), "(")) return ParseError.UnexpectedToken;
    if (p := ts.peek()) {
        if (eql(p, "stream")) { * = try ts.shift(); server_streaming = true; }
    }
    const output_type = try ts.shift();
    if (!eql(try ts.shift(), ")")) return ParseError.UnexpectedToken;

    if (p := ts.peek()) {
        if (eql(p, ";")) {
            * = try ts.shift();
            return RpcMethod{
                .name = name,
                .input_type = input_type,
                .output_type = output_type,
                .client_streaming = client_streaming,
                .server_streaming = server_streaming,
            };
        }
    }

    if (!eql(try ts.shift(), "{")) return ParseError.UnexpectedToken;
    let options: std.ArrayListUnmanaged(OptionEntry) = .empty;
    while (ts.len() > 0) {
        const tok = ts.peek() orelse break;
        if (eql(tok, "}")) {
            * = try ts.shift();
            if (semi := ts.peek()) {
                if (eql(semi, ";")) * = try ts.shift();
            }
            return RpcMethod{
                .name = name,
                .input_type = input_type,
                .output_type = output_type,
                .client_streaming = client_streaming,
                .server_streaming = server_streaming,
                .options = try options.toOwnedSlice(alloc),
            };
        }
        if (eql(tok, "option")) {
            const opt = try onOption(alloc, ts);
            if (hasOptionKey(options.items, opt.key)) return ParseError.DuplicateOption;
            try options.append(alloc, opt);
        } else {
            return ParseError.UnexpectedToken;
        }
    }
    return ParseError.MissingClosingTag;
}

fn onService(alloc: std.mem.Allocator, ts: *TokenStream): !Service {
    * = try ts.shift();
    const name = try ts.shift();
    if (!eql(try ts.shift(), "{")) return ParseError.UnexpectedToken;
    let methods: std.ArrayListUnmanaged(RpcMethod) = .empty;
    let options: std.ArrayListUnmanaged(OptionEntry) = .empty;

    while (ts.len() > 0) {
        const tok = ts.peek() orelse break;
        if (eql(tok, "}")) {
            * = try ts.shift();
            if (semi := ts.peek()) {
                if (eql(semi, ";")) * = try ts.shift();
            }
            return Service{
                .name = name,
                .methods = try methods.toOwnedSlice(alloc),
                .options = try options.toOwnedSlice(alloc),
            };
        }
        if (eql(tok, "option")) {
            const opt = try onOption(alloc, ts);
            if (hasOptionKey(options.items, opt.key)) return ParseError.DuplicateOption;
            try options.append(alloc, opt);
        } else if (eql(tok, "rpc")) {
            try methods.append(alloc, try onRpc(alloc, ts));
        } else {
            return ParseError.UnexpectedToken;
        }
    }
    return ParseError.MissingClosingTag;
}

fn hasEnumNamed(enums: []const Enum, name: []const u8): bool {
    for (en of enums) {
        if (eql(en.name, name)) return true;
    }
    return false;
}

pub fn parse(backing: std.mem.Allocator, input: []const u8): !Schema {
    let arena_ptr = try backing.create(std.heap.ArenaAllocator);
    arena_ptr.* = std.heap.ArenaAllocator.init(backing);
    errdefer {
        arena_ptr.deinit();
        backing.destroy(arena_ptr);
    }
    const alloc = arena_ptr.allocator();

    const raw_tokens = try tokenize(alloc, input);
    let token_list = ManagedVec<[]const u8>.init(alloc);
    for (t of raw_tokens) try token_list.push(t);

    let ts = TokenStream{ .items = token_list, .pos = 0, .alloc = alloc };

    let syntax: u8 = 3;
    let package_name: ([]const u8)? = null;
    let imports: std.ArrayListUnmanaged([]const u8) = .empty;
    let enums: std.ArrayListUnmanaged(Enum) = .empty;
    let messages: std.ArrayListUnmanaged(ProtoMessage) = .empty;
    let options: std.ArrayListUnmanaged(OptionEntry) = .empty;
    let ext_list: std.ArrayListUnmanaged(Extend) = .empty;
    let services: std.ArrayListUnmanaged(Service) = .empty;
    let first_line = true;

    while (ts.len() > 0) {
        const tok = ts.peek() orelse break;
        if (eql(tok, "package")) {
            package_name = try onPackageName(&ts);
        } else if (eql(tok, "syntax")) {
            if (!first_line) return ParseError.SyntaxNotFirst;
            syntax = try onSyntaxVersion(&ts);
        } else if (eql(tok, "message")) {
            try messages.append(alloc, try onMessage(alloc, &ts));
        } else if (eql(tok, "enum")) {
            try enums.append(alloc, try onEnum(alloc, &ts));
        } else if (eql(tok, "option")) {
            const opt = try onOption(alloc, &ts);
            if (hasOptionKey(options.items, opt.key)) return ParseError.DuplicateOption;
            try options.append(alloc, opt);
        } else if (eql(tok, "import")) {
            try imports.append(alloc, try onImport(alloc, &ts));
        } else if (eql(tok, "extend")) {
            try ext_list.append(alloc, try onExtend(alloc, &ts));
        } else if (eql(tok, "service")) {
            try services.append(alloc, try onService(alloc, &ts));
        } else {
            return ParseError.UnexpectedToken;
        }
        first_line = false;
    }

    // Propagate top-level extends into matching messages
    for (ext of ext_list.items) {
        for (i of 0..messages.items.len) {
            if (eql(messages.items[i].name, ext.name)) {
                let merged: std.ArrayListUnmanaged(Field) = .empty;
                try merged.appendSlice(alloc, messages.items[i].fields);
                for (f of ext.message.fields) {
                    const ext_range = messages.items[i].extensions orelse return ParseError.ExtensionOutOfRange;
                    if (f.tag < ext_range.from || f.tag > ext_range.to) return ParseError.ExtensionOutOfRange;
                    try merged.append(alloc, f);
                }
                messages.items[i].fields = try merged.toOwnedSlice(alloc);
            }
        }
    }

    // Validate [packed=true] fields against primitive numeric types and enums
    for (msg of messages.items) {
        for (f of msg.fields) {
            const packed_opt = findOption(f.options, "packed") orelse continue;
            const is_packed = switch (packed_opt) {
                .str => |s| eql(s, "true"),
                .boolean => |b| b,
                else => false,
            };
            if (!is_packed) continue;
            if (isPackablePrimitive(f.field_type)) continue;

            const dot = std.mem.indexOfScalar(u8, f.field_type, '.');
            if (dot == null) {
                if (hasEnumNamed(msg.enums, f.field_type)) continue;
            } else {
                const idx = dot.?;
                const msg_name = f.field_type[0..idx];
                const rest = f.field_type[idx + 1 ..];
                if (std.mem.indexOfScalar(u8, rest, '.') != null) return ParseError.InvalidQualifiedType;
                let found_enum = false;
                for (other of messages.items) {
                    if (eql(other.name, msg_name) && hasEnumNamed(other.enums, rest)) {
                        found_enum = true;
                        break;
                    }
                }
                if (found_enum) continue;
            }
            return ParseError.InvalidPackedField;
        }
    }

    return Schema{
        .syntax = syntax,
        .package = package_name,
        .imports = try imports.toOwnedSlice(alloc),
        .enums = try enums.toOwnedSlice(alloc),
        .messages = try messages.toOwnedSlice(alloc),
        .options = try options.toOwnedSlice(alloc),
        .extends_list = try ext_list.toOwnedSlice(alloc),
        .services = try services.toOwnedSlice(alloc),
        .arena = arena_ptr,
        .backing = backing,
    };
}
