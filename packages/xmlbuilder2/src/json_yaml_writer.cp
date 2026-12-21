// JSONWriter and YAMLWriter matching xmlbuilder2 `JSONWriter.js` & `YAMLWriter.js`.

const std = @import("std");
import { XmlBuilderError, WriterOptions, appendJsonEscaped } from "./constants.cp";
import { XmlDom, NodeId } from "./dom.cp";
import { ObjValue, ObjKind } from "./json_yaml_reader.cp";
import { ObjectWriter } from "./object_writer.cp";

/// Serializes an `XmlDom` (or `ObjValue`) into compact or pretty-printed JSON.
pub struct JSONWriter {
    alloc: std.mem.Allocator,
    opts: WriterOptions,
    out: std.ArrayList(u8) = std.ArrayList(u8).empty,

    pub static fn serialize(alloc: std.mem.Allocator, dom: *const XmlDom, opts: WriterOptions): ([]u8) ! XmlBuilderError {
        let obj = try ObjectWriter.serialize(alloc, dom, opts);
        defer obj.deinit(alloc);
        return JSONWriter.serializeObj(alloc, &obj, opts);
    }

    pub static fn serializeNode(alloc: std.mem.Allocator, dom: *const XmlDom, node_id: NodeId, opts: WriterOptions): ([]u8) ! XmlBuilderError {
        let obj = try ObjectWriter.serializeNode(alloc, dom, node_id, opts);
        defer obj.deinit(alloc);
        return JSONWriter.serializeObj(alloc, &obj, opts);
    }

    pub static fn serializeObj(alloc: std.mem.Allocator, obj: *const ObjValue, opts: WriterOptions): ([]u8) ! XmlBuilderError {
        let w = JSONWriter{ .alloc = alloc, .opts = opts };
        errdefer w.out.deinit(alloc);
        if (opts.pretty_print and opts.offset > 0) try w.appendIndent(opts.offset);
        try w.writeValue(obj, opts.offset);
        return w.out.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
    }

    fn appendIndent(*_, level: usize): void ! XmlBuilderError {
        let i: usize = 0;
        while (i < level) {
            _.out.appendSlice(_.alloc, _.opts.indent) catch return XmlBuilderError.OutOfMemory;
            i += 1;
        }
    }

