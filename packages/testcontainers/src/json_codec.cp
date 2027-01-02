// Lightweight JSON escaper, field extractor, and Docker Engine JSON response parser.

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes } from "cap:col";
import { TcErr } from "./error.cp";

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Append a JSON-escaped string (including surrounding double quotes) to `buf`.
pub fn appendJsonString(buf: *OwnedBytes, alloc: std.mem.Allocator, s: []const u8): !void {
    if (buf.buf.len == 0) buf.alloc = alloc;
    buf.appendByte('"')?;
    for (c of s) {
        switch (c) {
            '"' => buf.appendSlice("\\\"")?,
            '\\' => buf.appendSlice("\\\\")?,
            '\n' => buf.appendSlice("\\n")?,
            '\r' => buf.appendSlice("\\r")?,
            '\t' => buf.appendSlice("\\t")?,
            0x08 => buf.appendSlice("\\b")?,
            0x0c => buf.appendSlice("\\f")?,
            else => {
                if (c < 0x20) {
                    const esc = std.fmt.allocPrint(alloc, "\\u{x:0>4}", .{@as(u16, c)})?;
                    defer freeBytes(alloc, esc);
                    buf.appendSlice(esc)?;
                } else {
                    buf.appendByte(c)?;
                }
            },
        }
    }
    buf.appendByte('"')?;
}

/// Unescape a JSON string body (without surrounding quotes) into an owned buffer.
pub fn unescapeJsonString(alloc: std.mem.Allocator, raw: []const u8): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '\\' && i + 1 < raw.len) {
            i += 1;
            switch (raw[i]) {
                '"' => out.appendByte('"')?,
                '\\' => out.appendByte('\\')?,
                '/' => out.appendByte('/')?,
                'n' => out.appendByte('\n')?,
                'r' => out.appendByte('\r')?,
                't' => out.appendByte('\t')?,
                'b' => out.appendByte(0x08)?,
                'f' => out.appendByte(0x0c)?,
                else => out.appendByte(raw[i])?,
            }
            i += 1;
        } else {
            out.appendByte(raw[i])?;
            i += 1;
        }
    }
    return out.toOwnedSlice();
}

/// Token kind produced by `JsonScanner`.
pub enum JsonTokenKind: u8 {
    LBrace,
    RBrace,
    LBracket,
    RBracket,
    Colon,
    Comma,
    String,
    Number,
    True,
    False,
    Null,
    Eof,
}

pub struct JsonToken {
    kind: JsonTokenKind = .Eof,
    slice: []const u8 = "",
}

/// Streaming zero-allocation JSON tokenizer for parsing Docker Engine API responses.
pub struct JsonScanner {
    src: []const u8 = "",
    pos: usize = 0,

    pub static fn init(src: []const u8): JsonScanner {
        return JsonScanner{ src: src, pos: 0 };
    }

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    pub fn nextToken(*_): JsonToken! {
        _.skipWs();
        if (_.pos >= _.src.len) return JsonToken{ kind: .Eof, slice: "" };
        const start = _.pos;
        const c = _.src[_.pos];
        switch (c) {
            '{' => { _.pos += 1; return JsonToken{ kind: .LBrace, slice: _.src[start .. start + 1] }; },
            '}' => { _.pos += 1; return JsonToken{ kind: .RBrace, slice: _.src[start .. start + 1] }; },
            '[' => { _.pos += 1; return JsonToken{ kind: .LBracket, slice: _.src[start .. start + 1] }; },
            ']' => { _.pos += 1; return JsonToken{ kind: .RBracket, slice: _.src[start .. start + 1] }; },
            ':' => { _.pos += 1; return JsonToken{ kind: .Colon, slice: _.src[start .. start + 1] }; },
            ',' => { _.pos += 1; return JsonToken{ kind: .Comma, slice: _.src[start .. start + 1] }; },
            '"' => {
                _.pos += 1;
                const inner_start = _.pos;
                while (_.pos < _.src.len) {
                    if (_.src[_.pos] == '\\') {
                        _.pos += 2;
                        continue;
                    }
                    if (_.src[_.pos] == '"') {
                        const inner = _.src[inner_start.._.pos];
                        _.pos += 1;
                        return JsonToken{ kind: .String, slice: inner };
                    }
                    _.pos += 1;
                }
                return TcErr.UnexpectedEof;
            },
            else => {
                if (c == '-' || (c >= '0' && c <= '9')) {
                    while (_.pos < _.src.len) {
                        const ch = _.src[_.pos];
                        if ((ch >= '0' && ch <= '9') || ch == '-' || ch == '+' || ch == '.' || ch == 'e' || ch == 'E') {
                            _.pos += 1;
                        } else {
                            break;
                        }
                    }
                    return JsonToken{ kind: .Number, slice: _.src[start.._.pos] };
                }
                while (_.pos < _.src.len && _.src[_.pos] >= 'a' && _.src[_.pos] <= 'z') : (_.pos += 1) {}
                const word = _.src[start.._.pos];
                if (strEq(word, "true")) return JsonToken{ kind: .True, slice: word };
                if (strEq(word, "false")) return JsonToken{ kind: .False, slice: word };
                if (strEq(word, "null")) return JsonToken{ kind: .Null, slice: word };
                return TcErr.ClientError;
            },
        }
    }

