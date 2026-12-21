// YAML AST node definitions and constructors, ported from yaml-ast-parser (Apache-2.0).
const std = @import("std");
import { YAMLException } from "./mark.cp";

pub enum Kind {
    SCALAR,
    MAPPING,
    MAP,
    SEQ,
    ANCHOR_REF,
    INCLUDE_REF,
}

pub class YAMLNode {
    allocator: std.mem.Allocator,
    kind: Kind,
    start_position: i64,
    end_position: i64,
    anchor_id: ([]const u8)?,
    tag: ([]const u8)?,
    parent: (*YAMLNode)?,
    errors: std.ArrayList(YAMLException),

    // SCALAR fields
    value: []u8,
    raw_value: []const u8,
    double_quoted: bool,
    single_quoted: bool,
    plain_scalar: bool,

    // MAPPING fields (key -> value pair)
    key: (*YAMLNode)?,
    map_value: (*YAMLNode)?,

    // MAP fields (list of MAPPING nodes)
    mappings: std.ArrayList(*YAMLNode),

    // SEQ fields (list of item nodes)
    items: std.ArrayList(*YAMLNode),

    // ANCHOR_REF fields
    references_anchor: []const u8,
    ref_value: (*YAMLNode)?,

    pub static fn create(allocator: std.mem.Allocator, kind: Kind): !*YAMLNode {
        let node = try unsafe { allocator.create(YAMLNode) };
        node.* = YAMLNode{
            allocator: allocator,
            kind: kind,
            start_position: -1,
            end_position: -1,
            anchor_id: null,
            tag: null,
            parent: null,
            errors: std.ArrayList(YAMLException).empty,
            value: try unsafe { allocator.alloc(u8, 0) },
            raw_value: "",
            double_quoted: false,
            single_quoted: false,
            plain_scalar: false,
            key: null,
            map_value: null,
            mappings: std.ArrayList(*YAMLNode).empty,
            items: std.ArrayList(*YAMLNode).empty,
            references_anchor: "",
            ref_value: null,
        };
        return node;
    }

    pub fn destroy(*_) {
        const alloc = _.allocator;
        _.errors.deinit(alloc);
        unsafe { alloc.free(_.value); }
        if (k := _.key) {
            k.destroy();
        }
        if (v := _.map_value) {
            v.destroy();
        }
        for (m of _.mappings.items) {
            m.destroy();
        }
        _.mappings.deinit(alloc);
        for (it of _.items.items) {
            it.destroy();
        }
        _.items.deinit(alloc);
        // Note: ref_value is a non-owning reference to an anchored node in the AST
        unsafe { alloc.destroy(_); }
    }

    pub fn setValue(*_, val: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, val) };
        unsafe { _.allocator.free(_.value); }
        _.value = dup;
    }

    pub fn addError(*_, exc: YAMLException): !void {
        try _.errors.append(_.allocator, exc);
    }

    pub fn addMapping(*_, mapping: *YAMLNode): !void {
        mapping.parent = _;
        try _.mappings.append(_.allocator, mapping);
    }

    pub fn addItem(*_, item: *YAMLNode): !void {
        item.parent = _;
        try _.items.append(_.allocator, item);
    }

    pub fn getMapping(key_name: []const u8): (*YAMLNode)? {
        if (_.kind != .MAP) return null;
        for (m of _.mappings.items) {
            if (m.kind == .MAPPING) {
                if (k := m.key) {
                    if (k.kind == .SCALAR && std.mem.eql(u8, k.value, key_name)) {
                        return m;
                    }
                }
            }
        }
        return null;
    }

    pub fn getValueByKey(key_name: []const u8): (*YAMLNode)? {
        if (m := _.getMapping(key_name)) {
            return m.map_value;
        }
        return null;
    }

    pub fn getScalarByKey(key_name: []const u8): ([]const u8)? {
        if (v := _.getValueByKey(key_name)) {
            if (v.kind == .SCALAR) return v.value;
            if (v.kind == .ANCHOR_REF) {
                if (rv := v.ref_value) {
                    if (rv.kind == .SCALAR) return rv.value;
                }
            }
        }
        return null;
    }

    pub fn countErrors(): usize {
        let total: usize = _.errors.items.len;
        if (k := _.key) total += k.countErrors();
        if (v := _.map_value) total += v.countErrors();
        for (m of _.mappings.items) total += m.countErrors();
        for (it of _.items.items) total += it.countErrors();
        return total;
    }

    pub fn collectErrors(allocator: std.mem.Allocator, out: *std.ArrayList(YAMLException)): !void {
        for (e of _.errors.items) try out.append(allocator, e);
        if (k := _.key) try k.collectErrors(allocator, out);
        if (v := _.map_value) try v.collectErrors(allocator, out);
        for (m of _.mappings.items) try m.collectErrors(allocator, out);
        for (it of _.items.items) try it.collectErrors(allocator, out);
    }
    pub fn attachChildren(*_) {
        if (k := _.key) k.parent = _;
        if (v := _.map_value) v.parent = _;
    }
}

pub fn newScalar(allocator: std.mem.Allocator, val: []const u8): !*YAMLNode {
    let n = try YAMLNode.create(allocator, .SCALAR);
    try n.setValue(val);
    n.raw_value = val;
    n.plain_scalar = true;
    return n;
}

pub fn newMapping(allocator: std.mem.Allocator, key_node: *YAMLNode, val_node: (*YAMLNode)?): !*YAMLNode {
    let n = try YAMLNode.create(allocator, .MAPPING);
    n.key = key_node;
    n.map_value = val_node;
    n.attachChildren();
    n.start_position = key_node.start_position;
    n.end_position = if (val_node != null) val_node.?.end_position else (key_node.end_position + 1);
    return n;
}

pub fn newMap(allocator: std.mem.Allocator): !*YAMLNode {
    return YAMLNode.create(allocator, .MAP);
}

pub fn newSeq(allocator: std.mem.Allocator): !*YAMLNode {
    return YAMLNode.create(allocator, .SEQ);
}

pub fn newItems(allocator: std.mem.Allocator): !*YAMLNode {
    return newSeq(allocator);
}

pub fn newAnchorRef(allocator: std.mem.Allocator, anchor_key: []const u8, start: i64, end: i64, target: (*YAMLNode)?): !*YAMLNode {
    let n = try YAMLNode.create(allocator, .ANCHOR_REF);
    n.references_anchor = anchor_key;
    n.ref_value = target;
    n.start_position = start;
    n.end_position = end;
    return n;
}

pub fn newIncludeRef(allocator: std.mem.Allocator, val: []const u8, start: i64, end: i64): !*YAMLNode {
    let n = try YAMLNode.create(allocator, .INCLUDE_REF);
    try n.setValue(val);
    n.raw_value = val;
    n.start_position = start;
    n.end_position = end;
    return n;
}
