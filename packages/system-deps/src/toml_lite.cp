// Lightweight TOML parser tailored for Cargo.toml `[package.metadata.system-deps]`
// Supports tables, dotted keys, inline tables, arrays, strings (basic & literal),
// booleans, integers, comments, and line-tracked diagnostics.

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub enum TomlKind {
    StringVal,
    BoolVal,
    IntVal,
    ArrayVal,
    TableVal,
}

pub struct TomlError {
    pub line: usize;
    pub col: usize;
    pub message: []u8;

    pub static fn create(alloc: std.mem.Allocator, line: usize, col: usize, msg: []const u8): !TomlError {
        const dup = try unsafe { alloc.dupe(u8, msg) };
        return TomlError{
            .line = line,
            .col = col,
            .message = dup,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) {
            unsafe { alloc.free(_.message); }
            _.message = "";
        }
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(alloc, "TOML parse error at {d}:{d}: {s}", .{ _.line, _.col, _.message });
    }
}

pub struct TomlEntry {
    pub key: []u8;
    pub value: *TomlValue;
}

pub struct TomlValue {
    pub kind: TomlKind;
    pub str_val: []u8;
    pub bool_val: bool;
    pub int_val: i64;
    pub array_items: std.ArrayList(*TomlValue);
    pub table_entries: std.ArrayList(TomlEntry);

    pub static fn newString(alloc: std.mem.Allocator, s: []const u8): !*TomlValue {
        let node = try unsafe { alloc.create(TomlValue) };
        node.* = TomlValue{
            .kind = TomlKind.StringVal,
            .str_val = try unsafe { alloc.dupe(u8, s) },
            .bool_val = false,
            .int_val = 0,
            .array_items = std.ArrayList(*TomlValue).empty,
            .table_entries = std.ArrayList(TomlEntry).empty,
        };
        return node;
    }

    pub static fn newBool(alloc: std.mem.Allocator, b: bool): !*TomlValue {
        let node = try unsafe { alloc.create(TomlValue) };
        node.* = TomlValue{
            .kind = TomlKind.BoolVal,
            .str_val = "",
            .bool_val = b,
            .int_val = 0,
            .array_items = std.ArrayList(*TomlValue).empty,
            .table_entries = std.ArrayList(TomlEntry).empty,
        };
        return node;
    }

    pub static fn newInt(alloc: std.mem.Allocator, v: i64): !*TomlValue {
        let node = try unsafe { alloc.create(TomlValue) };
        node.* = TomlValue{
            .kind = TomlKind.IntVal,
            .str_val = "",
            .bool_val = false,
            .int_val = v,
            .array_items = std.ArrayList(*TomlValue).empty,
            .table_entries = std.ArrayList(TomlEntry).empty,
        };
        return node;
    }

    pub static fn newArray(alloc: std.mem.Allocator): !*TomlValue {
        let node = try unsafe { alloc.create(TomlValue) };
        node.* = TomlValue{
            .kind = TomlKind.ArrayVal,
            .str_val = "",
            .bool_val = false,
            .int_val = 0,
            .array_items = std.ArrayList(*TomlValue).empty,
            .table_entries = std.ArrayList(TomlEntry).empty,
        };
        return node;
    }

