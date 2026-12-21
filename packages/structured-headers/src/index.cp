// Source: npm/structured-headers@2.1.1 (https://github.com/evert/structured-header, MIT) | Upstream LOC: 808 -> CP LOC: 854 (105.7%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const MAX_INTEGER: i64 = 999_999_999_999_999;
pub const MIN_INTEGER: i64 = -999_999_999_999_999;

pub error ParseError {
    UnexpectedEndOfInput,
    UnexpectedCharacter,
    TrailingComma,
    TrailingCharacters,
    InvalidInteger,
    InvalidDecimal,
    IntegerOverflow,
    DecimalOverflow,
    InvalidString,
    InvalidEscape,
    InvalidDisplayString,
    InvalidUtf8,
    InvalidToken,
    InvalidByteSequence,
    InvalidBoolean,
    InvalidDate,
    InvalidKey,
    UnterminatedInnerList,
    ExpectedInnerListSeparator,
}

pub error SerializeError {
    IntegerOutOfRange,
    DecimalOutOfRange,
    NonAsciiString,
    InvalidToken,
    InvalidKey,
}

pub union(enum) BareItem {
    integer: i64,
    decimal: f64,
    string: []u8,
    token: []u8,
    bytes: []u8,
    boolean: bool,
    date: i64,
    display_string: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .string => |s| unsafe { alloc.free(s) },
            .token => |t| unsafe { alloc.free(t) },
            .bytes => |b| unsafe { alloc.free(b) },
            .display_string => |d| unsafe { alloc.free(d) },
            else => {},
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !BareItem {
        return switch (_) {
            .integer => |v| .{ .integer = v },
            .decimal => |v| .{ .decimal = v },
            .boolean => |v| .{ .boolean = v },
            .date => |v| .{ .date = v },
            .string => |s| .{ .string = try unsafe { alloc.dupe(u8, s) } },
            .token => |t| .{ .token = try unsafe { alloc.dupe(u8, t) } },
            .bytes => |b| .{ .bytes = try unsafe { alloc.dupe(u8, b) } },
            .display_string => |d| .{ .display_string = try unsafe { alloc.dupe(u8, d) } },
        };
    }
}

pub struct Param {
    key: []u8,
    value: BareItem,
}

pub struct Parameters {
    entries: std.ArrayList(Param),

    pub static fn init(): Parameters {
        return .{ .entries = std.ArrayList(Param).empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (e in _.entries.items) {
            unsafe { alloc.free(e.key); }
            let v = e.value;
            v.deinit(alloc);
        }
        _.entries.deinit(alloc);
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: []const u8, value: BareItem): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                _.entries.items[i].value.deinit(alloc);
                _.entries.items[i].value = value;
                return;
            }
            i += 1;
        }
        try _.entries.append(alloc, .{ .key = try unsafe { alloc.dupe(u8, key) }, .value = value });
    }

    pub fn get(key: []const u8): BareItem? {
        for (e in _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) return e.value;
        }
        return null;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}

pub struct Item {
    value: BareItem,
    params: Parameters,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
        _.params.deinit(alloc);
    }
}

pub struct InnerList {
    items: std.ArrayList(Item),
    params: Parameters,

    pub static fn init(): InnerList {
        return .{ .items = std.ArrayList(Item).empty, .params = Parameters.init() };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit(alloc);
            i += 1;
        }
        _.items.deinit(alloc);
        _.params.deinit(alloc);
    }
}

pub union(enum) Member {
    item: Item,
    inner_list: InnerList,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .item => |*it| it.deinit(alloc),
            .inner_list => |*il| il.deinit(alloc),
        }
    }

    pub fn isInnerList(): bool {
        return switch (_) {
            .inner_list => true,
            .item => false,
        };
    }
}

pub struct List {
    members: std.ArrayList(Member),

    pub static fn init(): List {
        return .{ .members = std.ArrayList(Member).empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.members.items.len) {
            _.members.items[i].deinit(alloc);
            i += 1;
        }
        _.members.deinit(alloc);
    }

    pub fn len(): usize {
        return _.members.items.len;
    }
}

pub struct DictEntry {
    key: []u8,
    member: Member,
}

pub struct Dictionary {
    entries: std.ArrayList(DictEntry),

