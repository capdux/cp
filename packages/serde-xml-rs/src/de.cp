// XML Deserializer (`Deserializer`, `from_str`, `fromStr`, `from_str_value`, `fromStrValue`)
const std = @import("std");
import { TEXT, CONTENT, SerdeXml, ParserConfig } from "./config";
import { SerdeXmlError } from "./error";
import { EventReader, Event, Element, parse_xml_bool } from "./event_reader";
import { XmlValue, XmlElementValue, XmlField } from "./value";

/// Parse a primitive value of type `T` from an XML text slice.
pub fn parseScalar(comptime T: type, alloc: std.mem.Allocator, text: []const u8): !T {
    const trimmed = std.mem.trim(u8, text, " \t\r\n");
    if (T == bool) {
        return parse_xml_bool(trimmed);
    }
    if (T == []u8 || T == []const u8) {
        return alloc.dupe(u8, text);
    }
    const info = @typeInfo(T);
    switch (info) {
        .int => {
            return std.fmt.parseInt(T, trimmed, 10) catch return error.ParseInt;
        },
        .float => {
            return std.fmt.parseFloat(T, trimmed) catch return error.ParseFloat;
        },
        .@"enum" => {
            return std.meta.stringToEnum(T, trimmed) orelse return error.Unexpected;
        },
        .optional => |opt| {
            if (trimmed.len == 0) return @as(T, null);
            return try parseScalar(opt.child, alloc, text);
        },
        else => return error.Unsupported,
    }
}

/// XML Deserializer built on `EventReader`, supporting both dynamic `XmlValue` and typed CP structs.
pub struct Deserializer {
    reader: EventReader,
    overlapping_sequences: bool = false,

    pub static fn new(input: []const u8): Deserializer {
        return Deserializer {
            reader: EventReader.new(input),
            overlapping_sequences: false,
        };
    }

    pub static fn fromConfig(cfg: SerdeXml, input: []const u8): Deserializer {
        return Deserializer {
            reader: EventReader.fromConfig(input, cfg.parser_cfg),
            overlapping_sequences: cfg.overlapping_sequences,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.reader.deinit(alloc);
    }

    /// Deserialize the next XML element into a dynamic `XmlValue.Element`.
    pub fn deserializeValue(*_, alloc: std.mem.Allocator): !XmlValue {
        let start = try _.reader.startElement(alloc);
        defer start.deinit(alloc);
        const elem = try _.readElementValue(alloc, &start);
        return XmlValue.elementVal(elem);
    }

    fn readElementValue(*_, alloc: std.mem.Allocator, start: *const Element): !XmlElementValue {
        const tag_qname = try start.qname(alloc);
        defer alloc.free(tag_qname);
        let out = try XmlElementValue.init(alloc, tag_qname);
        errdefer out.deinit(alloc);

        for (attr of start.attributes.items) {
            const aq = try attr.qname(alloc);
            defer alloc.free(aq);
            try out.addAttr(alloc, aq, attr.value);
        }

        let text_accum: std.ArrayList(u8) = .empty;
        defer text_accum.deinit(alloc);

        while (true) {
            let ev = try _.reader.next(alloc);
            switch (ev) {
                .EndElement => break,
                .Eof => return error.UnexpectedEof,
                .Text => |t| {
                    defer alloc.free(t);
                    try text_accum.appendSlice(alloc, t);
                },
                .StartElement => |child_start| {
                    let cs = child_start;
                    defer cs.deinit(alloc);
                    const child_qname = try cs.qname(alloc);
                    defer alloc.free(child_qname);
                    let child_elem = try _.readElementValue(alloc, &cs);
                    let child_val = XmlValue.elementVal(child_elem);

                    // Merge repeated child elements into a Seq when overlapping_sequences or adjacent
                    if (existing := out.getFieldMut(child_qname)) {
                        const can_merge = _.overlapping_sequences ||
                            (out.fields.items.len > 0 && std.mem.eql(u8, out.fields.items[out.fields.items.len - 1].key, child_qname));
                        if (can_merge) {
                            switch (existing.*) {
                                .Seq => |*seq| {
                                    try seq.append(alloc, child_val);
                                },
                                else => {
                                    let prev = existing.*;
                                    let seq: std.ArrayList(XmlValue) = .empty;
                                    errdefer {
                                        for (i of 0..seq.items.len) seq.items[i].deinit(alloc);
                                        seq.deinit(alloc);
                                    }
                                    try seq.append(alloc, prev);
                                    try seq.append(alloc, child_val);
                                    existing.* = XmlValue { .Seq = seq };
                                },
                            }
                            continue;
                        }
                    }
                    try out.addField(alloc, child_qname, child_val);
                },
            }
        }

        if (text_accum.items.len > 0) {
            try out.setText(alloc, text_accum.items);
        }
        return out;
    }

    /// Collect all immediate text inside the currently opened element up to its matching `EndElement`.
    fn readElementText(*_, alloc: std.mem.Allocator): ![]u8 {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);
        while (true) {
            let ev = try _.reader.next(alloc);
            switch (ev) {
                .EndElement => break,
                .Eof => return error.UnexpectedEof,
                .Text => |t| {
                    defer alloc.free(t);
                    try buf.appendSlice(alloc, t);
                },
                .StartElement => |el| {
                    let e = el;
                    e.deinit(alloc);
                    try _.reader.skipRestOfElement(alloc);
                },
            }
        }
        return buf.toOwnedSlice(alloc);
    }

