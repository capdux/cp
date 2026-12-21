// XML Serializer (`Serializer`, `to_string`, `toString`, `to_string_value`, `toStringValue`)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { TEXT, CONTENT, ATTR_PREFIX, SerdeXml, EmitterConfig, Namespaces } from "./config";
import { SerdeXmlError } from "./error";
import { EventWriter, WriteAttribute } from "./event_writer";
import { XmlValue, XmlElementValue } from "./value";

/// Format a primitive CP value into a newly allocated XML text string.
pub fn formatScalar(comptime T: type, alloc: std.mem.Allocator, val: T): ![]u8 {
    if (T == bool) {
        return unsafe { alloc.dupe(u8, if (val) "true" else "false") };
    }
    if (T == []const u8 || T == []u8) {
        return unsafe { alloc.dupe(u8, val) };
    }
    const info = @typeInfo(T);
    switch (info) {
        .int => return std.fmt.allocPrint(alloc, "{d}", .{val}),
        .float => return std.fmt.allocPrint(alloc, "{d}", .{val}),
        .@"enum" => return unsafe { alloc.dupe(u8, @tagName(val)) },
        else => return error.Unsupported,
    }
}

/// XML Serializer built on `EventWriter`, supporting both typed CP structs and dynamic `XmlValue`.
pub struct Serializer {
    writer: EventWriter,

    pub static fn new(): Serializer {
        return Serializer {
            writer: EventWriter.new(),
        };
    }

    pub static fn fromConfig(alloc: std.mem.Allocator, cfg: SerdeXml): !Serializer {
        const ns_copy = try cfg.namespaces.clone(alloc);
        return Serializer {
            writer: EventWriter.fromConfig(cfg.emitter_cfg, ns_copy),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.writer.deinit(alloc);
    }

    /// Serialize a dynamic `XmlValue` under the given `root_name` (or its own element tag if `XmlValue.Element`).
    pub fn serializeValue(*_, alloc: std.mem.Allocator, root_name: []const u8, val: XmlValue): !void {
        switch (val) {
            .Null => {
                try _.writer.emptyElement(alloc, root_name, &.{});
            },
            .Bool => |b| {
                try _.writer.startElement(alloc, root_name);
                try _.writer.characters(alloc, if (b) "true" else "false");
                try _.writer.endElement(alloc);
            },
            .Int => |n| {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{n});
                defer { unsafe { alloc.free(s); } }
                try _.writer.startElement(alloc, root_name);
                try _.writer.characters(alloc, s);
                try _.writer.endElement(alloc);
            },
            .Float => |f| {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{f});
                defer { unsafe { alloc.free(s); } }
                try _.writer.startElement(alloc, root_name);
                try _.writer.characters(alloc, s);
                try _.writer.endElement(alloc);
            },
            .Str => |s| {
                try _.writer.startElement(alloc, root_name);
                try _.writer.characters(alloc, s);
                try _.writer.endElement(alloc);
            },
            .Seq => |list| {
                for (item of list.items) {
                    try _.serializeValue(alloc, root_name, item);
                }
            },
            .Map => |list| {
                // Separate @attr fields from child element fields, validating ordering
                let attrs = ManagedVec<WriteAttribute>.init(alloc);
                let saw_element = false;
                for (f of list.items) {
                    if (f.key.len > 1 && f.key[0] == ATTR_PREFIX) {
                        if (saw_element) {
                            return error.AttributesMustComeBeforeElements;
                        }
                        if (s := f.value.asStr()) {
                            try attrs.push(WriteAttribute.init(f.key[1..], s));
                        } else {
                            return error.Unsupported;
                        }
                    } else if (!std.mem.eql(u8, f.key, TEXT)) {
                        saw_element = true;
                    }
                }
                try _.writer.startElementWithAttributes(alloc, root_name, attrs.items);
                for (f of list.items) {
                    if (f.key.len > 1 && f.key[0] == ATTR_PREFIX) {
                        continue;
                    }
                    if (std.mem.eql(u8, f.key, TEXT)) {
                        if (s := f.value.asStr()) {
                            try _.writer.characters(alloc, s);
                        }
                    } else {
                        try _.serializeValue(alloc, f.key, f.value);
                    }
                }
                try _.writer.endElement(alloc);
            },
            .Element => |elem| {
                try _.serializeElementValue(alloc, &elem);
            },
        }
    }

    fn serializeElementValue(*_, alloc: std.mem.Allocator, elem: *const XmlElementValue): !void {
        let attrs = ManagedVec<WriteAttribute>.init(alloc);
        for (a of elem.attributes.items) {
            try attrs.push(WriteAttribute.init(a.name, a.value));
        }
        try _.writer.startElementWithAttributes(alloc, elem.name, attrs.items);
        if (t := elem.text) {
            try _.writer.characters(alloc, t);
        }
        for (f of elem.fields.items) {
            try _.serializeValue(alloc, f.key, f.value);
        }
        try _.writer.endElement(alloc);
    }

    /// Serialize any strongly-typed CP value `T` under element `tag_name`.
    pub fn serialize(*_, comptime T: type, alloc: std.mem.Allocator, tag_name: []const u8, val: T): !void {
        if (T == XmlValue) {
            return _.serializeValue(alloc, tag_name, val);
        }
        const info = @typeInfo(T);
        switch (info) {
            .bool, .int, .float, .@"enum" => {
                const s = try formatScalar(T, alloc, val);
                defer { unsafe { alloc.free(s); } }
                try _.writer.startElement(alloc, tag_name);
                try _.writer.characters(alloc, s);
                try _.writer.endElement(alloc);
            },
            .pointer => |ptr| {
                if (ptr.size == .slice && ptr.child == u8) {
                    try _.writer.startElement(alloc, tag_name);
                    try _.writer.characters(alloc, val);
                    try _.writer.endElement(alloc);
                } else if (ptr.size == .slice) {
                    for (item of val) {
                        try _.serialize(ptr.child, alloc, tag_name, item);
                    }
                } else {
                    return error.Unsupported;
                }
            },
            .optional => |opt| {
                if (inner := val) {
                    try _.serialize(opt.child, alloc, tag_name, inner);
                }
            },
            .@"struct" => {
                try _.serializeStruct(T, alloc, tag_name, val);
            },
            else => return error.Unsupported,
        }
    }

    fn serializeStruct(*_, comptime T: type, alloc: std.mem.Allocator, tag_name: []const u8, val: T): !void {
        const st = @typeInfo(T).@"struct";
        try _.writer.startElement(alloc, tag_name);
        inline for (fi of 0..st.field_names.len) {
            const fname = st.field_names[fi];
            const FType = st.field_types[fi];
            const field_val = @field(val, fname);
            if (std.mem.eql(u8, fname, TEXT) || std.mem.eql(u8, fname, CONTENT)) {
                try _.serializeInlineText(FType, alloc, field_val);
            } else {
                try _.serialize(FType, alloc, fname, field_val);
            }
        }
        try _.writer.endElement(alloc);
    }

    fn serializeInlineText(*_, comptime F: type, alloc: std.mem.Allocator, val: F): !void {
        const info = @typeInfo(F);
        switch (info) {
            .optional => |opt| {
                if (inner := val) {
                    const s = try formatScalar(opt.child, alloc, inner);
                    defer { unsafe { alloc.free(s); } }
                    try _.writer.characters(alloc, s);
                }
            },
            else => {
                const s = try formatScalar(F, alloc, val);
                defer { unsafe { alloc.free(s); } }
                try _.writer.characters(alloc, s);
            },
        }
    }

    /// Borrow the serialized XML bytes.
    pub fn asSlice(): []const u8 {
        return _.writer.asSlice();
    }

    /// Transfer ownership of the serialized XML bytes to the caller.
    pub fn intoString(*_, alloc: std.mem.Allocator): ![]u8 {
        return _.writer.intoOwnedSlice(alloc);
    }
}