    pub static fn init(): Dictionary {
        return .{ .entries = std.ArrayList(DictEntry).empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            unsafe { alloc.free(_.entries.items[i].key); }
            _.entries.items[i].member.deinit(alloc);
            i += 1;
        }
        _.entries.deinit(alloc);
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: []const u8, member: Member): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                _.entries.items[i].member.deinit(alloc);
                _.entries.items[i].member = member;
                return;
            }
            i += 1;
        }
        try _.entries.append(alloc, .{ .key = try unsafe { alloc.dupe(u8, key) }, .member = member });
    }

    pub fn get(key: []const u8): Member? {
        for (e in _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) return e.member;
        }
        return null;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}

pub fn isAscii(str: []const u8): bool {
    for (c in str) {
        if (c < 0x20 || c > 0x7e) return false;
    }
    return true;
}

pub fn isDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

pub fn isTokenFirst(c: u8): bool {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '*';
}

pub fn isTokenChar(c: u8): bool {
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) return true;
    return switch (c) {
        ':', '/', '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => true,
        else => false,
    };
}

pub fn isValidTokenStr(str: []const u8): bool {
    if (str.len == 0 || !isTokenFirst(str[0])) return false;
    for (c in str[1..]) {
        if (!isTokenChar(c)) return false;
    }
    return true;
}

pub fn isKeyFirst(c: u8): bool {
    return (c >= 'a' && c <= 'z') || c == '*';
}

pub fn isKeyChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == '*';
}

pub fn isValidKeyStr(str: []const u8): bool {
    if (str.len == 0 || !isKeyFirst(str[0])) return false;
    for (c in str[1..]) {
        if (!isKeyChar(c)) return false;
    }
    return true;
}

fn isBase64Char(c: u8): bool {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+' || c == '/' || c == '=';
}

fn lowerHexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return null;
}

pub fn encodeBase64(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    const enc_len = std.base64.standard.Encoder.calcSize(bytes.len);
    const buf = try unsafe { alloc.alloc(u8, enc_len) };
    * = std.base64.standard.Encoder.encode(buf, bytes);
    return buf;
}

pub fn decodeBase64(alloc: std.mem.Allocator, b64: []const u8): ![]u8 {
    for (c in b64) {
        if (!isBase64Char(c)) return ParseError.InvalidByteSequence;
    }
    const dec_len = std.base64.standard.Decoder.calcSizeForSlice(b64) catch return ParseError.InvalidByteSequence;
    const buf = try unsafe { alloc.alloc(u8, dec_len) };
    errdefer { unsafe { alloc.free(buf); } }
    std.base64.standard.Decoder.decode(buf, b64) catch return ParseError.InvalidByteSequence;
    return buf;
}

pub struct Parser {
    alloc: std.mem.Allocator,
    input: []const u8,
    pos: usize,

    pub static fn init(alloc: std.mem.Allocator, input: []const u8): Parser {
        return .{ .alloc = alloc, .input = input, .pos = 0 };
    }

    fn eof(): bool {
        return _.pos >= _.input.len;
    }

    fn lookChar(): u8? {
        if (_.pos >= _.input.len) return null;
        return _.input[_.pos];
    }

    fn getChar(*_): !u8 {
        if (_.pos >= _.input.len) return ParseError.UnexpectedEndOfInput;
        const c = _.input[_.pos];
        _.pos += 1;
        return c;
    }

    fn expectChar(expected: u8): !void {
        if (c := _.lookChar()) {
            if (c == expected) return;
        }
        return ParseError.UnexpectedCharacter;
    }

    fn skipWS(*_) {
        while (_.pos < _.input.len && _.input[_.pos] == ' ') {
            _.pos += 1;
        }
    }

    fn skipOWS(*_) {
        while (_.pos < _.input.len && (_.input[_.pos] == ' ' || _.input[_.pos] == '\t')) {
            _.pos += 1;
        }
    }

    fn checkTrail(*_): !void {
        _.skipWS();
        if (!_.eof()) return ParseError.TrailingCharacters;
    }