    fn writeValue(*_, val: *const ObjValue, level: usize): void ! XmlBuilderError {
        if (val.kind == ObjKind.Null) {
            _.out.appendSlice(_.alloc, "null") catch return XmlBuilderError.OutOfMemory;
            return;
        }
        if (val.kind == ObjKind.Bool) {
            _.out.appendSlice(_.alloc, if (val.flag) "true" else "false") catch return XmlBuilderError.OutOfMemory;
            return;
        }
        if (val.kind == ObjKind.Number) {
            const s = try val.formatScalar(_.alloc);
            defer { unsafe { _.alloc.free(s); } }
            _.out.appendSlice(_.alloc, s) catch return XmlBuilderError.OutOfMemory;
            return;
        }
        if (val.kind == ObjKind.String) {
            try appendJsonEscaped(_.alloc, &_.out, val.str);
            return;
        }
        if (val.kind == ObjKind.Array) {
            if (val.items.items.len == 0) {
                _.out.appendSlice(_.alloc, "[]") catch return XmlBuilderError.OutOfMemory;
                return;
            }
            _.out.append(_.alloc, '[') catch return XmlBuilderError.OutOfMemory;
            let i: usize = 0;
            while (i < val.items.items.len) {
                if (i > 0) _.out.append(_.alloc, ',') catch return XmlBuilderError.OutOfMemory;
                if (_.opts.pretty_print) {
                    _.out.appendSlice(_.alloc, _.opts.newline) catch return XmlBuilderError.OutOfMemory;
                    try _.appendIndent(level + 1);
                }
                try _.writeValue(&val.items.items[i], level + 1);
                i += 1;
            }
            if (_.opts.pretty_print) {
                _.out.appendSlice(_.alloc, _.opts.newline) catch return XmlBuilderError.OutOfMemory;
                try _.appendIndent(level);
            }
            _.out.append(_.alloc, ']') catch return XmlBuilderError.OutOfMemory;
            return;
        }

        // Object
        if (val.entries.items.len == 0) {
            _.out.appendSlice(_.alloc, "{}") catch return XmlBuilderError.OutOfMemory;
            return;
        }
        _.out.append(_.alloc, '{') catch return XmlBuilderError.OutOfMemory;
        let i: usize = 0;
        while (i < val.entries.items.len) {
            if (i > 0) _.out.append(_.alloc, ',') catch return XmlBuilderError.OutOfMemory;
            if (_.opts.pretty_print) {
                _.out.appendSlice(_.alloc, _.opts.newline) catch return XmlBuilderError.OutOfMemory;
                try _.appendIndent(level + 1);
            }
            try appendJsonEscaped(_.alloc, &_.out, val.entries.items[i].key);
            if (_.opts.pretty_print) {
                _.out.appendSlice(_.alloc, ": ") catch return XmlBuilderError.OutOfMemory;
            } else {
                _.out.append(_.alloc, ':') catch return XmlBuilderError.OutOfMemory;
            }
            try _.writeValue(&val.entries.items[i].val, level + 1);
            i += 1;
        }
        if (_.opts.pretty_print) {
            _.out.appendSlice(_.alloc, _.opts.newline) catch return XmlBuilderError.OutOfMemory;
            try _.appendIndent(level);
        }
        _.out.append(_.alloc, '}') catch return XmlBuilderError.OutOfMemory;
    }
}

/// Serializes an `XmlDom` (or `ObjValue`) into YAML 1.2 block syntax.
pub struct YAMLWriter {
    alloc: std.mem.Allocator,
    opts: WriterOptions,
    out: std.ArrayList(u8) = std.ArrayList(u8).empty,

    pub static fn serialize(alloc: std.mem.Allocator, dom: *const XmlDom, opts: WriterOptions): ([]u8) ! XmlBuilderError {
        let obj = try ObjectWriter.serialize(alloc, dom, opts);
        defer obj.deinit(alloc);
        return YAMLWriter.serializeObj(alloc, &obj, opts);
    }

    pub static fn serializeNode(alloc: std.mem.Allocator, dom: *const XmlDom, node_id: NodeId, opts: WriterOptions): ([]u8) ! XmlBuilderError {
        let obj = try ObjectWriter.serializeNode(alloc, dom, node_id, opts);
        defer obj.deinit(alloc);
        return YAMLWriter.serializeObj(alloc, &obj, opts);
    }

    pub static fn serializeObj(alloc: std.mem.Allocator, obj: *const ObjValue, opts: WriterOptions): ([]u8) ! XmlBuilderError {
        let w = YAMLWriter{ .alloc = alloc, .opts = opts };
        errdefer w.out.deinit(alloc);
        try w.writeValue(obj, opts.offset, false);
        return w.out.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
    }

    fn appendIndent(*_, level: usize): void ! XmlBuilderError {
        const ind = if (_.opts.indent.len > 0) _.opts.indent else "  ";
        let i: usize = 0;
        while (i < level) {
            _.out.appendSlice(_.alloc, ind) catch return XmlBuilderError.OutOfMemory;
            i += 1;
        }
    }

    fn writeYamlScalar(*_, s: []const u8): void ! XmlBuilderError {
        if (needsYamlQuoting(s)) {
            try appendJsonEscaped(_.alloc, &_.out, s);
        } else {
            _.out.appendSlice(_.alloc, s) catch return XmlBuilderError.OutOfMemory;
        }
    }

