// JSON, YAML, and Object Readers matching xmlbuilder2 `JSONReader`, `YAMLReader`, and `ObjectReader`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { XmlBuilderError, ConvertKeys, isAsciiSpace, trimSpaces } from "./constants.cp";
import { XmlDom, NodeId } from "./dom.cp";

pub const ObjKind = enum(u8) {
    Null = 0,
    Bool = 1,
    Number = 2,
    String = 3,
    Array = 4,
    Object = 5,
};

pub struct ObjEntry {
    key: []u8,
    val: ObjValue,
}

/// Structured in-memory object representation for xmlbuilder2 `ObjectReader` / `ObjectWriter`.
pub struct ObjValue {
    kind: ObjKind = ObjKind.Null,
    flag: bool = false,
    num: f64 = 0.0,
    str: []u8 = &.{},
    items: std.ArrayList(ObjValue) = std.ArrayList(ObjValue).empty,
    entries: std.ArrayList(ObjEntry) = std.ArrayList(ObjEntry).empty,

    pub static fn makeNull(): ObjValue {
        return ObjValue{ .kind = ObjKind.Null };
    }

    pub static fn makeBool(b: bool): ObjValue {
        return ObjValue{ .kind = ObjKind.Bool, .flag = b };
    }

    pub static fn makeNumber(n: f64): ObjValue {
        return ObjValue{ .kind = ObjKind.Number, .num = n };
    }

    pub static fn makeString(alloc: std.mem.Allocator, s: []const u8): ObjValue ! XmlBuilderError {
        const dup = unsafe { alloc.dupe(u8, s) } catch return XmlBuilderError.OutOfMemory;
        return ObjValue{ .kind = ObjKind.String, .str = dup };
    }

    pub static fn makeArray(): ObjValue {
        return ObjValue{ .kind = ObjKind.Array };
    }

    pub static fn makeObject(): ObjValue {
        return ObjValue{ .kind = ObjKind.Object };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == ObjKind.String and _.str.len > 0) {
            unsafe { alloc.free(_.str); }
            _.str = &.{};
        }
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit(alloc);
            i += 1;
        }
        _.items.deinit(alloc);
        i = 0;
        while (i < _.entries.items.len) {
            unsafe { alloc.free(_.entries.items[i].key); }
            _.entries.items[i].val.deinit(alloc);
            i += 1;
        }
        _.entries.deinit(alloc);
    }

    pub fn put(*_, alloc: std.mem.Allocator, key: []const u8, val: ObjValue): void ! XmlBuilderError {
        const kdup = unsafe { alloc.dupe(u8, key) } catch return XmlBuilderError.OutOfMemory;
        _.entries.append(alloc, ObjEntry{ .key = kdup, .val = val }) catch {
            unsafe { alloc.free(kdup); }
            return XmlBuilderError.OutOfMemory;
        };
    }

    pub fn push(*_, alloc: std.mem.Allocator, val: ObjValue): void ! XmlBuilderError {
        _.items.append(alloc, val) catch return XmlBuilderError.OutOfMemory;
    }

    pub fn get(key: []const u8): (*const ObjValue)? {
        const list = _.entries.items;
        let i: usize = 0;
        while (i < list.len) {
            if (std.mem.eql(u8, list[i].key, key)) return &list[i].val;
            i += 1;
        }
        return null;
    }

    pub fn formatScalar(alloc: std.mem.Allocator): ([]u8) ! XmlBuilderError {
        if (_.kind == ObjKind.String) return unsafe { alloc.dupe(u8, _.str) } catch return XmlBuilderError.OutOfMemory;
        if (_.kind == ObjKind.Bool) return unsafe { alloc.dupe(u8, if (_.flag) "true" else "false") } catch return XmlBuilderError.OutOfMemory;
        if (_.kind == ObjKind.Number) {
            const tr = @trunc(_.num);
            if (tr == _.num and @abs(_.num) < 9007199254740992.0) {
                const iv: i64 = @intFromFloat(tr);
                return std.fmt.allocPrint(alloc, "{d}", .{iv}) catch return XmlBuilderError.OutOfMemory;
            }
            return std.fmt.allocPrint(alloc, "{d}", .{_.num}) catch return XmlBuilderError.OutOfMemory;
        }
        return unsafe { alloc.alloc(u8, 0) } catch return XmlBuilderError.OutOfMemory;
    }
}