    pub fn parseDictionary(*_): !Dictionary {
        _.skipWS();
        let dict = Dictionary.init();
        errdefer dict.deinit(_.alloc);

        while (!_.eof()) {
            const key = try _.parseKey();
            let member: Member = undefined;
            if (c := _.lookChar()) {
                if (c == '=') {
                    _.pos += 1;
                    member = try _.parseItemOrInnerList();
                } else {
                    const params = try _.parseParameters();
                    member = .{ .item = .{ .value = .{ .boolean = true }, .params = params } };
                }
            } else {
                member = .{ .item = .{ .value = .{ .boolean = true }, .params = Parameters.init() } };
            }
            try dict.set(_.alloc, key, member);
            _.skipOWS();
            if (_.eof()) return dict;
            try _.expectChar(',');
            _.pos += 1;
            _.skipOWS();
            if (_.eof()) return ParseError.TrailingComma;
        }
        return dict;
    }

    pub fn parseList(*_): !List {
        _.skipWS();
        let list = List.init();
        errdefer list.deinit(_.alloc);

        while (!_.eof()) {
            const member = try _.parseItemOrInnerList();
            try list.members.append(_.alloc, member);
            _.skipOWS();
            if (_.eof()) return list;
            try _.expectChar(',');
            _.pos += 1;
            _.skipOWS();
            if (_.eof()) return ParseError.TrailingComma;
        }
        return list;
    }

    pub fn parseItem(*_, standalone: bool): !Item {
        if (standalone) _.skipWS();
        let bare = try _.parseBareItem();
        errdefer bare.deinit(_.alloc);
        let params = try _.parseParameters();
        errdefer params.deinit(_.alloc);
        if (standalone) try _.checkTrail();
        return .{ .value = bare, .params = params };
    }

    fn parseItemOrInnerList(*_): !Member {
        if (c := _.lookChar()) {
            if (c == '(') return .{ .inner_list = try _.parseInnerList() };
        }
        return .{ .item = try _.parseItem(false) };
    }

    fn parseInnerList(*_): !InnerList {
        try _.expectChar('(');
        _.pos += 1;
        let inner = InnerList.init();
        errdefer inner.deinit(_.alloc);

        while (!_.eof()) {
            _.skipWS();
            if (c := _.lookChar()) {
                if (c == ')') {
                    _.pos += 1;
                    inner.params = try _.parseParameters();
                    return inner;
                }
            }
            const item = try _.parseItem(false);
            try inner.items.append(_.alloc, item);
            if (next := _.lookChar()) {
                if (next != ' ' && next != ')') return ParseError.ExpectedInnerListSeparator;
            } else {
                return ParseError.UnterminatedInnerList;
            }
        }
        return ParseError.UnterminatedInnerList;
    }

    fn parseBareItem(*_): !BareItem {
        const c = _.lookChar() ?? return ParseError.UnexpectedEndOfInput;
        if (c == '-' || isDigit(c)) return _.parseIntegerOrDecimal();
        if (c == '"') return .{ .string = try _.parseString() };
        if (isTokenFirst(c)) return .{ .token = try _.parseToken() };
        if (c == ':') return .{ .bytes = try _.parseByteSequence() };
        if (c == '?') return .{ .boolean = try _.parseBoolean() };
        if (c == '@') return .{ .date = try _.parseDate() };
        if (c == '%') return .{ .display_string = try _.parseDisplayString() };
        return ParseError.UnexpectedCharacter;
    }

    fn parseParameters(*_): !Parameters {
        let params = Parameters.init();
        errdefer params.deinit(_.alloc);
        while (!_.eof()) {
            const c = _.lookChar() ?? break;
            if (c != ';') break;
            _.pos += 1;
            _.skipWS();
            const key = try _.parseKey();
            let val: BareItem = .{ .boolean = true };
            if (eq := _.lookChar()) {
                if (eq == '=') {
                    _.pos += 1;
                    val = try _.parseBareItem();
                }
            }
            try params.set(_.alloc, key, val);
        }
        return params;
    }

