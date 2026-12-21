import { ModelError, Attrs, AttrValue } from "./attrs.cp";
import { Mark, freeMarkSet } from "./mark.cp";
import { Schema } from "./schema.cp";
import { Node, Fragment } from "./node.cp";
import { Slice } from "./replace.cp";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

struct JsonCursor {
    src: []const u8,
    pos: usize = 0,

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

    fn peek(*_): u8? {
        _.skipWs();
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    fn expect(*_, ch: u8): !void {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != ch) return ModelError.InvalidJson;
        _.pos += 1;
    }

    fn parseString(*_, allocator: std.mem.Allocator): ![]u8 {
        try _.expect('"');
        let out = OwnedBytes.init(allocator);
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') return try out.toOwnedSlice();
            if (c == '\\') {
                if (_.pos >= _.src.len) return ModelError.InvalidJson;
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"') try out.appendByte('"')
                else if (esc == '\\') try out.appendByte('\\')
                else if (esc == '/') try out.appendByte('/')
                else if (esc == 'n') try out.appendByte('\n')
                else if (esc == 'r') try out.appendByte('\r')
                else if (esc == 't') try out.appendByte('\t')
                else try out.appendByte(esc);
            } else {
                try out.appendByte(c);
            }
        }
        return ModelError.InvalidJson;
    }

    fn parseAttrValue(*_, allocator: std.mem.Allocator): !AttrValue {
        const ch = _.peek() orelse return ModelError.InvalidJson;
        if (ch == '"') {
            const s = try _.parseString(allocator);
            return AttrValue{ kind: .String, str_val: s, owns_str: true };
        }
        if (ch == 't' && std.mem.startsWith(u8, _.src[_.pos..], "true")) {
            _.pos += 4;
            return AttrValue.initBool(true);
        }
        if (ch == 'f' && std.mem.startsWith(u8, _.src[_.pos..], "false")) {
            _.pos += 5;
            return AttrValue.initBool(false);
        }
        if (ch == 'n' && std.mem.startsWith(u8, _.src[_.pos..], "null")) {
            _.pos += 4;
            return AttrValue.initNull();
        }
        const start = _.pos;
        let is_float = false;
        if (_.pos < _.src.len && _.src[_.pos] == '-') _.pos += 1;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c >= '0' && c <= '9') {
                _.pos += 1;
            } else if (c == '.' || c == 'e' || c == 'E' || c == '+' || c == '-') {
                is_float = true;
                _.pos += 1;
            } else {
                break;
            }
        }
        if (_.pos == start) return ModelError.InvalidJson;
        const num_str = _.src[start.._.pos];
        if (is_float) {
            const fv = std.fmt.parseFloat(f64, num_str) catch return ModelError.InvalidJson;
            return AttrValue.initFloat(fv);
        }
        const iv = std.fmt.parseInt(i64, num_str, 10) catch return ModelError.InvalidJson;
        return AttrValue.initInt(iv);
    }

    fn parseAttrs(*_, allocator: std.mem.Allocator): !Attrs {
        try _.expect('{');
        let attrs = Attrs.init();
        errdefer attrs.deinit(allocator);
        if (_.peek() == '}') {
            _.pos += 1;
            return attrs;
        }
        while (true) {
            const k = try _.parseString(allocator);
            defer { unsafe { allocator.free(k); } }
            try _.expect(':');
            let v = try _.parseAttrValue(allocator);
            defer v.deinit(allocator);
            try attrs.set(allocator, k, v);
            const next = _.peek() orelse return ModelError.InvalidJson;
            if (next == '}') {
                _.pos += 1;
                return attrs;
            }
            try _.expect(',');
        }
    }

    fn skipValue(*_): !void {
        const ch = _.peek() orelse return ModelError.InvalidJson;
        if (ch == '"') {
            _.pos += 1;
            while (_.pos < _.src.len) {
                const c = _.src[_.pos];
                _.pos += 1;
                if (c == '\\') {
                    if (_.pos < _.src.len) _.pos += 1;
                } else if (c == '"') {
                    return;
                }
            }
            return ModelError.InvalidJson;
        }
        if (ch == '{') {
            _.pos += 1;
            if (_.peek() == '}') { _.pos += 1; return; }
            while (true) {
                try _.skipValue();
                try _.expect(':');
                try _.skipValue();
                if (_.peek() == '}') { _.pos += 1; return; }
                try _.expect(',');
            }
        }
        if (ch == '[') {
            _.pos += 1;
            if (_.peek() == ']') { _.pos += 1; return; }
            while (true) {
                try _.skipValue();
                if (_.peek() == ']') { _.pos += 1; return; }
                try _.expect(',');
            }
        }
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ',' || c == '}' || c == ']' || c == ' ' || c == '\t' || c == '\r' || c == '\n') break;
            _.pos += 1;
        }
    }

    fn parseMark(*_, allocator: std.mem.Allocator, schema: *const Schema): !Mark {
        try _.expect('{');
        let type_name: []u8 = "";
        defer if (type_name.len > 0) unsafe { allocator.free(type_name); }
        let attrs: Attrs? = null;
        defer if (attrs != null) attrs.?.deinit(allocator);

        if (_.peek() != '}') {
            while (true) {
                const k = try _.parseString(allocator);
                defer { unsafe { allocator.free(k); } }
                try _.expect(':');
                if (std.mem.eql(u8, k, "type")) {
                    if (type_name.len > 0) unsafe { allocator.free(type_name); }
                    type_name = try _.parseString(allocator);
                } else if (std.mem.eql(u8, k, "attrs")) {
                    if (attrs != null) attrs.?.deinit(allocator);
                    attrs = try _.parseAttrs(allocator);
                } else {
                    try _.skipValue();
                }
                if (_.peek() == '}') break;
                try _.expect(',');
            }
        }
        try _.expect('}');
        if (type_name.len == 0) return ModelError.InvalidJson;
        return try schema.mark(allocator, type_name, attrs);
    }

    fn parseFragment(*_, allocator: std.mem.Allocator, schema: *const Schema): !Fragment {
        try _.expect('[');
        let list = ManagedVec<Node>.init(allocator);
        defer {
            for (i of 0..list.items.len) list.items[@as(usize, @intCast(i))].deinit(allocator);
            list.deinit();
        }
        if (_.peek() == ']') {
            _.pos += 1;
            return Fragment.empty();
        }
        while (true) {
            const n = try _.parseNode(allocator, schema);
            try list.push(n);
            if (_.peek() == ']') {
                _.pos += 1;
                break;
            }
            try _.expect(',');
        }
        return try Fragment.fromSlice(allocator, list.items);
    }

    fn parseNode(*_, allocator: std.mem.Allocator, schema: *const Schema): !Node {
        try _.expect('{');
        let type_name: []u8 = "";
        defer if (type_name.len > 0) unsafe { allocator.free(type_name); }
        let text_val: []u8 = "";
        defer if (text_val.len > 0) unsafe { allocator.free(text_val); }
        let has_text = false;
        let attrs: Attrs? = null;
        defer if (attrs != null) attrs.?.deinit(allocator);
        let content: Fragment? = null;
        defer if (content != null) content.?.deinit(allocator);
        let marks = ManagedVec<Mark>.init(allocator);
        defer {
            for (i of 0..marks.items.len) marks.items[@as(usize, @intCast(i))].deinit(allocator);
            marks.deinit();
        }

        if (_.peek() != '}') {
            while (true) {
                const k = try _.parseString(allocator);
                defer { unsafe { allocator.free(k); } }
                try _.expect(':');
                if (std.mem.eql(u8, k, "type")) {
                    if (type_name.len > 0) unsafe { allocator.free(type_name); }
                    type_name = try _.parseString(allocator);
                } else if (std.mem.eql(u8, k, "text")) {
                    if (text_val.len > 0) unsafe { allocator.free(text_val); }
                    text_val = try _.parseString(allocator);
                    has_text = true;
                } else if (std.mem.eql(u8, k, "attrs")) {
                    if (attrs != null) attrs.?.deinit(allocator);
                    attrs = try _.parseAttrs(allocator);
                } else if (std.mem.eql(u8, k, "content")) {
                    if (content != null) content.?.deinit(allocator);
                    content = try _.parseFragment(allocator, schema);
                } else if (std.mem.eql(u8, k, "marks")) {
                    try _.expect('[');
                    if (_.peek() != ']') {
                        while (true) {
                            const mk = try _.parseMark(allocator, schema);
                            try marks.push(mk);
                            if (_.peek() == ']') break;
                            try _.expect(',');
                        }
                    }
                    try _.expect(']');
                } else {
                    try _.skipValue();
                }
                if (_.peek() == '}') break;
                try _.expect(',');
            }
        }
        try _.expect('}');
        if (type_name.len == 0) return ModelError.InvalidJson;
        if (std.mem.eql(u8, type_name, "text") || has_text) {
            return try Node.createText(allocator, text_val, marks.items);
        }
        return try Node.create(allocator, schema, type_name, attrs, content, marks.items);
    }

    fn parseSlice(*_, allocator: std.mem.Allocator, schema: *const Schema): !Slice {
        const ch = _.peek() orelse return ModelError.InvalidJson;
        if (ch == 'n' && std.mem.startsWith(u8, _.src[_.pos..], "null")) {
            _.pos += 4;
            return Slice.empty();
        }
        try _.expect('{');
        let content = Fragment.empty();
        errdefer content.deinit(allocator);
        let open_start: usize = 0;
        let open_end: usize = 0;
        if (_.peek() != '}') {
            while (true) {
                const k = try _.parseString(allocator);
                defer { unsafe { allocator.free(k); } }
                try _.expect(':');
                if (std.mem.eql(u8, k, "content")) {
                    content.deinit(allocator);
                    content = try _.parseFragment(allocator, schema);
                } else if (std.mem.eql(u8, k, "openStart")) {
                    let v = try _.parseAttrValue(allocator);
                    defer v.deinit(allocator);
                    open_start = @as(usize, @intCast(v.asInt() orelse 0));
                } else if (std.mem.eql(u8, k, "openEnd")) {
                    let v = try _.parseAttrValue(allocator);
                    defer v.deinit(allocator);
                    open_end = @as(usize, @intCast(v.asInt() orelse 0));
                } else {
                    try _.skipValue();
                }
                if (_.peek() == '}') break;
                try _.expect(',');
            }
        }
        try _.expect('}');
        return Slice{ content: content, open_start: open_start, open_end: open_end };
    }
}

pub fn nodeFromJson(allocator: std.mem.Allocator, schema: *const Schema, json_str: []const u8): !Node {
    let cur = JsonCursor{ src: json_str };
    return try cur.parseNode(allocator, schema);
}

pub fn fragmentFromJson(allocator: std.mem.Allocator, schema: *const Schema, json_str: []const u8): !Fragment {
    let cur = JsonCursor{ src: json_str };
    return try cur.parseFragment(allocator, schema);
}

pub fn markFromJson(allocator: std.mem.Allocator, schema: *const Schema, json_str: []const u8): !Mark {
    let cur = JsonCursor{ src: json_str };
    return try cur.parseMark(allocator, schema);
}

pub fn sliceFromJson(allocator: std.mem.Allocator, schema: *const Schema, json_str: []const u8): !Slice {
    let cur = JsonCursor{ src: json_str };
    return try cur.parseSlice(allocator, schema);
}