/// Converts an `ObjValue` tree into DOM nodes under `parent_id` using `ConvertKeys`.
pub struct ObjectReader {
    pub static fn readInto(dom: *XmlDom, parent_id: NodeId, obj: *const ObjValue): void ! XmlBuilderError {
        const keys = dom.options.convert;
        try applyObject(dom, parent_id, obj, keys);
    }
}

fn applyObject(dom: *XmlDom, parent_id: NodeId, obj: *const ObjValue, keys: ConvertKeys): void ! XmlBuilderError {
    if (obj.kind == ObjKind.Null) return;
    if (obj.kind == ObjKind.String or obj.kind == ObjKind.Number or obj.kind == ObjKind.Bool) {
        const s = try obj.formatScalar(dom.alloc);
        defer { unsafe { dom.alloc.free(s); } }
        * = try dom.createText(parent_id, s);
        return;
    }
    if (obj.kind == ObjKind.Array) {
        let i: usize = 0;
        while (i < obj.items.items.len) {
            try applyObject(dom, parent_id, &obj.items.items[i], keys);
            i += 1;
        }
        return;
    }

    // Object entries
    let i: usize = 0;
    while (i < obj.entries.items.len) {
        const entry = &obj.entries.items[i];
        const k = entry.key;
        const v = &entry.val;

        // Attribute block (`@`: { a: "1", b: "2" }) or single attribute (`@a`: "1")
        if (std.mem.eql(u8, k, keys.att) and v.kind == ObjKind.Object) {
            let a: usize = 0;
            while (a < v.entries.items.len) {
                const ae = &v.entries.items[a];
                if (ae.val.kind == ObjKind.Null and !dom.options.keep_null_attributes) {
                    a += 1;
                    continue;
                }
                const av = try ae.val.formatScalar(dom.alloc);
                defer { unsafe { dom.alloc.free(av); } }
                try dom.setAttribute(parent_id, ae.key, av, "");
                a += 1;
            }
        } else if (std.mem.startsWith(u8, k, keys.att) and k.len > keys.att.len) {
            if (v.kind != ObjKind.Null or dom.options.keep_null_attributes) {
                const av = try v.formatScalar(dom.alloc);
                defer { unsafe { dom.alloc.free(av); } }
                try dom.setAttribute(parent_id, k[keys.att.len ..], av, "");
            }
        } else if (std.mem.eql(u8, k, keys.text) or std.mem.startsWith(u8, k, keys.text)) {
            if (v.kind == ObjKind.Array) {
                let t: usize = 0;
                while (t < v.items.items.len) {
                    const ts = try v.items.items[t].formatScalar(dom.alloc);
                    defer { unsafe { dom.alloc.free(ts); } }
                    * = try dom.createText(parent_id, ts);
                    t += 1;
                }
            } else if (v.kind != ObjKind.Null) {
                const ts = try v.formatScalar(dom.alloc);
                defer { unsafe { dom.alloc.free(ts); } }
                * = try dom.createText(parent_id, ts);
            }
        } else if (std.mem.eql(u8, k, keys.cdata)) {
            const cs = try v.formatScalar(dom.alloc);
            defer { unsafe { dom.alloc.free(cs); } }
            * = try dom.createCData(parent_id, cs);
        } else if (std.mem.eql(u8, k, keys.comment)) {
            const cs = try v.formatScalar(dom.alloc);
            defer { unsafe { dom.alloc.free(cs); } }
            * = try dom.createComment(parent_id, cs);
        } else if (std.mem.eql(u8, k, keys.ins)) {
            const ps = try v.formatScalar(dom.alloc);
            defer { unsafe { dom.alloc.free(ps); } }
            if (sp := std.mem.indexOfScalar(u8, ps, ' ')) {
                * = try dom.createPI(parent_id, ps[0..sp], trimSpaces(ps[sp + 1 ..]));
            } else {
                * = try dom.createPI(parent_id, ps, "");
            }
        } else {
            // Child element(s)
            if (v.kind == ObjKind.Null) {
                if (dom.options.keep_null_nodes) {
                    * = try dom.createElement(parent_id, k, null);
                }
            } else if (v.kind == ObjKind.Array) {
                let a: usize = 0;
                while (a < v.items.items.len) {
                    const elem_id = try dom.createElement(parent_id, k, null);
                    try applyObject(dom, elem_id, &v.items.items[a], keys);
                    a += 1;
                }
            } else {
                const elem_id = try dom.createElement(parent_id, k, null);
                try applyObject(dom, elem_id, v, keys);
            }
        }
        i += 1;
    }
}