    fn parseIntegerOrDecimal(*_): !BareItem {
        let is_decimal = false;
        let sign: i64 = 1;
        if (c := _.lookChar()) {
            if (c == '-') {
                sign = -1;
                _.pos += 1;
            }
        }
        const first = _.lookChar() ?? return ParseError.InvalidInteger;
        if (!isDigit(first)) return ParseError.InvalidInteger;

        let buf: [20]u8 = undefined;
        let len: usize = 0;
        let dot_pos: usize = 0;

        while (!_.eof()) {
            const ch = try _.getChar();
            if (isDigit(ch)) {
                if (len >= 16) return if (is_decimal) ParseError.DecimalOverflow else ParseError.IntegerOverflow;
                buf[len] = ch;
                len += 1;
            } else if (!is_decimal && ch == '.') {
                if (len > 12) return ParseError.DecimalOverflow;
                dot_pos = len;
                buf[len] = '.';
                len += 1;
                is_decimal = true;
            } else {
                _.pos -= 1;
                break;
            }
            if (!is_decimal && len > 15) return ParseError.IntegerOverflow;
            if (is_decimal && len > 16) return ParseError.DecimalOverflow;
        }

        const num_str = buf[0..len];
        if (!is_decimal) {
            const v = std.fmt.parseInt(i64, num_str, 10) catch return ParseError.InvalidInteger;
            return .{ .integer = v * sign };
        }
        if (len == 0 || num_str[len - 1] == '.') return ParseError.InvalidDecimal;
        const frac_len = len - dot_pos - 1;
        if (frac_len > 3) return ParseError.DecimalOverflow;
        const f = std.fmt.parseFloat(f64, num_str) catch return ParseError.InvalidDecimal;
        return .{ .decimal = f * @as(f64, @floatFromInt(sign)) };
    }

    fn parseString(*_): ![]u8 {
        try _.expectChar('"');
        _.pos += 1;
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(_.alloc);

        while (!_.eof()) {
            const ch = try _.getChar();
            if (ch == '\\') {
                if (_.eof()) return ParseError.UnexpectedEndOfInput;
                const next = try _.getChar();
                if (next != '\\' && next != '"') return ParseError.InvalidEscape;
                try out.append(_.alloc, next);
            } else if (ch == '"') {
                return out.toOwnedSlice(_.alloc);
            } else if (ch < 0x20 || ch > 0x7e) {
                return ParseError.InvalidString;
            } else {
                try out.append(_.alloc, ch);
            }
        }
        return ParseError.UnexpectedEndOfInput;
    }

    fn parseDisplayString(*_): ![]u8 {
        if (_.pos + 2 > _.input.len || _.input[_.pos] != '%' || _.input[_.pos + 1] != '"') {
            return ParseError.InvalidDisplayString;
        }
        _.pos += 2;
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(_.alloc);

        while (!_.eof()) {
            const ch = try _.getChar();
            if (ch <= 0x1f || ch >= 0x7f) return ParseError.InvalidDisplayString;
            if (ch == '%') {
                if (_.pos + 2 > _.input.len) return ParseError.InvalidDisplayString;
                const hi = lowerHexVal(_.input[_.pos]) ?? return ParseError.InvalidDisplayString;
                const lo = lowerHexVal(_.input[_.pos + 1]) ?? return ParseError.InvalidDisplayString;
                _.pos += 2;
                try out.append(_.alloc, (hi << 4) | lo);
                continue;
            }
            if (ch == '"') {
                if (!std.unicode.utf8ValidateSlice(out.items)) return ParseError.InvalidUtf8;
                return out.toOwnedSlice(_.alloc);
            }
            try out.append(_.alloc, ch);
        }
        return ParseError.UnexpectedEndOfInput;
    }

    fn parseToken(*_): ![]u8 {
        const start = _.pos;
        while (!_.eof()) {
            const c = _.lookChar() ?? break;
            if (!isTokenChar(c)) break;
            _.pos += 1;
        }
        return unsafe { _.alloc.dupe(u8, _.input[start.._.pos]) };
    }

    fn parseByteSequence(*_): ![]u8 {
        try _.expectChar(':');
        _.pos += 1;
        const end_rel = std.mem.indexOfScalar(u8, _.input[_.pos..], ':') ?? return ParseError.InvalidByteSequence;
        const b64 = _.input[_.pos .. _.pos + end_rel];
        _.pos += end_rel + 1;
        return decodeBase64(_.alloc, b64);
    }

    fn parseBoolean(*_): !bool {
        try _.expectChar('?');
        _.pos += 1;
        const ch = try _.getChar();
        if (ch == '1') return true;
        if (ch == '0') return false;
        return ParseError.InvalidBoolean;
    }

