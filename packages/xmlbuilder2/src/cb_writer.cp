// Streaming Callback Writers (XMLCBWriter, JSONCBWriter, YAMLCBWriter) and XMLBuilderCB
// matching xmlbuilder2 `XMLBuilderCBImpl.js` & `writers/*CBWriter.js`.

const std = @import("std");
import {
    XmlBuilderError,
    CBWriterOptions,
    SerializeFormat,
    encodeTextValue,
    encodeAttributeValue,
    appendJsonEscaped,
} from "./constants.cp";

pub type DataChunkCallback = fn (user_ctx: (*anyopaque)?, chunk: []const u8, level: usize) void;
pub type EndStreamCallback = fn (user_ctx: (*anyopaque)?) void;

struct OpenFrame {
    name: []u8,
    has_children: bool = false,
    tag_closed: bool = false,
    child_count: usize = 0,
}

/// Streaming callback XML/JSON/YAML builder matching `xmlbuilder2.createCB()` / `fragmentCB()`.
pub struct XMLBuilderCB {
    alloc: std.mem.Allocator,
    opts: CBWriterOptions,
    is_fragment: bool = false,
    started: bool = false,
    ended: bool = false,
    stack: std.ArrayList(OpenFrame) = std.ArrayList(OpenFrame).empty,
    buffer: std.ArrayList(u8) = std.ArrayList(u8).empty,
    data_cb: DataChunkCallback? = null,
    end_cb: EndStreamCallback? = null,
    user_ctx: (*anyopaque)? = null,

    pub static fn init(alloc: std.mem.Allocator, is_fragment: bool, opts: CBWriterOptions): XMLBuilderCB {
        return XMLBuilderCB{
            .alloc = alloc,
            .opts = opts,
            .is_fragment = is_fragment,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.stack.items.len) {
            unsafe { _.alloc.free(_.stack.items[i].name); }
            i += 1;
        }
        _.stack.deinit(_.alloc);
        _.buffer.deinit(_.alloc);
    }

    pub fn onData(*_, cb: DataChunkCallback, user_ctx: (*anyopaque)?): *XMLBuilderCB {
        _.data_cb = cb;
        _.user_ctx = user_ctx;
        return _;
    }

    pub fn onEnd(*_, cb: EndStreamCallback): *XMLBuilderCB {
        _.end_cb = cb;
        return _;
    }

    fn emit(*_, chunk: []const u8): void ! XmlBuilderError {
        if (chunk.len == 0) return;
        if (cb := _.data_cb) {
            cb(_.user_ctx, chunk, _.stack.items.len);
        } else {
            _.buffer.appendSlice(_.alloc, chunk) catch return XmlBuilderError.OutOfMemory;
        }
    }

    fn emitIndent(*_, level: usize): void ! XmlBuilderError {
        if (!_.opts.pretty_print) return;
        let i: usize = 0;
        while (i < level) {
            try _.emit(_.opts.indent);
            i += 1;
        }
    }

    fn ensureParentClosed(*_): void ! XmlBuilderError {
        if (_.stack.items.len == 0) return;
        const top_idx = _.stack.items.len - 1;
        if (!_.stack.items[top_idx].tag_closed) {
            if (_.opts.format == SerializeFormat.Xml) {
                try _.emit(">");
            }
            _.stack.items[top_idx].tag_closed = true;
        }
        _.stack.items[top_idx].has_children = true;
    }

    pub fn dec(*_, version: []const u8, encoding: ([]const u8)?, standalone: bool?): (*XMLBuilderCB) ! XmlBuilderError {
        if (_.is_fragment or _.opts.format != SerializeFormat.Xml) return _;
        try _.emit("<?xml version=\"");
        try _.emit(version);
        try _.emit("\"");
        if (enc := encoding) {
            try _.emit(" encoding=\"");
            try _.emit(enc);
            try _.emit("\"");
        }
        if (st := standalone) {
            try _.emit(" standalone=\"");
            try _.emit(if (st) "yes" else "no");
            try _.emit("\"");
        }
        try _.emit("?>");
        if (_.opts.pretty_print) try _.emit(_.opts.newline);
        _.started = true;
        return _;
    }

    pub fn dtd(*_, name: []const u8, pub_id: []const u8, sys_id: []const u8): (*XMLBuilderCB) ! XmlBuilderError {
        if (_.is_fragment or _.opts.format != SerializeFormat.Xml) return _;
        try _.emit("<!DOCTYPE ");
        try _.emit(name);
        if (pub_id.len > 0 and sys_id.len > 0) {
            try _.emit(" PUBLIC \"");
            try _.emit(pub_id);
            try _.emit("\" \"");
            try _.emit(sys_id);
            try _.emit("\"");
        } else if (pub_id.len > 0) {
            try _.emit(" PUBLIC \"");
            try _.emit(pub_id);
            try _.emit("\"");
        } else if (sys_id.len > 0) {
            try _.emit(" SYSTEM \"");
            try _.emit(sys_id);
            try _.emit("\"");
        }
        try _.emit(">");
        if (_.opts.pretty_print) try _.emit(_.opts.newline);
        _.started = true;
        return _;
    }