    pub static fn newTable(alloc: std.mem.Allocator): !*TomlValue {
        let node = try unsafe { alloc.create(TomlValue) };
        node.* = TomlValue{
            .kind = TomlKind.TableVal,
            .str_val = "",
            .bool_val = false,
            .int_val = 0,
            .array_items = std.ArrayList(*TomlValue).empty,
            .table_entries = std.ArrayList(TomlEntry).empty,
        };
        return node;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.str_val.len > 0) {
            unsafe { alloc.free(_.str_val); }
            _.str_val = "";
        }
        for (item of _.array_items.items) {
            item.deinit(alloc);
            unsafe { alloc.destroy(item); }
        }
        _.array_items.deinit(alloc);
        for (entry of _.table_entries.items) {
            unsafe { alloc.free(entry.key); }
            entry.value.deinit(alloc);
            unsafe { alloc.destroy(entry.value); }
        }
        _.table_entries.deinit(alloc);
    }

    pub fn typeName(): []const u8 {
        switch (_.kind) {
            TomlKind.StringVal => return "string",
            TomlKind.BoolVal => return "boolean",
            TomlKind.IntVal => return "integer",
            TomlKind.ArrayVal => return "array",
            TomlKind.TableVal => return "table",
        }
    }

    pub fn asStr(): ([]const u8)? {
        if (_.kind != TomlKind.StringVal) {
            return null;
        }
        return _.str_val;
    }

    pub fn asBool(): bool? {
        if (_.kind != TomlKind.BoolVal) {
            return null;
        }
        return _.bool_val;
    }

    pub fn asInt(): i64? {
        if (_.kind != TomlKind.IntVal) {
            return null;
        }
        return _.int_val;
    }

    pub fn isTable(): bool {
        return _.kind == TomlKind.TableVal;
    }

    pub fn isArray(): bool {
        return _.kind == TomlKind.ArrayVal;
    }

    pub fn get(key: []const u8): (*TomlValue)? {
        if (_.kind != TomlKind.TableVal) {
            return null;
        }
        for (entry of _.table_entries.items) {
            if (std.mem.eql(u8, entry.key, key)) {
                return entry.value;
            }
        }
        return null;
    }

    pub fn put(*_, alloc: std.mem.Allocator, key: []const u8, val: *TomlValue): !void {
        if (_.kind != TomlKind.TableVal) {
            return error.NotATable;
        }
        let i: usize = 0;
        while (i < _.table_entries.items.len) {
            if (std.mem.eql(u8, _.table_entries.items[i].key, key)) {
                _.table_entries.items[i].value.deinit(alloc);
                unsafe { alloc.destroy(_.table_entries.items[i].value); }
                _.table_entries.items[i].value = val;
                return;
            }
            i += 1;
        }
        const key_dup = try unsafe { alloc.dupe(u8, key) };
        try _.table_entries.append(alloc, TomlEntry{
            .key = key_dup,
            .value = val,
        });
    }

    pub fn getOrCreateSubtable(*_, alloc: std.mem.Allocator, key: []const u8): !*TomlValue {
        if (existing := _.get(key)) {
            if (existing.kind != TomlKind.TableVal) {
                return error.NotATable;
            }
            return existing;
        }
        let tbl = try TomlValue.newTable(alloc);
        try _.put(alloc, key, tbl);
        return tbl;
    }

    pub fn pushArrayItem(*_, alloc: std.mem.Allocator, item: *TomlValue): !void {
        if (_.kind != TomlKind.ArrayVal) {
            return error.NotAnArray;
        }
        try _.array_items.append(alloc, item);
    }

    pub fn tableLen(): usize {
        return _.table_entries.items.len;
    }

    pub fn arrayLen(): usize {
        return _.array_items.items.len;
    }
}

pub struct TomlDocument {
    pub root: *TomlValue;
    pub alloc: std.mem.Allocator;

    pub fn deinit(*_) {
        _.root.deinit(_.alloc);
        unsafe { _.alloc.destroy(_.root); }
    }

    pub fn getPath(segments: []const []const u8): (*TomlValue)? {
        let cur: *TomlValue = _.root;
        for (seg of segments) {
            if (next := cur.get(seg)) {
                cur = next;
            } else {
                return null;
            }
        }
        return cur;
    }
}

struct TomlParser {
    src: []const u8;
    pos: usize;
    line: usize;
    col: usize;
    alloc: std.mem.Allocator;

    pub static fn init(alloc: std.mem.Allocator, src: []const u8): TomlParser {
        return TomlParser{
            .src = src,
            .pos = 0,
            .line = 1,
            .col = 1,
            .alloc = alloc,
        };
    }

    fn isEof(): bool {
        return _.pos >= _.src.len;
    }

    fn peek(): u8 {
        if (_.pos >= _.src.len) {
            return 0;
        }
        return _.src[_.pos];
    }

    fn peekAt(offset: usize): u8 {
        if (_.pos + offset >= _.src.len) {
            return 0;
        }
        return _.src[_.pos + offset];
    }

    fn advance(*_): u8 {
        if (_.pos >= _.src.len) {
            return 0;
        }
        const ch = _.src[_.pos];
        _.pos += 1;
        if (ch == '\n') {
            _.line += 1;
            _.col = 1;
        } else {
            _.col += 1;
        }
        return ch;
    }