    fn parseDate(*_): !i64 {
        try _.expectChar('@');
        _.pos += 1;
        let sign: i64 = 1;
        if (c := _.lookChar()) {
            if (c == '-') {
                sign = -1;
                _.pos += 1;
            }
        }
        const first = _.lookChar() ?? return ParseError.InvalidDate;
        if (!isDigit(first)) return ParseError.InvalidDate;
        const start = _.pos;
        while (!_.eof()) {
            const ch = _.lookChar() ?? break;
            if (isDigit(ch)) {
                _.pos += 1;
            } else {
                break;
            }
        }
        const digits = _.input[start.._.pos];
        if (digits.len > 15) return ParseError.InvalidDate;
        const secs = std.fmt.parseInt(i64, digits, 10) catch return ParseError.InvalidDate;
        return secs * sign;
    }

    fn parseKey(*_): ![]const u8 {
        const first = _.lookChar() ?? return ParseError.InvalidKey;
        if (!isKeyFirst(first)) return ParseError.InvalidKey;
        const start = _.pos;
        while (!_.eof()) {
            const c = _.lookChar() ?? break;
            if (!isKeyChar(c)) break;
            _.pos += 1;
        }
        return _.input[start.._.pos];
    }
}

pub fn parseDictionary(alloc: std.mem.Allocator, input: []const u8): !Dictionary {
    let parser = Parser.init(alloc, input);
    return parser.parseDictionary();
}

pub fn parseList(alloc: std.mem.Allocator, input: []const u8): !List {
    let parser = Parser.init(alloc, input);
    return parser.parseList();
}

pub fn parseItem(alloc: std.mem.Allocator, input: []const u8): !Item {
    let parser = Parser.init(alloc, input);
    return parser.parseItem(true);
}

pub fn serializeKey(alloc: std.mem.Allocator, key: []const u8): ![]u8 {
    if (!isValidKeyStr(key)) return SerializeError.InvalidKey;
    return unsafe { alloc.dupe(u8, key) };
}

pub fn serializeInteger(alloc: std.mem.Allocator, val: i64): ![]u8 {
    if (val < MIN_INTEGER || val > MAX_INTEGER) return SerializeError.IntegerOutOfRange;
    return std.fmt.allocPrint(alloc, "{d}", .{val});
}

pub fn serializeDecimal(alloc: std.mem.Allocator, val: f64): ![]u8 {
    const rounded = @round(val * 1000.0) / 1000.0;
    const raw = try std.fmt.allocPrint(alloc, "{d:.3}", .{rounded});
    defer { unsafe { alloc.free(raw); } }
    const dot = std.mem.indexOfScalar(u8, raw, '.') ?? return SerializeError.DecimalOutOfRange;
    const int_start: usize = if (raw.len > 0 && raw[0] == '-') 1 else 0;
    if (dot - int_start > 12) return SerializeError.DecimalOutOfRange;
    let end = raw.len;
    while (end > dot + 2 && raw[end - 1] == '0') {
        end -= 1;
    }
    return unsafe { alloc.dupe(u8, raw[0..end]) };
}

pub fn serializeString(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    if (!isAscii(s)) return SerializeError.NonAsciiString;
    let out = OwnedBytes.init(alloc);
    try out.appendByte('"');
    for (c in s) {
        if (c == '"' || c == '\\') try out.appendByte('\\');
        try out.appendByte(c);
    }
    try out.append(alloc, '"');
    return out.toOwnedSlice(alloc);
}

pub fn serializeDisplayString(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    const hex = "0123456789abcdef";
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "%\"");
    for (c in s) {
        if (c == 0x25 || c == 0x22 || c <= 0x1f || c >= 0x7f) {
            try out.append(alloc, '%');
            try out.append(alloc, hex[(c >> 4) & 0x0f]);
            try out.append(alloc, hex[c & 0x0f]);
        } else {
            try out.append(alloc, c);
        }
    }
    try out.append(alloc, '"');
    return out.toOwnedSlice(alloc);
}

pub fn serializeBoolean(alloc: std.mem.Allocator, v: bool): ![]u8 {
    return unsafe { alloc.dupe(u8, if (v) "?1" else "?0") };
}

pub fn serializeByteSequence(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    const b64 = try encodeBase64(alloc, bytes);
    defer { unsafe { alloc.free(b64); } }
    return std.fmt.allocPrint(alloc, ":{s}:", .{b64});
}