    pub fn ele(*_, name: []const u8): (*XMLBuilderCB) ! XmlBuilderError {
        if (_.opts.format == SerializeFormat.Json) {
            return _.eleJson(name);
        }
        if (_.opts.format == SerializeFormat.Yaml) {
            return _.eleYaml(name);
        }
        try _.ensureParentClosed();
        const level = _.stack.items.len + _.opts.offset;
        if (_.opts.pretty_print and (_.started or _.stack.items.len > 0)) {
            if (_.stack.items.len > 0) try _.emit(_.opts.newline);
            try _.emitIndent(level);
        }
        try _.emit("<");
        try _.emit(name);
        const dup_name = unsafe { _.alloc.dupe(u8, name) } catch return XmlBuilderError.OutOfMemory;
        _.stack.append(_.alloc, OpenFrame{ .name = dup_name }) catch {
            unsafe { _.alloc.free(dup_name); }
            return XmlBuilderError.OutOfMemory;
        };
        _.started = true;
        return _;
    }

    fn eleJson(*_, name: []const u8): (*XMLBuilderCB) ! XmlBuilderError {
        if (_.stack.items.len == 0) {
            try _.emit("{");
        } else {
            let top = &_.stack.items[_.stack.items.len - 1];
            if (top.child_count > 0) try _.emit(",");
            top.child_count += 1;
        }
        let key_buf = std.ArrayList(u8).empty;
        defer key_buf.deinit(_.alloc);
        try appendJsonEscaped(_.alloc, &key_buf, name);
        try _.emit(key_buf.items);
        try _.emit(":{");
        const dup_name = unsafe { _.alloc.dupe(u8, name) } catch return XmlBuilderError.OutOfMemory;
        _.stack.append(_.alloc, OpenFrame{ .name = dup_name, .tag_closed = true }) catch {
            unsafe { _.alloc.free(dup_name); }
            return XmlBuilderError.OutOfMemory;
        };
        _.started = true;
        return _;
    }

    fn eleYaml(*_, name: []const u8): (*XMLBuilderCB) ! XmlBuilderError {
        const level = _.stack.items.len + _.opts.offset;
        if (_.started) try _.emit(_.opts.newline);
        let i: usize = 0;
        while (i < level) {
            try _.emit(_.opts.indent);
            i += 1;
        }
        try _.emit(name);
        try _.emit(":");
        const dup_name = unsafe { _.alloc.dupe(u8, name) } catch return XmlBuilderError.OutOfMemory;
        _.stack.append(_.alloc, OpenFrame{ .name = dup_name, .tag_closed = true }) catch {
            unsafe { _.alloc.free(dup_name); }
            return XmlBuilderError.OutOfMemory;
        };
        _.started = true;
        return _;
    }

    pub fn att(*_, name: []const u8, value: []const u8): (*XMLBuilderCB) ! XmlBuilderError {
        if (_.stack.items.len == 0) return XmlBuilderError.InvalidNodeOperation;
        const top_idx = _.stack.items.len - 1;
        if (_.opts.format == SerializeFormat.Json) {
            if (_.stack.items[top_idx].child_count > 0) try _.emit(",");
            _.stack.items[top_idx].child_count += 1;
            let kb = std.ArrayList(u8).empty;
            defer kb.deinit(_.alloc);
            const full_k = std.fmt.allocPrint(_.alloc, "{s}{s}", .{ _.opts.convert.att, name }) catch return XmlBuilderError.OutOfMemory;
            defer { unsafe { _.alloc.free(full_k); } }
            try appendJsonEscaped(_.alloc, &kb, full_k);
            try _.emit(kb.items);
            try _.emit(":");
            kb.clearRetainingCapacity();
            try appendJsonEscaped(_.alloc, &kb, value);
            try _.emit(kb.items);
            return _;
        }
        if (_.opts.format == SerializeFormat.Yaml) {
            try _.emit(_.opts.newline);
            let i: usize = 0;
            while (i < _.stack.items.len + _.opts.offset) {
                try _.emit(_.opts.indent);
                i += 1;
            }
            try _.emit("\"");
            try _.emit(_.opts.convert.att);
            try _.emit(name);
            try _.emit("\": \"");
            try _.emit(value);
            try _.emit("\"");
            return _;
        }
        if (_.stack.items[top_idx].tag_closed) return XmlBuilderError.InvalidNodeOperation;
        const enc = try encodeAttributeValue(_.alloc, value, _.opts.no_double_encoding);
        defer { unsafe { _.alloc.free(enc); } }
        try _.emit(" ");
        try _.emit(name);
        try _.emit("=\"");
        try _.emit(enc);
        try _.emit("\"");
        return _;
    }