/// Serialize a typed CP value `T` into an XML string under `root_name` using default config.
pub fn to_string(comptime T: type, alloc: std.mem.Allocator, root_name: []const u8, val: T): ![]u8 {
    let ser = Serializer.new();
    defer ser.deinit(alloc);
    try ser.serialize(T, alloc, root_name, val);
    return ser.intoString(alloc);
}

/// CamelCase alias for `to_string`.
pub fn toString(comptime T: type, alloc: std.mem.Allocator, root_name: []const u8, val: T): ![]u8 {
    return to_string(T, alloc, root_name, val);
}

/// Serialize a typed CP value `T` into an XML string with explicit `SerdeXml` config.
pub fn to_string_with_config(
    comptime T: type,
    alloc: std.mem.Allocator,
    cfg: SerdeXml,
    root_name: []const u8,
    val: T,
): ![]u8 {
    let ser = try Serializer.fromConfig(alloc, cfg);
    defer ser.deinit(alloc);
    try ser.serialize(T, alloc, root_name, val);
    return ser.intoString(alloc);
}

/// Serialize a dynamic `XmlValue` into an XML string.
pub fn to_string_value(alloc: std.mem.Allocator, root_name: []const u8, val: XmlValue): ![]u8 {
    let ser = Serializer.new();
    defer ser.deinit(alloc);
    try ser.serializeValue(alloc, root_name, val);
    return ser.intoString(alloc);
}

/// CamelCase alias for `to_string_value`.
pub fn toStringValue(alloc: std.mem.Allocator, root_name: []const u8, val: XmlValue): ![]u8 {
    return to_string_value(alloc, root_name, val);
}

/// Serialize a dynamic `XmlValue` into an XML string with explicit `SerdeXml` config.
pub fn to_string_value_with_config(
    alloc: std.mem.Allocator,
    cfg: SerdeXml,
    root_name: []const u8,
    val: XmlValue,
): ![]u8 {
    let ser = try Serializer.fromConfig(alloc, cfg);
    defer ser.deinit(alloc);
    try ser.serializeValue(alloc, root_name, val);
    return ser.intoString(alloc);
}