/// Parses a JSON string into an `ObjValue` and loads it into `XmlDom`.
pub struct JSONReader {
    alloc: std.mem.Allocator,
    src: []const u8,
    pos: usize = 0,

    pub static fn parseInto(dom: *XmlDom, parent_id: NodeId, json_str: []const u8): void ! XmlBuilderError {
        let val = try JSONReader.parseObj(dom.alloc, json_str);
        defer val.deinit(dom.alloc);
        try ObjectReader.readInto(dom, parent_id, &val);
    }

    pub static fn parseObj(alloc: std.mem.Allocator, json_str: []const u8): ObjValue ! XmlBuilderError {
        let r = JSONReader{ .alloc = alloc, .src = json_str, .pos = 0 };
        r.skipWs();
        let val = try r.parseValue();
        errdefer val.deinit(alloc);
        r.skipWs();
        if (r.pos != r.src.len) return XmlBuilderError.InvalidJson;
        return val;
    }

    fn skipWs(*_) {
        while (_.pos < _.src.len and isAsciiSpace(_.src[_.pos])) _.pos += 1;
    }

    fn parseValue(*_): ObjValue ! XmlBuilderError {
        _.skipWs();
        if (_.pos >= _.src.len) return XmlBuilderError.InvalidJson;
        const c = _.src[_.pos];
        if (c == '{') return _.parseObject();
        if (c == '[') return _.parseArray();
        if (c == '"') {
            const s = try _.parseString();
            return ObjValue{ .kind = ObjKind.String, .str = s };
        }
        if (c == 't' and _.pos + 4 <= _.src.len and std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
            _.pos += 4;
            return ObjValue.makeBool(true);
        }
        if (c == 'f' and _.pos + 5 <= _.src.len and std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
            _.pos += 5;
            return ObjValue.makeBool(false);
        }
        if (c == 'n' and _.pos + 4 <= _.src.len and std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
            _.pos += 4;
            return ObjValue.makeNull();
        }
        if (c == '-' or (c >= '0' and c <= '9')) return _.parseNumber();
        return XmlBuilderError.InvalidJson;
    }