    /// Deserialize the XML document into a strongly-typed CP value `T`.
    pub fn deserialize(*_, comptime T: type, alloc: std.mem.Allocator): !T {
        if (T == XmlValue) {
            return _.deserializeValue(alloc);
        }
        let root = try _.reader.startElement(alloc);
        defer root.deinit(alloc);
        return _.deserializeFromElement(T, alloc, &root);
    }

    fn deserializeFromElement(*_, comptime T: type, alloc: std.mem.Allocator, elem: *const Element): !T {
        if (T == XmlValue) {
            const v = try _.readElementValue(alloc, elem);
            return XmlValue.elementVal(v);
        }
        const info = @typeInfo(T);
        switch (info) {
            .bool, .int, .float, .@"enum" => {
                const text = try _.readElementText(alloc);
                defer alloc.free(text);
                return parseScalar(T, alloc, text);
            },
            .pointer => |ptr| {
                if (ptr.size == .slice && ptr.child == u8) {
                    return _.readElementText(alloc);
                }
                return error.Unsupported;
            },
            .optional => |opt| {
                const pk = try _.reader.peek(alloc);
                if (pk.* == .EndElement && elem.attributes.items.len == 0) {
                    try _.reader.endElement(alloc);
                    return @as(T, null);
                }
                return try _.deserializeFromElement(opt.child, alloc, elem);
            },
            .@"struct" => {
                return _.deserializeStruct(T, alloc, elem);
            },
            else => return error.Unsupported,
        }
    }