    pub fn txt(*_, content: []const u8): (*XMLBuilderCB) ! XmlBuilderError {
        if (_.opts.format == SerializeFormat.Json) {
            if (_.stack.items.len > 0) {
                const top_idx = _.stack.items.len - 1;
                if (_.stack.items[top_idx].child_count > 0) try _.emit(",");
                _.stack.items[top_idx].child_count += 1;
            }
            let kb = std.ArrayList(u8).empty;
            defer kb.deinit(_.alloc);
            try appendJsonEscaped(_.alloc, &kb, _.opts.convert.text);
            try _.emit(kb.items);
            try _.emit(":");
            kb.clearRetainingCapacity();
            try appendJsonEscaped(_.alloc, &kb, content);
            try _.emit(kb.items);
            return _;
        }
        if (_.opts.format == SerializeFormat.Yaml) {
            try _.emit(" ");
            try _.emit(content);
            return _;
        }
        try _.ensureParentClosed();
        const enc = try encodeTextValue(_.alloc, content, _.opts.no_double_encoding);
        defer { unsafe { _.alloc.free(enc); } }
        try _.emit(enc);
        return _;
    }

    pub fn dat(*_, content: []const u8): (*XMLBuilderCB) ! XmlBuilderError {
        if (_.opts.format != SerializeFormat.Xml) return _.txt(content);
        try _.ensureParentClosed();
        try _.emit("<![CDATA[");
        try _.emit(content);
        try _.emit("]]>");
        return _;
    }

    pub fn com(*_, content: []const u8): (*XMLBuilderCB) ! XmlBuilderError {
        if (_.opts.format != SerializeFormat.Xml) return _;
        try _.ensureParentClosed();
        if (_.opts.pretty_print and _.stack.items.len > 0) {
            try _.emit(_.opts.newline);
            try _.emitIndent(_.stack.items.len + _.opts.offset);
        }
        try _.emit("<!--");
        try _.emit(content);
        try _.emit("-->");
        return _;
    }

    pub fn ins(*_, target: []const u8, content: []const u8): (*XMLBuilderCB) ! XmlBuilderError {
        if (_.opts.format != SerializeFormat.Xml) return _;
        try _.ensureParentClosed();
        if (_.opts.pretty_print and _.stack.items.len > 0) {
            try _.emit(_.opts.newline);
            try _.emitIndent(_.stack.items.len + _.opts.offset);
        }
        try _.emit("<?");
        try _.emit(target);
        if (content.len > 0) {
            try _.emit(" ");
            try _.emit(content);
        }
        try _.emit("?>");
        return _;
    }

    pub fn up(*_): (*XMLBuilderCB) ! XmlBuilderError {
        if (_.stack.items.len == 0) return _;
        const frame = _.stack.pop().?;
        defer { unsafe { _.alloc.free(frame.name); } }

        if (_.opts.format == SerializeFormat.Json) {
            try _.emit("}");
            if (_.stack.items.len == 0) try _.emit("}");
            return _;
        }
        if (_.opts.format == SerializeFormat.Yaml) {
            return _;
        }

        if (!frame.tag_closed) {
            if (_.opts.allow_empty_tags) {
                try _.emit("></");
                try _.emit(frame.name);
                try _.emit(">");
            } else if (_.opts.space_before_slash) {
                try _.emit(" />");
            } else {
                try _.emit("/>");
            }
        } else {
            if (_.opts.pretty_print and frame.has_children) {
                try _.emit(_.opts.newline);
                try _.emitIndent(_.stack.items.len + _.opts.offset);
            }
            try _.emit("</");
            try _.emit(frame.name);
            try _.emit(">");
        }
        return _;
    }

    pub fn end(*_): void ! XmlBuilderError {
        while (_.stack.items.len > 0) {
            * = try _.up();
        }
        _.ended = true;
        if (cb := _.end_cb) cb(_.user_ctx);
    }

    pub fn output(): []const u8 {
        return _.buffer.items;
    }

    pub fn toOwnedOutput(*_): ([]u8) ! XmlBuilderError {
        if (!_.ended) try _.end();
        return _.buffer.toOwnedSlice(_.alloc) catch return XmlBuilderError.OutOfMemory;
    }
}

pub fn createCB(alloc: std.mem.Allocator, opts: CBWriterOptions): XMLBuilderCB {
    return XMLBuilderCB.init(alloc, false, opts);
}

pub fn fragmentCB(alloc: std.mem.Allocator, opts: CBWriterOptions): XMLBuilderCB {
    return XMLBuilderCB.init(alloc, true, opts);
}
