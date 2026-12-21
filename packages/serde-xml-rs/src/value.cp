// Dynamic structured XML value tree (`XmlValue`, `XmlField`, `XmlElementValue`)
const std = @import("std");

/// Key-value pair for XML attributes on an `XmlElementValue`.
pub struct XmlAttrPair {
    name: []u8,
    value: []u8,

    pub static fn init(alloc: std.mem.Allocator, k: []const u8, v: []const u8): !XmlAttrPair {
        const dk = try unsafe { alloc.dupe(u8, k) };
        errdefer { unsafe { alloc.free(dk); } }
        const dv = try unsafe { alloc.dupe(u8, v) };
        return XmlAttrPair { name: dk, value: dv };
    }

    pub fn clone(alloc: std.mem.Allocator): !XmlAttrPair {
        return XmlAttrPair.init(alloc, _.name, _.value);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.value); }
    }
}

/// Key-value field entry in an `XmlValue.Map`.
pub struct XmlField {
    key: []u8,
    value: XmlValue,

    pub static fn init(alloc: std.mem.Allocator, k: []const u8, val: XmlValue): !XmlField {
        const dk = try unsafe { alloc.dupe(u8, k) };
        return XmlField { key: dk, value: val };
    }

    pub fn clone(alloc: std.mem.Allocator): !XmlField {
        const dk = try unsafe { alloc.dupe(u8, _.key) };
        errdefer { unsafe { alloc.free(dk); } }
        const dv = try _.value.clone(alloc);
        return XmlField { key: dk, value: dv };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        _.value.deinit(alloc);
    }
}

/// Structured representation of an XML element with tag name, attributes, text, and child fields.
pub struct XmlElementValue {
    name: []u8,
    attributes: std.ArrayList(XmlAttrPair) = .empty,
    fields: std.ArrayList(XmlField) = .empty,
    text: ([]u8)? = null,

    pub static fn init(alloc: std.mem.Allocator, tag_name: []const u8): !XmlElementValue {
        const dn = try unsafe { alloc.dupe(u8, tag_name) };
        return XmlElementValue {
            name: dn,
            attributes: .empty,
            fields: .empty,
            text: null,
        };
    }

    pub fn addAttr(*_, alloc: std.mem.Allocator, k: []const u8, v: []const u8): !void {
        const pair = try XmlAttrPair.init(alloc, k, v);
        errdefer {
            let p = pair;
            p.deinit(alloc);
        }
        try _.attributes.append(alloc, pair);
    }

    pub fn setText(*_, alloc: std.mem.Allocator, content: []const u8): !void {
        const dup = try unsafe { alloc.dupe(u8, content) };
        if (old := _.text) {
            unsafe { alloc.free(old); }
        }
        _.text = dup;
    }

    pub fn addField(*_, alloc: std.mem.Allocator, k: []const u8, val: XmlValue): !void {
        const field = try XmlField.init(alloc, k, val);
        try _.fields.append(alloc, field);
    }

    pub fn getAttr(k: []const u8): ([]const u8)? {
        for (a of _.attributes.items) {
            if (std.mem.eql(u8, a.name, k)) {
                return a.value;
            }
        }
        return null;
    }

    pub fn getField(k: []const u8): (*const XmlValue)? {
        const items = _.fields.items;
        for (i of 0..items.len) {
            if (std.mem.eql(u8, items[i].key, k)) {
                return &items[i].value;
            }
        }
        return null;
    }

    pub fn getFieldMut(*_, k: []const u8): (*XmlValue)? {
        for (i of 0.._.fields.items.len) {
            if (std.mem.eql(u8, _.fields.items[i].key, k)) {
                return &_.fields.items[i].value;
            }
        }
        return null;
    }