    fn deserializeStruct(*_, comptime T: type, alloc: std.mem.Allocator, elem: *const Element): !T {
        const st = @typeInfo(T).@"struct";
        let result: T = undefined;
        let seen: [st.field_names.len]bool = undefined;
        inline for (idx of 0..st.field_names.len) {
            const fname = st.field_names[idx];
            const FType = st.field_types[idx];
            seen[idx] = false;
            if (def_ptr := st.field_attrs[idx].default_value_ptr) {
                const aligned: *const FType = unsafe { @ptrCast(@alignCast(def_ptr)) };
                @field(result, fname) = aligned.*;
                seen[idx] = true;
            } else if (@typeInfo(FType) == .optional) {
                @field(result, fname) = null;
                seen[idx] = true;
            }
        }

        // 1. Populate fields matching attributes on the start element
        for (attr of elem.attributes.items) {
            inline for (idx of 0..st.field_names.len) {
                const fname = st.field_names[idx];
                const FType = st.field_types[idx];
                if (attr.matchesName(fname)) {
                    @field(result, fname) = try parseFieldFromAttr(FType, alloc, attr.value);
                    seen[idx] = true;
                }
            }
        }

        // 2. Consume child events until matching EndElement
        let text_accum: std.ArrayList(u8) = .empty;
        defer text_accum.deinit(alloc);

        while (true) {
            let ev = try _.reader.next(alloc);
            switch (ev) {
                .EndElement => break,
                .Eof => return error.UnexpectedEof,
                .Text => |t| {
                    defer alloc.free(t);
                    try text_accum.appendSlice(alloc, t);
                },
                .StartElement => |child_start| {
                    let cs = child_start;
                    defer cs.deinit(alloc);
                    let matched = false;
                    inline for (idx of 0..st.field_names.len) {
                        const fname = st.field_names[idx];
                        const FType = st.field_types[idx];
                        if (!matched && std.mem.eql(u8, cs.name, fname)) {
                            matched = true;
                            @field(result, fname) = try _.deserializeFromElement(FType, alloc, &cs);
                            seen[idx] = true;
                        }
                    }
                    if (!matched) {
                        try _.reader.skipRestOfElement(alloc);
                    }
                },
            }
        }

        // 3. Assign accumulated text to `text` or `value` field if present and not yet populated
        if (text_accum.items.len > 0) {
            inline for (idx of 0..st.field_names.len) {
                const fname = st.field_names[idx];
                const FType = st.field_types[idx];
                if (std.mem.eql(u8, fname, "text") || std.mem.eql(u8, fname, TEXT) || std.mem.eql(u8, fname, CONTENT)) {
                    if (!seen[idx] || std.mem.eql(u8, fname, "text") || std.mem.eql(u8, fname, TEXT)) {
                        @field(result, fname) = try parseFieldFromAttr(FType, alloc, text_accum.items);
                        seen[idx] = true;
                    }
                }
            }
        }

        // 4. Verify all required fields were populated
        inline for (idx of 0..st.field_names.len) {
            if (!seen[idx]) {
                return error.Unexpected;
            }
        }
        return result;
    }
}

fn parseFieldFromAttr(comptime F: type, alloc: std.mem.Allocator, raw: []const u8): !F {
    const info = @typeInfo(F);
    switch (info) {
        .optional => |opt| return try parseScalar(opt.child, alloc, raw),
        else => return try parseScalar(F, alloc, raw),
    }
}

/// Deserialize a typed value `T` from an XML string using default `SerdeXml` configuration.
pub fn from_str(comptime T: type, alloc: std.mem.Allocator, xml_str: []const u8): !T {
    let de = Deserializer.new(xml_str);
    defer de.deinit(alloc);
    return de.deserialize(T, alloc);
}

/// CamelCase alias for `from_str`.
pub fn fromStr(comptime T: type, alloc: std.mem.Allocator, xml_str: []const u8): !T {
    return from_str(T, alloc, xml_str);
}

/// Deserialize a typed value `T` from an XML string using explicit `SerdeXml` configuration.
pub fn from_str_with_config(
    comptime T: type,
    alloc: std.mem.Allocator,
    cfg: SerdeXml,
    xml_str: []const u8,
): !T {
    let de = Deserializer.fromConfig(cfg, xml_str);
    defer de.deinit(alloc);
    return de.deserialize(T, alloc);
}

/// Deserialize any XML document into a dynamic `XmlValue` tree.
pub fn from_str_value(alloc: std.mem.Allocator, xml_str: []const u8): !XmlValue {
    let de = Deserializer.new(xml_str);
    defer de.deinit(alloc);
    return de.deserializeValue(alloc);
}

/// CamelCase alias for `from_str_value`.
pub fn fromStrValue(alloc: std.mem.Allocator, xml_str: []const u8): !XmlValue {
    return from_str_value(alloc, xml_str);
}

/// Deserialize any XML document into a dynamic `XmlValue` tree with explicit `SerdeXml` config.
pub fn from_str_value_with_config(alloc: std.mem.Allocator, cfg: SerdeXml, xml_str: []const u8): !XmlValue {
    let de = Deserializer.fromConfig(cfg, xml_str);
    defer de.deinit(alloc);
    return de.deserializeValue(alloc);
}