    /// Skip a complete JSON value (primitive, object, or array) starting at `first`.
    pub fn skipValue(*_, first: JsonToken): !void {
        if (first.kind == .LBrace) {
            let depth: usize = 1;
            while (depth > 0) {
                const tok = _.nextToken()?;
                if (tok.kind == .Eof) return TcErr.UnexpectedEof;
                if (tok.kind == .LBrace) depth += 1;
                if (tok.kind == .RBrace) depth -= 1;
            }
        } else if (first.kind == .LBracket) {
            let depth: usize = 1;
            while (depth > 0) {
                const tok = _.nextToken()?;
                if (tok.kind == .Eof) return TcErr.UnexpectedEof;
                if (tok.kind == .LBracket) depth += 1;
                if (tok.kind == .RBracket) depth -= 1;
            }
        }
    }
}

/// Extract a top-level string field from a JSON object string (unescaped).
pub fn jsonExtractString(alloc: std.mem.Allocator, json: []const u8, field_name: []const u8): ([]u8)?! {
    let sc = JsonScanner.init(json);
    const open = sc.nextToken()?;
    if (open.kind != .LBrace) return null;

    while (true) {
        const key_tok = sc.nextToken()?;
        if (key_tok.kind == .RBrace || key_tok.kind == .Eof) return null;
        if (key_tok.kind != .String) return null;
        const colon = sc.nextToken()?;
        if (colon.kind != .Colon) return null;
        const val_tok = sc.nextToken()?;
        if (strEq(key_tok.slice, field_name) && val_tok.kind == .String) {
            return unescapeJsonString(alloc, val_tok.slice)?;
        }
        sc.skipValue(val_tok)?;
        const sep = sc.nextToken()?;
        if (sep.kind != .Comma) return null;
    }
}

/// Extract a top-level integer field from a JSON object string.
pub fn jsonExtractI64(json: []const u8, field_name: []const u8): i64?! {
    let sc = JsonScanner.init(json);
    const open = sc.nextToken()?;
    if (open.kind != .LBrace) return null;

    while (true) {
        const key_tok = sc.nextToken()?;
        if (key_tok.kind == .RBrace || key_tok.kind == .Eof) return null;
        if (key_tok.kind != .String) return null;
        const colon = sc.nextToken()?;
        if (colon.kind != .Colon) return null;
        const val_tok = sc.nextToken()?;
        if (strEq(key_tok.slice, field_name) && val_tok.kind == .Number) {
            return std.fmt.parseInt(i64, val_tok.slice, 10) catch null;
        }
        sc.skipValue(val_tok)?;
        const sep = sc.nextToken()?;
        if (sep.kind != .Comma) return null;
    }
}

/// Extract a top-level boolean field from a JSON object string.
pub fn jsonExtractBool(json: []const u8, field_name: []const u8): bool?! {
    let sc = JsonScanner.init(json);
    const open = sc.nextToken()?;
    if (open.kind != .LBrace) return null;

    while (true) {
        const key_tok = sc.nextToken()?;
        if (key_tok.kind == .RBrace || key_tok.kind == .Eof) return null;
        if (key_tok.kind != .String) return null;
        const colon = sc.nextToken()?;
        if (colon.kind != .Colon) return null;
        const val_tok = sc.nextToken()?;
        if (strEq(key_tok.slice, field_name)) {
            if (val_tok.kind == .True) return true;
            if (val_tok.kind == .False) return false;
        }
        sc.skipValue(val_tok)?;
        const sep = sc.nextToken()?;
        if (sep.kind != .Comma) return null;
    }
}

/// Docker `POST /containers/create` JSON response (`{"Id":"...","Warnings":[...]}`).
pub struct ContainerCreateResponse {
    id: []u8 = [],
    warning_count: usize = 0,

    pub static fn parseJson(alloc: std.mem.Allocator, json: []const u8): ContainerCreateResponse! {
        const cid = (jsonExtractString(alloc, json, "Id")?) orelse return TcErr.ClientError;
        return ContainerCreateResponse{ id: cid, warning_count: 0 };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) { freeBytes(alloc, _.id); _.id = []; }
    }
}

/// Builder for safely constructing JSON objects with proper escaping.
pub struct JsonObjectBuilder {
    buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    field_count: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): JsonObjectBuilder! {
        let b = JsonObjectBuilder{ buf: OwnedBytes.init(alloc) };
        errdefer b.deinit(alloc);
        b.buf.appendByte('{')?;
        return b;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.buf.deinit();
    }

    fn writeKey(*_, alloc: std.mem.Allocator, key: []const u8): !void {
        if (_.buf.buf.len == 0) _.buf.alloc = alloc;
        if (_.field_count > 0) _.buf.appendByte(',')?;
        appendJsonString(&_.buf, alloc, key)?;
        _.buf.appendByte(':')?;
        _.field_count += 1;
    }

    pub fn putString(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        _.writeKey(alloc, key)?;
        appendJsonString(&_.buf, alloc, val)?;
    }

    pub fn putI64(*_, alloc: std.mem.Allocator, key: []const u8, val: i64): !void {
        _.writeKey(alloc, key)?;
        const s = std.fmt.allocPrint(alloc, "{d}", .{val})?;
        defer freeBytes(alloc, s);
        _.buf.appendSlice(s)?;
    }

    pub fn putBool(*_, alloc: std.mem.Allocator, key: []const u8, val: bool): !void {
        _.writeKey(alloc, key)?;
        _.buf.appendSlice(if (val) "true" else "false")?;
    }

    pub fn finish(*_, alloc: std.mem.Allocator): ([]u8)! {
        if (_.buf.buf.len == 0) _.buf.alloc = alloc;
        _.buf.appendByte('}')?;
        return _.buf.toOwnedSlice();
    }
}