    pub fn clone(alloc: std.mem.Allocator): !XmlElementValue {
        let out = try XmlElementValue.init(alloc, _.name);
        errdefer out.deinit(alloc);
        for (a of _.attributes.items) {
            try out.attributes.append(alloc, try a.clone(alloc));
        }
        for (f of _.fields.items) {
            try out.fields.append(alloc, try f.clone(alloc));
        }
        if (t := _.text) {
            out.text = try unsafe { alloc.dupe(u8, t) };
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        for (i of 0.._.attributes.items.len) {
            _.attributes.items[i].deinit(alloc);
        }
        _.attributes.deinit(alloc);
        for (i of 0.._.fields.items.len) {
            _.fields.items[i].deinit(alloc);
        }
        _.fields.deinit(alloc);
        if (t := _.text) {
            unsafe { alloc.free(t); }
            _.text = null;
        }
    }
}

/// Dynamic structured value representation for schemaless XML serde.
pub const XmlValue = union(enum) {
    Null: void,
    Bool: bool,
    Int: i64,
    Float: f64,
    Str: []u8,
    Seq: std.ArrayList(XmlValue),
    Map: std.ArrayList(XmlField),
    Element: XmlElementValue,

    pub static fn nullVal(): XmlValue {
        return XmlValue { .Null = {} };
    }

    pub static fn boolVal(b: bool): XmlValue {
        return XmlValue { .Bool = b };
    }

    pub static fn intVal(n: i64): XmlValue {
        return XmlValue { .Int = n };
    }

    pub static fn floatVal(f: f64): XmlValue {
        return XmlValue { .Float = f };
    }

    pub static fn strVal(alloc: std.mem.Allocator, s: []const u8): !XmlValue {
        return XmlValue { .Str = try unsafe { alloc.dupe(u8, s) } };
    }

    pub static fn emptySeq(): XmlValue {
        return XmlValue { .Seq = .empty };
    }

    pub static fn emptyMap(): XmlValue {
        return XmlValue { .Map = .empty };
    }

    pub static fn elementVal(elem: XmlElementValue): XmlValue {
        return XmlValue { .Element = elem };
    }

    pub fn isNull(): bool {
        return switch (_) {
            .Null => true,
            else => false,
        };
    }

    pub fn asBool(): bool? {
        return switch (_) {
            .Bool => |b| b,
            else => null,
        };
    }

    pub fn asInt(): i64? {
        return switch (_) {
            .Int => |n| n,
            else => null,
        };
    }

    pub fn asFloat(): f64? {
        return switch (_) {
            .Float => |f| f,
            else => null,
        };
    }

    pub fn asStr(): ([]const u8)? {
        return switch (_) {
            .Str => |s| s,
            else => null,
        };
    }

    pub fn asSeq(): ([]const XmlValue)? {
        return switch (_) {
            .Seq => |list| list.items,
            else => null,
        };
    }

    pub fn asMap(): ([]const XmlField)? {
        return switch (_) {
            .Map => |list| list.items,
            else => null,
        };
    }

    pub fn asElement(): XmlElementValue? {
        return switch (_) {
            .Element => |e| e,
            else => null,
        };
    }

    /// Look up a field by name on a `Map` or `Element` value.
    pub fn get(*_, k: []const u8): (*const XmlValue)? {
        return switch (_.*) {
            .Map => |list| {
                for (i of 0..list.items.len) {
                    if (std.mem.eql(u8, list.items[i].key, k)) {
                        return &list.items[i].value;
                    }
                }
                return null;
            },
            .Element => |*e| e.getField(k),
            else => null,
        };
    }

    /// Deep-clone this `XmlValue`.
    pub fn clone(alloc: std.mem.Allocator): !XmlValue {
        return switch (_) {
            .Null => XmlValue.nullVal(),
            .Bool => |b| XmlValue.boolVal(b),
            .Int => |n| XmlValue.intVal(n),
            .Float => |f| XmlValue.floatVal(f),
            .Str => |s| XmlValue.strVal(alloc, s),
            .Seq => |list| {
                let out: std.ArrayList(XmlValue) = .empty;
                errdefer {
                    for (i of 0..out.items.len) out.items[i].deinit(alloc);
                    out.deinit(alloc);
                }
                for (item of list.items) {
                    try out.append(alloc, try item.clone(alloc));
                }
                return XmlValue { .Seq = out };
            },
            .Map => |list| {
                let out: std.ArrayList(XmlField) = .empty;
                errdefer {
                    for (i of 0..out.items.len) out.items[i].deinit(alloc);
                    out.deinit(alloc);
                }
                for (f of list.items) {
                    try out.append(alloc, try f.clone(alloc));
                }
                return XmlValue { .Map = out };
            },
            .Element => |e| XmlValue { .Element = try e.clone(alloc) },
        };
    }

    /// Recursively free all owned memory in this `XmlValue`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .Null, .Bool, .Int, .Float => {},
            .Str => |s| unsafe { alloc.free(s) },
            .Seq => |*list| {
                for (i of 0..list.items.len) {
                    list.items[i].deinit(alloc);
                }
                list.deinit(alloc);
            },
            .Map => |*list| {
                for (i of 0..list.items.len) {
                    list.items[i].deinit(alloc);
                }
                list.deinit(alloc);
            },
            .Element => |*e| e.deinit(alloc),
        }
    }
}