    fn skipHorizontalWs(*_) {
        while (!_.isEof()) {
            const ch = _.peek();
            if (ch == ' ' || ch == '\t') {
                * = _.advance();
            } else {
                break;
            }
        }
    }

    fn skipWsAndComments(*_) {
        while (!_.isEof()) {
            const ch = _.peek();
            if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
                * = _.advance();
            } else if (ch == '#') {
                while (!_.isEof() && _.peek() != '\n') {
                    * = _.advance();
                }
            } else {
                break;
            }
        }
    }

    fn skipLineTail(*_): !void {
        _.skipHorizontalWs();
        if (_.isEof()) {
            return;
        }
        const ch = _.peek();
        if (ch == '#') {
            while (!_.isEof() && _.peek() != '\n') {
                * = _.advance();
            }
        }
        if (!_.isEof()) {
            if (_.peek() == '\r') {
                * = _.advance();
            }
            if (!_.isEof() && _.peek() == '\n') {
                * = _.advance();
            } else if (!_.isEof()) {
                return error.UnexpectedTrailingToken;
            }
        }
    }

    fn isBareKeyChar(ch: u8): bool {
        return (ch >= 'a' && ch <= 'z')
            || (ch >= 'A' && ch <= 'Z')
            || (ch >= '0' && ch <= '9')
            || ch == '_'
            || ch == '-';
    }

    fn parseBasicString(*_): ![]u8 {
        if (_.peek() != '"') {
            return error.ExpectedQuote;
        }
        * = _.advance();
        // Check multiline """
        const is_multiline = _.peek() == '"' && _.peekAt(1) == '"';
        if (is_multiline) {
            * = _.advance();
            * = _.advance();
            if (_.peek() == '\r' && _.peekAt(1) == '\n') {
                * = _.advance();
                * = _.advance();
            } else if (_.peek() == '\n') {
                * = _.advance();
            }
        }

        let buf = OwnedBytes.init(_.alloc);

        while (!_.isEof()) {
            const ch = _.advance();
            if (ch == '"') {
                if (!is_multiline) {
                    return try buf.toOwnedSlice();
                }
                if (_.peek() == '"' && _.peekAt(1) == '"') {
                    * = _.advance();
                    * = _.advance();
                    return try buf.toOwnedSlice();
                }
                try buf.appendByte('"');
            } else if (ch == '\\') {
                if (_.isEof()) {
                    return error.UnterminatedEscape;
                }
                const esc = _.advance();
                switch (esc) {
                    'n' => try buf.appendByte('\n'),
                    'r' => try buf.appendByte('\r'),
                    't' => try buf.appendByte('\t'),
                    '\\' => try buf.appendByte('\\'),
                    '"' => try buf.appendByte('"'),
                    'b' => try buf.appendByte(0x08),
                    'f' => try buf.appendByte(0x0C),
                    '\n' => {
                        if (is_multiline) {
                            while (!_.isEof() && (_.peek() == ' ' || _.peek() == '\t' || _.peek() == '\r' || _.peek() == '\n')) {
                                * = _.advance();
                            }
                        } else {
                            return error.InvalidEscape;
                        }
                    },
                    else => try buf.appendByte(esc),
                }
            } else if (!is_multiline && ch == '\n') {
                return error.UnterminatedString;
            } else {
                try buf.appendByte(ch);
            }
        }
        return error.UnterminatedString;
    }

    fn parseLiteralString(*_): ![]u8 {
        if (_.peek() != '\'') {
            return error.ExpectedQuote;
        }
        * = _.advance();
        const is_multiline = _.peek() == '\'' && _.peekAt(1) == '\'';
        if (is_multiline) {
            * = _.advance();
            * = _.advance();
            if (_.peek() == '\n') {
                * = _.advance();
            }
        }

        let buf = OwnedBytes.init(_.alloc);

        while (!_.isEof()) {
            const ch = _.advance();
            if (ch == '\'') {
                if (!is_multiline) {
                    return try buf.toOwnedSlice();
                }
                if (_.peek() == '\'' && _.peekAt(1) == '\'') {
                    * = _.advance();
                    * = _.advance();
                    return try buf.toOwnedSlice();
                }
                try buf.appendByte('\'');
            } else if (!is_multiline && ch == '\n') {
                return error.UnterminatedString;
            } else {
                try buf.appendByte(ch);
            }
        }
        return error.UnterminatedString;
    }

    fn parseKeySegment(*_): ![]u8 {
        _.skipHorizontalWs();
        if (_.isEof()) {
            return error.UnexpectedEof;
        }
        const ch = _.peek();
        if (ch == '"') {
            return try _.parseBasicString();
        }
        if (ch == '\'') {
            return try _.parseLiteralString();
        }
        const start = _.pos;
        while (!_.isEof() && _.isBareKeyChar(_.peek())) {
            * = _.advance();
        }
        if (_.pos == start) {
            return error.InvalidKey;
        }
        return try unsafe { _.alloc.dupe(u8, _.src[start.._.pos]) };
    }

    fn parseDottedKey(*_): !std.ArrayList([]u8) {
        let parts = std.ArrayList([]u8).empty;
        errdefer {
            for (p of parts.items) {
                unsafe { _.alloc.free(p); }
            }
            parts.deinit(_.alloc);
        }

        const first = try _.parseKeySegment();
        try parts.append(_.alloc, first);

        while (true) {
            _.skipHorizontalWs();
            if (!_.isEof() && _.peek() == '.') {
                * = _.advance();
                const seg = try _.parseKeySegment();
                try parts.append(_.alloc, seg);
            } else {
                break;
            }
        }
        return parts;
    }

    fn parseArray(*_): !*TomlValue {
        if (_.peek() != '[') {
            return error.ExpectedArray;
        }
        * = _.advance();
        let arr = try TomlValue.newArray(_.alloc);
        errdefer {
            arr.deinit(_.alloc);
            unsafe { _.alloc.destroy(arr); }
        }

        while (true) {
            _.skipWsAndComments();
            if (_.isEof()) {
                return error.UnterminatedArray;
            }
            if (_.peek() == ']') {
                * = _.advance();
                return arr;
            }
            const item = try _.parseValue();
            try arr.pushArrayItem(_.alloc, item);
            _.skipWsAndComments();
            if (_.isEof()) {
                return error.UnterminatedArray;
            }
            if (_.peek() == ',') {
                * = _.advance();
                continue;
            }
            if (_.peek() == ']') {
                * = _.advance();
                return arr;
            }
            return error.ExpectedCommaOrBracket;
        }
    }

    fn parseInlineTable(*_): !*TomlValue {
        if (_.peek() != '{') {
            return error.ExpectedInlineTable;
        }
        * = _.advance();
        let tbl = try TomlValue.newTable(_.alloc);
        errdefer {
            tbl.deinit(_.alloc);
            unsafe { _.alloc.destroy(tbl); }
        }

        while (true) {
            _.skipWsAndComments();
            if (_.isEof()) {
                return error.UnterminatedInlineTable;
            }
            if (_.peek() == '}') {
                * = _.advance();
                return tbl;
            }

            let key_parts = try _.parseDottedKey();
            defer {
                for (p of key_parts.items) {
                    unsafe { _.alloc.free(p); }
                }
                key_parts.deinit(_.alloc);
            }

            _.skipHorizontalWs();
            if (_.isEof() || _.peek() != '=') {
                return error.ExpectedEquals;
            }
            * = _.advance();
            _.skipHorizontalWs();
            const val = try _.parseValue();

            let target = tbl;
            let idx: usize = 0;
            while (idx + 1 < key_parts.items.len) {
                target = try target.getOrCreateSubtable(_.alloc, key_parts.items[idx]);
                idx += 1;
            }
            try target.put(_.alloc, key_parts.items[key_parts.items.len - 1], val);

            _.skipWsAndComments();
            if (_.isEof()) {
                return error.UnterminatedInlineTable;
            }
            if (_.peek() == ',') {
                * = _.advance();
                continue;
            }
            if (_.peek() == '}') {
                * = _.advance();
                return tbl;
            }
            return error.ExpectedCommaOrBrace;
        }
    }

    fn parseValue(*_): !*TomlValue {
        _.skipHorizontalWs();
        if (_.isEof()) {
            return error.UnexpectedEof;
        }
        const ch = _.peek();
        if (ch == '"') {
            const s = try _.parseBasicString();
            defer { unsafe { _.alloc.free(s); } }
            return try TomlValue.newString(_.alloc, s);
        }
        if (ch == '\'') {
            const s = try _.parseLiteralString();
            defer { unsafe { _.alloc.free(s); } }
            return try TomlValue.newString(_.alloc, s);
        }
        if (ch == '[') {
            return try _.parseArray();
        }
        if (ch == '{') {
            return try _.parseInlineTable();
        }

        // Boolean or integer literal
        const start = _.pos;
        while (!_.isEof()) {
            const c = _.peek();
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ',' || c == ']' || c == '}' || c == '#') {
                break;
            }
            * = _.advance();
        }
        const tok = _.src[start.._.pos];
        if (std.mem.eql(u8, tok, "true")) {
            return try TomlValue.newBool(_.alloc, true);
        }
        if (std.mem.eql(u8, tok, "false")) {
            return try TomlValue.newBool(_.alloc, false);
        }

        // Strip underscores from integer literals
        let clean = OwnedBytes.init(_.alloc);
        for (b of tok) {
            if (b != '_') {
                try clean.appendByte(b);
            }
        }
        const parsed = std.fmt.parseInt(i64, clean.items, 10) catch {
            return error.InvalidValue;
        };
        return try TomlValue.newInt(_.alloc, parsed);
    }

    pub fn parseDocument(*_): !TomlDocument {
        let root = try TomlValue.newTable(_.alloc);
        errdefer {
            root.deinit(_.alloc);
            unsafe { _.alloc.destroy(root); }
        }

        let current_table = root;

        while (true) {
            _.skipWsAndComments();
            if (_.isEof()) {
                break;
            }

            if (_.peek() == '[') {
                * = _.advance();
                let is_array_table = false;
                if (!_.isEof() && _.peek() == '[') {
                    is_array_table = true;
                    * = _.advance();
                }

                let header_parts = try _.parseDottedKey();
                defer {
                    for (p of header_parts.items) {
                        unsafe { _.alloc.free(p); }
                    }
                    header_parts.deinit(_.alloc);
                }

                _.skipHorizontalWs();
                if (_.isEof() || _.peek() != ']') {
                    return error.ExpectedCloseBracket;
                }
                * = _.advance();
                if (is_array_table) {
                    if (_.isEof() || _.peek() != ']') {
                        return error.ExpectedCloseBracket;
                    }
                    * = _.advance();
                }
                try _.skipLineTail();

                if (is_array_table) {
                    let parent = root;
                    let i: usize = 0;
                    while (i + 1 < header_parts.items.len) {
                        parent = try parent.getOrCreateSubtable(_.alloc, header_parts.items[i]);
                        i += 1;
                    }
                    const last_key = header_parts.items[header_parts.items.len - 1];
                    let arr_node: *TomlValue = undefined;
                    if (existing := parent.get(last_key)) {
                        if (!existing.isArray()) {
                            return error.NotAnArray;
                        }
                        arr_node = existing;
                    } else {
                        arr_node = try TomlValue.newArray(_.alloc);
                        try parent.put(_.alloc, last_key, arr_node);
                    }
                    let elem_tbl = try TomlValue.newTable(_.alloc);
                    try arr_node.pushArrayItem(_.alloc, elem_tbl);
                    current_table = elem_tbl;
                } else {
                    let target = root;
                    for (seg of header_parts.items) {
                        target = try target.getOrCreateSubtable(_.alloc, seg);
                    }
                    current_table = target;
                }
            } else {
                let key_parts = try _.parseDottedKey();
                defer {
                    for (p of key_parts.items) {
                        unsafe { _.alloc.free(p); }
                    }
                    key_parts.deinit(_.alloc);
                }

                _.skipHorizontalWs();
                if (_.isEof() || _.peek() != '=') {
                    return error.ExpectedEquals;
                }
                * = _.advance();
                _.skipHorizontalWs();

                const val = try _.parseValue();
                try _.skipLineTail();

                let target = current_table;
                let idx: usize = 0;
                while (idx + 1 < key_parts.items.len) {
                    target = try target.getOrCreateSubtable(_.alloc, key_parts.items[idx]);
                    idx += 1;
                }
                try target.put(_.alloc, key_parts.items[key_parts.items.len - 1], val);
            }
        }

        return TomlDocument{
            .root = root,
            .alloc = _.alloc,
        };
    }
}

pub fn parseToml(alloc: std.mem.Allocator, src: []const u8): !TomlDocument {
    let parser = TomlParser.init(alloc, src);
    return try parser.parseDocument();
}