    fn writeValue(*_, val: *const ObjValue, level: usize, inline_first: bool): void ! XmlBuilderError {
        if (val.kind == ObjKind.Null) {
            _.out.appendSlice(_.alloc, "null") catch return XmlBuilderError.OutOfMemory;
            return;
        }
        if (val.kind == ObjKind.Bool) {
            _.out.appendSlice(_.alloc, if (val.flag) "true" else "false") catch return XmlBuilderError.OutOfMemory;
            return;
        }
        if (val.kind == ObjKind.Number) {
            const s = try val.formatScalar(_.alloc);
            defer { unsafe { _.alloc.free(s); } }
            _.out.appendSlice(_.alloc, s) catch return XmlBuilderError.OutOfMemory;
            return;
        }
        if (val.kind == ObjKind.String) {
            try _.writeYamlScalar(val.str);
            return;
        }
        if (val.kind == ObjKind.Array) {
            if (val.items.items.len == 0) {
                _.out.appendSlice(_.alloc, "[]") catch return XmlBuilderError.OutOfMemory;
                return;
            }
            let i: usize = 0;
            while (i < val.items.items.len) {
                if (i > 0 or !inline_first) {
                    if (i > 0) _.out.appendSlice(_.alloc, _.opts.newline) catch return XmlBuilderError.OutOfMemory;
                    try _.appendIndent(level);
                }
                _.out.appendSlice(_.alloc, "- ") catch return XmlBuilderError.OutOfMemory;
                const item = &val.items.items[i];
                if (item.kind == ObjKind.Object and item.entries.items.len > 0) {
                    try _.writeValue(item, level + 1, true);
                } else {
                    try _.writeValue(item, level + 1, false);
                }
                i += 1;
            }
            return;
        }

        // Object
        if (val.entries.items.len == 0) {
            _.out.appendSlice(_.alloc, "{}") catch return XmlBuilderError.OutOfMemory;
            return;
        }
        let i: usize = 0;
        while (i < val.entries.items.len) {
            if (i > 0) {
                _.out.appendSlice(_.alloc, _.opts.newline) catch return XmlBuilderError.OutOfMemory;
                try _.appendIndent(level);
            } else if (!inline_first) {
                try _.appendIndent(level);
            }
            try _.writeYamlScalar(val.entries.items[i].key);
            const ev = &val.entries.items[i].val;
            if ((ev.kind == ObjKind.Object and ev.entries.items.len > 0) or
                (ev.kind == ObjKind.Array and ev.items.items.len > 0))
            {
                _.out.append(_.alloc, ':') catch return XmlBuilderError.OutOfMemory;
                _.out.appendSlice(_.alloc, _.opts.newline) catch return XmlBuilderError.OutOfMemory;
                try _.writeValue(ev, level + 1, false);
            } else {
                _.out.appendSlice(_.alloc, ": ") catch return XmlBuilderError.OutOfMemory;
                try _.writeValue(ev, level + 1, false);
            }
            i += 1;
        }
    }
}

fn needsYamlQuoting(s: []const u8): bool {
    if (s.len == 0) return true;
    if (std.mem.eql(u8, s, "true") or std.mem.eql(u8, s, "false") or
        std.mem.eql(u8, s, "null") or std.mem.eql(u8, s, "~") or
        std.mem.eql(u8, s, "yes") or std.mem.eql(u8, s, "no"))
    {
        return true;
    }
    const c0 = s[0];
    if (c0 == ' ' or c0 == '@' or c0 == '#' or c0 == '!' or c0 == '?' or c0 == '$' or
        c0 == '-' or c0 == ':' or c0 == '[' or c0 == ']' or c0 == '{' or c0 == '}' or
        c0 == '&' or c0 == '*' or c0 == '\'' or c0 == '"' or c0 == '%' or c0 == '|')
    {
        return true;
    }
    if (s[s.len - 1] == ' ') return true;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '\n' or c == '\r' or c == '\t' or c == ':' or c == '#') return true;
        i += 1;
    }
    return false;
}