    fn parseObject(*_): ObjValue ! XmlBuilderError {
        _.pos += 1; // '{'
        let obj = ObjValue.makeObject();
        errdefer obj.deinit(_.alloc);
        _.skipWs();
        if (_.pos < _.src.len and _.src[_.pos] == '}') {
            _.pos += 1;
            return obj;
        }
        while (true) {
            _.skipWs();
            if (_.pos >= _.src.len or _.src[_.pos] != '"') return XmlBuilderError.InvalidJson;
            const key = try _.parseString();
            errdefer { unsafe { _.alloc.free(key); } }
            _.skipWs();
            if (_.pos >= _.src.len or _.src[_.pos] != ':') return XmlBuilderError.InvalidJson;
            _.pos += 1;
            let val = try _.parseValue();
            errdefer val.deinit(_.alloc);
            obj.entries.append(_.alloc, ObjEntry{ .key = key, .val = val }) catch return XmlBuilderError.OutOfMemory;
            _.skipWs();
            if (_.pos < _.src.len and _.src[_.pos] == ',') {
                _.pos += 1;
                continue;
            }
            if (_.pos < _.src.len and _.src[_.pos] == '}') {
                _.pos += 1;
                return obj;
            }
            return XmlBuilderError.InvalidJson;
        }
    }

    fn parseArray(*_): ObjValue ! XmlBuilderError {
        _.pos += 1; // '['
        let arr = ObjValue.makeArray();
        errdefer arr.deinit(_.alloc);
        _.skipWs();
        if (_.pos < _.src.len and _.src[_.pos] == ']') {
            _.pos += 1;
            return arr;
        }
        while (true) {
            let val = try _.parseValue();
            errdefer val.deinit(_.alloc);
            try arr.push(_.alloc, val);
            _.skipWs();
            if (_.pos < _.src.len and _.src[_.pos] == ',') {
                _.pos += 1;
                continue;
            }
            if (_.pos < _.src.len and _.src[_.pos] == ']') {
                _.pos += 1;
                return arr;
            }
            return XmlBuilderError.InvalidJson;
        }
    }

    fn parseString(*_): ([]u8) ! XmlBuilderError {
        _.pos += 1; // '"'
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(_.alloc);
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') return out.toOwnedSlice(_.alloc) catch return XmlBuilderError.OutOfMemory;
            if (c == '\\') {
                if (_.pos >= _.src.len) return XmlBuilderError.InvalidJson;
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"' or esc == '\\' or esc == '/') out.append(_.alloc, esc) catch return XmlBuilderError.OutOfMemory
                else if (esc == 'n') out.append(_.alloc, '\n') catch return XmlBuilderError.OutOfMemory
                else if (esc == 'r') out.append(_.alloc, '\r') catch return XmlBuilderError.OutOfMemory
                else if (esc == 't') out.append(_.alloc, '\t') catch return XmlBuilderError.OutOfMemory
                else if (esc == 'b') out.append(_.alloc, 0x08) catch return XmlBuilderError.OutOfMemory
                else if (esc == 'f') out.append(_.alloc, 0x0C) catch return XmlBuilderError.OutOfMemory
                else out.append(_.alloc, esc) catch return XmlBuilderError.OutOfMemory;
            } else {
                out.append(_.alloc, c) catch return XmlBuilderError.OutOfMemory;
            }
        }
        return XmlBuilderError.InvalidJson;
    }

    fn parseNumber(*_): ObjValue ! XmlBuilderError {
        const start = _.pos;
        if (_.src[_.pos] == '-') _.pos += 1;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if ((c >= '0' and c <= '9') or c == '.' or c == 'e' or c == 'E' or c == '+' or c == '-') {
                _.pos += 1;
            } else {
                break;
            }
        }
        const num = std.fmt.parseFloat(f64, _.src[start.._.pos]) catch return XmlBuilderError.InvalidJson;
        return ObjValue.makeNumber(num);
    }
}