pub fn serializeToken(alloc: std.mem.Allocator, tok: []const u8): ![]u8 {
    if (!isValidTokenStr(tok)) return SerializeError.InvalidToken;
    return unsafe { alloc.dupe(u8, tok) };
}

pub fn serializeDate(alloc: std.mem.Allocator, secs: i64): ![]u8 {
    if (secs < MIN_INTEGER || secs > MAX_INTEGER) return SerializeError.IntegerOutOfRange;
    return std.fmt.allocPrint(alloc, "@{d}", .{secs});
}

pub fn serializeBareItem(alloc: std.mem.Allocator, item: BareItem): ![]u8 {
    return switch (item) {
        .integer => |v| serializeInteger(alloc, v),
        .decimal => |v| serializeDecimal(alloc, v),
        .string => |s| serializeString(alloc, s),
        .token => |t| serializeToken(alloc, t),
        .bytes => |b| serializeByteSequence(alloc, b),
        .boolean => |b| serializeBoolean(alloc, b),
        .date => |d| serializeDate(alloc, d),
        .display_string => |d| serializeDisplayString(alloc, d),
    };
}

pub fn serializeParameters(alloc: std.mem.Allocator, params: Parameters): ![]u8 {
    let out = OwnedBytes.init(alloc);
    for (p in params.entries.items) {
        const k = try serializeKey(alloc, p.key);
        defer { unsafe { alloc.free(k); } }
        try out.appendByte(';');
        try out.appendSlice(k);
        const is_true_bool = switch (p.value) {
            .boolean => |b| b,
            else => false,
        };
        if (!is_true_bool) {
            const v = try serializeBareItem(alloc, p.value);
            defer { unsafe { alloc.free(v); } }
            try out.appendByte('=');
            try out.appendSlice(v);
        }
    }
    return out.toOwnedSlice();
}

pub fn serializeItem(alloc: std.mem.Allocator, item: Item): ![]u8 {
    const bare = try serializeBareItem(alloc, item.value);
    defer { unsafe { alloc.free(bare); } }
    const params = try serializeParameters(alloc, item.params);
    defer { unsafe { alloc.free(params); } }
    return std.mem.concat(alloc, u8, &.{ bare, params });
}

pub fn serializeInnerList(alloc: std.mem.Allocator, inner: InnerList): ![]u8 {
    let out = OwnedBytes.init(alloc);
    try out.appendByte('(');
    let i: usize = 0;
    for (it in inner.items.items) {
        if (i > 0) try out.appendByte(' ');
        i += 1;
        const s = try serializeItem(alloc, it);
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(s);
    }
    try out.appendByte(')');
    const params = try serializeParameters(alloc, inner.params);
    defer { unsafe { alloc.free(params); } }
    try out.appendSlice(params);
    return out.toOwnedSlice();
}

pub fn serializeList(alloc: std.mem.Allocator, list: List): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    for (m in list.members.items) {
        if (i > 0) try out.appendSlice(", ");
        i += 1;
        const s = switch (m) {
            .item => |it| try serializeItem(alloc, it),
            .inner_list => |il| try serializeInnerList(alloc, il),
        };
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(s);
    }
    return out.toOwnedSlice();
}

pub fn serializeDictionary(alloc: std.mem.Allocator, dict: Dictionary): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    for (e in dict.entries.items) {
        if (i > 0) try out.appendSlice(", ");
        i += 1;
        const k = try serializeKey(alloc, e.key);
        defer { unsafe { alloc.free(k); } }
        try out.appendSlice(k);
        switch (e.member) {
            .item => |it| {
                const is_true = switch (it.value) {
                    .boolean => |b| b,
                    else => false,
                };
                if (is_true) {
                    const ps = try serializeParameters(alloc, it.params);
                    defer { unsafe { alloc.free(ps); } }
                    try out.appendSlice(ps);
                } else {
                    const s = try serializeItem(alloc, it);
                    defer { unsafe { alloc.free(s); } }
                    try out.appendByte('=');
                    try out.appendSlice(s);
                }
            },
            .inner_list => |il| {
                const s = try serializeInnerList(alloc, il);
                defer { unsafe { alloc.free(s); } }
                try out.appendByte('=');
                try out.appendSlice(s);
            },
        }
    }
    return out.toOwnedSlice();
}