/// Indentation-based YAML block-mapping/sequence reader matching xmlbuilder2 `YAMLReader`.
pub struct YAMLReader {
    pub static fn parseInto(dom: *XmlDom, parent_id: NodeId, yaml_str: []const u8): void ! XmlBuilderError {
        let lines = ManagedVec<[]const u8>.init(dom.alloc);

        let start: usize = 0;
        let i: usize = 0;
        while (i <= yaml_str.len) {
            if (i == yaml_str.len or yaml_str[i] == '\n') {
                let line = yaml_str[start..i];
                if (line.len > 0 and line[line.len - 1] == '\r') line = line[0 .. line.len - 1];
                const trimmed = trimSpaces(line);
                if (trimmed.len > 0 and trimmed[0] != '#' and !std.mem.eql(u8, trimmed, "---") and !std.mem.eql(u8, trimmed, "...")) {
                    lines.push(line) catch return XmlBuilderError.OutOfMemory;
                }
                start = i + 1;
            }
            i += 1;
        }

        let idx: usize = 0;
        let obj = try parseYamlBlock(dom.alloc, lines.items, &idx, 0);
        defer obj.deinit(dom.alloc);
        try ObjectReader.readInto(dom, parent_id, &obj);
    }
}

fn countIndent(line: []const u8): usize {
    let n: usize = 0;
    while (n < line.len and line[n] == ' ') n += 1;
    return n;
}

fn stripQuotes(s: []const u8): []const u8 {
    if (s.len >= 2 and ((s[0] == '"' and s[s.len - 1] == '"') or (s[0] == '\'' and s[s.len - 1] == '\''))) {
        return s[1 .. s.len - 1];
    }
    return s;
}

fn parseYamlScalar(alloc: std.mem.Allocator, raw: []const u8): ObjValue ! XmlBuilderError {
    const s = trimSpaces(raw);
    if (s.len == 0 or std.mem.eql(u8, s, "null") or std.mem.eql(u8, s, "~")) return ObjValue.makeNull();
    if (std.mem.eql(u8, s, "true")) return ObjValue.makeBool(true);
    if (std.mem.eql(u8, s, "false")) return ObjValue.makeBool(false);
    return ObjValue.makeString(alloc, stripQuotes(s));
}

fn parseYamlBlock(alloc: std.mem.Allocator, lines: []const []const u8, idx: *usize, min_indent: usize): ObjValue ! XmlBuilderError {
    if (idx.* >= lines.len) return ObjValue.makeObject();
    const first_indent = countIndent(lines[idx.*]);
    if (first_indent < min_indent) return ObjValue.makeObject();

    const first_trim = trimSpaces(lines[idx.*]);
    if (std.mem.startsWith(u8, first_trim, "- ") or std.mem.eql(u8, first_trim, "-")) {
        let arr = ObjValue.makeArray();
        errdefer arr.deinit(alloc);
        while (idx.* < lines.len) {
            const ind = countIndent(lines[idx.*]);
            if (ind < first_indent) break;
            const tr = trimSpaces(lines[idx.*]);
            if (!std.mem.startsWith(u8, tr, "-")) break;
            const rest = trimSpaces(tr[1..]);
            idx.* += 1;
            if (rest.len > 0) {
                try arr.push(alloc, try parseYamlScalar(alloc, rest));
            } else {
                try arr.push(alloc, try parseYamlBlock(alloc, lines, idx, first_indent + 1));
            }
        }
        return arr;
    }

    let obj = ObjValue.makeObject();
    errdefer obj.deinit(alloc);
    while (idx.* < lines.len) {
        const ind = countIndent(lines[idx.*]);
        if (ind < first_indent) break;
        if (ind > first_indent) break;
        const tr = trimSpaces(lines[idx.*]);
        if (colon := std.mem.indexOfScalar(u8, tr, ':')) {
            const key = stripQuotes(trimSpaces(tr[0..colon]));
            const rest = trimSpaces(tr[colon + 1 ..]);
            idx.* += 1;
            if (rest.len > 0) {
                try obj.put(alloc, key, try parseYamlScalar(alloc, rest));
            } else if (idx.* < lines.len and countIndent(lines[idx.*]) > first_indent) {
                try obj.put(alloc, key, try parseYamlBlock(alloc, lines, idx, first_indent + 1));
            } else {
                try obj.put(alloc, key, ObjValue.makeNull());
            }
        } else {
            idx.* += 1;
        }
    }
    return obj;
}
