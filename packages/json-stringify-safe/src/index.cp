// Source: npm/json-stringify-safe@5.0.1 (https://github.com/isaacs/json-stringify-safe, ISC) | Upstream LOC: 27 -> CP LOC: 522 (1933.3%)
//
// Circular-reference safe JSON serializer modeled 1:1 after npm `json-stringify-safe@5.0.1`.
// Mirrors both `stringify(obj, replacer, spaces, cycleReplacer)` and `getSerialize(replacer, cycleReplacer)`:
// - Tracks the active ancestor stack (`stack`) and path segment keys (`keys`).
// - Replaces root cycles with `"[Circular ~]"` and nested cycles with `"[Circular ~.a.b.0]"`.
// - Correctly distinguishes true ancestor cycles from shared non-circular DAG references.
// - Supports custom `cycle_replacer`, custom `replacer` (invoked after cycle replacement, matching upstream),
//   and configurable indentation (`spaces` or `indent_str`).

const std = @import("std");

/// Value discriminant for dynamic JSON object graphs that may contain pointer cycles.
pub enum JsonKind {
    Null,
    Bool,
    Int,
    Float,
    String,
    Array,
    Object,
    Undefined,
}

/// Key-value field entry in a `JsonNode` object.
pub struct JsonField {
    pub key: []const u8,
    pub value: *JsonNode,
}

/// Dynamic JSON value node supporting pointer identity for real circular object/array graphs.
pub struct JsonNode {
    pub kind: JsonKind,
    pub bool_val: bool = false,
    pub int_val: i64 = 0,
    pub float_val: f64 = 0.0,
    pub str_val: []const u8 = "",
    pub arr_items: std.ArrayList(*JsonNode) = .empty,
    pub obj_fields: std.ArrayList(JsonField) = .empty,

    /// Allocates a `null` node.
    pub static fn createNull(alloc: std.mem.Allocator): (*JsonNode)! {
        let node = try alloc.create(JsonNode);
        node.* = JsonNode{ .kind = JsonKind.Null };
        return node;
    }

    /// Allocates a boolean node.
    pub static fn createBool(alloc: std.mem.Allocator, v: bool): (*JsonNode)! {
        let node = try alloc.create(JsonNode);
        node.* = JsonNode{ .kind = JsonKind.Bool, .bool_val = v };
        return node;
    }

    /// Allocates an integer number node.
    pub static fn createInt(alloc: std.mem.Allocator, v: i64): (*JsonNode)! {
        let node = try alloc.create(JsonNode);
        node.* = JsonNode{ .kind = JsonKind.Int, .int_val = v };
        return node;
    }

    /// Allocates a floating-point number node.
    pub static fn createFloat(alloc: std.mem.Allocator, v: f64): (*JsonNode)! {
        let node = try alloc.create(JsonNode);
        node.* = JsonNode{ .kind = JsonKind.Float, .float_val = v };
        return node;
    }

    /// Allocates a string node (borrows `s`).
    pub static fn createString(alloc: std.mem.Allocator, s: []const u8): (*JsonNode)! {
        let node = try alloc.create(JsonNode);
        node.* = JsonNode{ .kind = JsonKind.String, .str_val = s };
        return node;
    }

    /// Allocates an empty array node.
    pub static fn createArray(alloc: std.mem.Allocator): (*JsonNode)! {
        let node = try alloc.create(JsonNode);
        node.* = JsonNode{ .kind = JsonKind.Array };
        return node;
    }

    /// Allocates an empty object node.
    pub static fn createObject(alloc: std.mem.Allocator): (*JsonNode)! {
        let node = try alloc.create(JsonNode);
        node.* = JsonNode{ .kind = JsonKind.Object };
        return node;
    }

    /// Allocates an `undefined` node (omitted in objects, serialized as `null` in arrays).
    pub static fn createUndefined(alloc: std.mem.Allocator): (*JsonNode)! {
        let node = try alloc.create(JsonNode);
        node.* = JsonNode{ .kind = JsonKind.Undefined };
        return node;
    }

    /// Appends `child` to an array node.
    pub fn push(*_, alloc: std.mem.Allocator, child: *JsonNode): void! {
        try _.arr_items.append(alloc, child);
    }

    /// Sets or updates `key` on an object node.
    pub fn set(*_, alloc: std.mem.Allocator, key: []const u8, child: *JsonNode): void! {
        for (i of 0.._.obj_fields.items.len) {
            if (std.mem.eql(u8, _.obj_fields.items[i].key, key)) {
                _.obj_fields.items[i].value = child;
                return;
            }
        }
        try _.obj_fields.append(alloc, JsonField{ .key = key, .value = child });
    }

    /// Releases this node's own list buffers and destroys this node (shallow; safe for cyclic graphs).
    pub fn destroyShallow(*_, alloc: std.mem.Allocator) {
        _.arr_items.deinit(alloc);
        _.obj_fields.deinit(alloc);
        alloc.destroy(_);
    }
}

/// Result returned by a custom `cycle_replacer` or `replacer` callback.
pub enum ReplacementKind {
    /// Keep the original value unchanged.
    Keep,
    /// Omit the property (or serialize as `null` inside an array).
    Omit,
    /// Replace with an owned string value (will be JSON-quoted and escaped).
    OwnedString,
    /// Replace with an owned raw JSON literal (e.g. `"1"`, `"null"`, `"true"`).
    OwnedRawJson,
}

/// Output of a `cycle_replacer` or `replacer` callback.
pub struct Replacement {
    pub kind: ReplacementKind = ReplacementKind.Keep,
    pub text: []u8 = &.{},

    pub static fn keep(): Replacement {
        return Replacement{ .kind = ReplacementKind.Keep };
    }

    pub static fn omit(): Replacement {
        return Replacement{ .kind = ReplacementKind.Omit };
    }

    pub static fn ownedString(s: []u8): Replacement {
        return Replacement{ .kind = ReplacementKind.OwnedString, .text = s };
    }

    pub static fn ownedRawJson(raw: []u8): Replacement {
        return Replacement{ .kind = ReplacementKind.OwnedRawJson, .text = raw };
    }
}

/// Custom circular-reference handler signature (mirrors upstream `cycleReplacer(key, value)`).
pub type CycleReplacerFn = *const fn(
    alloc: std.mem.Allocator,
    parent: *const JsonNode,
    key: []const u8,
    value: *const JsonNode,
    stack: []const *const JsonNode,
    keys: []const []const u8,
) std.mem.Allocator.Error!Replacement;

/// Custom value replacer signature (mirrors upstream `replacer(key, value)`).
/// When a cycle was already replaced by `cycle_replacer`, `cycle_str` holds the replacement string.
pub type ReplacerFn = *const fn(
    alloc: std.mem.Allocator,
    parent: (*const JsonNode)?,
    key: []const u8,
    value: *const JsonNode,
    cycle_str: ([]const u8)?,
) std.mem.Allocator.Error!Replacement;

/// Options controlling `stringify` formatting and replacement hooks.
pub struct StringifyOptions {
    /// Number of spaces for pretty-printing indentation (0 = compact, clamped to max 10 like JS).
    pub spaces: usize = 0,
    /// Optional explicit indentation string (takes precedence over `spaces` when non-null).
    pub indent_str: ([]const u8)? = null,
    /// Optional value replacer invoked after circular reference resolution.
    pub replacer: ReplacerFn? = null,
    /// Optional circular reference replacer (defaults to `"[Circular ~]"` / `"[Circular ~.path]"`).
    pub cycle_replacer: CycleReplacerFn? = null,
}

/// Stateful serializer mirroring upstream `exports.getSerialize = serializer(replacer, cycleReplacer)`.
pub struct Serializer {
    pub stack: std.ArrayList(*const JsonNode) = .empty,
    pub keys: std.ArrayList([]const u8) = .empty,
    pub owned_keys: std.ArrayList([]u8) = .empty,
    pub replacer: ReplacerFn? = null,
    pub cycle_replacer: CycleReplacerFn? = null,

    /// Creates a new `Serializer` matching `getSerialize(replacer, cycleReplacer)`.
    pub static fn init(replacer: ReplacerFn?, cycle_replacer: CycleReplacerFn?): Serializer {
        return Serializer{
            .replacer = replacer,
            .cycle_replacer = cycle_replacer,
        };
    }

    /// Releases internal stack and key buffers.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (k of _.owned_keys.items) {
            alloc.free(k);
        }
        _.owned_keys.deinit(alloc);
        _.stack.deinit(alloc);
        _.keys.deinit(alloc);
    }

    fn indexOfNode(target: *const JsonNode): usize? {
        for (i of 0.._.stack.items.len) {
            if (_.stack.items[i] == target) return i;
        }
        return null;
    }

    /// Default cycle replacer matching upstream `stringify.js` lines 11-14:
    /// - `stack[0] === value` -> `"[Circular ~]"`
    /// - otherwise -> `"[Circular ~." + keys.slice(0, stack.indexOf(value)).join(".") + "]"`
    pub fn formatDefaultCycle(
        alloc: std.mem.Allocator,
        value: *const JsonNode,
    ): ([]u8)! {
        if (_.stack.items.len > 0 and _.stack.items[0] == value) {
            return alloc.dupe(u8, "[Circular ~]");
        }
        const idx = _.indexOfNode(value) ?? 0;
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);

        try buf.appendSlice(alloc, "[Circular ~");
        const limit = if (idx < _.keys.items.len) idx else _.keys.items.len;
        for (i of 0..limit) {
            try buf.append(alloc, '.');
            try buf.appendSlice(alloc, _.keys.items[i]);
        }
        try buf.append(alloc, ']');
        return buf.toOwnedSlice(alloc);
    }

    /// Step function mirroring upstream `serializer` returned closure `(key, value)` with `this = parent`.
    pub fn step(
        *_,
        alloc: std.mem.Allocator,
        parent: (*const JsonNode)?,
        key: []const u8,
        value: *const JsonNode,
    ): Replacement! {
        let cycle_rep = Replacement.keep();
        let cycle_str: ([]const u8)? = null;

        if (_.stack.items.len > 0) {
            if (p := parent) {
                if (this_pos := _.indexOfNode(p)) {
                    _.stack.items.len = this_pos + 1;
                    _.keys.items.len = this_pos;
                    try _.keys.append(alloc, key);
                } else {
                    try _.stack.append(alloc, p);
                    try _.keys.append(alloc, key);
                }
                if (_.indexOfNode(value) != null) {
                    if (cr := _.cycle_replacer) {
                        cycle_rep = try cr(alloc, p, key, value, _.stack.items, _.keys.items);
                    } else {
                        const s = try _.formatDefaultCycle(alloc, value);
                        cycle_rep = Replacement.ownedString(s);
                    }
                    if (cycle_rep.kind == ReplacementKind.OwnedString) {
                        cycle_str = cycle_rep.text;
                    }
                }
            }
        } else {
            try _.stack.append(alloc, value);
        }

        if (rep_fn := _.replacer) {
            const final_rep = try rep_fn(alloc, parent, key, value, cycle_str);
            if (final_rep.kind != ReplacementKind.Keep) {
                if (cycle_rep.text.len > 0) {
                    alloc.free(cycle_rep.text);
                }
                return final_rep;
            }
        }
        return cycle_rep;
    }
}

/// Alias matching upstream `exports.getSerialize = serializer`.
pub fn getSerialize(replacer: ReplacerFn?, cycle_replacer: CycleReplacerFn?): Serializer {
    return Serializer.init(replacer, cycle_replacer);
}

fn writeJsonString(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): void! {
    try out.append(alloc, '"');
    for (ch of s) {
        if (ch == '"') {
            try out.appendSlice(alloc, "\\\"");
        } else if (ch == '\\') {
            try out.appendSlice(alloc, "\\\\");
        } else if (ch == 0x08) {
            try out.appendSlice(alloc, "\\b");
        } else if (ch == 0x0C) {
            try out.appendSlice(alloc, "\\f");
        } else if (ch == '\n') {
            try out.appendSlice(alloc, "\\n");
        } else if (ch == '\r') {
            try out.appendSlice(alloc, "\\r");
        } else if (ch == '\t') {
            try out.appendSlice(alloc, "\\t");
        } else if (ch < 0x20) {
            const hex = "0123456789abcdef";
            try out.appendSlice(alloc, "\\u00");
            try out.append(alloc, hex[(ch >> 4) & 0x0F]);
            try out.append(alloc, hex[ch & 0x0F]);
        } else {
            try out.append(alloc, ch);
        }
    }
    try out.append(alloc, '"');
}

fn writeIndent(alloc: std.mem.Allocator, out: *std.ArrayList(u8), indent: []const u8, depth: usize): void! {
    if (indent.len == 0) return;
    try out.append(alloc, '\n');
    let d: usize = 0;
    while (d < depth) : (d += 1) {
        try out.appendSlice(alloc, indent);
    }
}

fn serializeNode(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    ser: *Serializer,
    parent: (*const JsonNode)?,
    key: []const u8,
    node: *const JsonNode,
    indent: []const u8,
    depth: usize,
): bool! {
    const rep = try ser.step(alloc, parent, key, node);
    defer {
        if (rep.text.len > 0) alloc.free(rep.text);
    }

    if (rep.kind == ReplacementKind.Omit) {
        return false;
    }
    if (rep.kind == ReplacementKind.OwnedString) {
        try writeJsonString(alloc, out, rep.text);
        return true;
    }
    if (rep.kind == ReplacementKind.OwnedRawJson) {
        try out.appendSlice(alloc, rep.text);
        return true;
    }

    if (node.kind == JsonKind.Undefined) {
        return false;
    }
    if (node.kind == JsonKind.Null) {
        try out.appendSlice(alloc, "null");
        return true;
    }
    if (node.kind == JsonKind.Bool) {
        try out.appendSlice(alloc, if (node.bool_val) "true" else "false");
        return true;
    }
    if (node.kind == JsonKind.Int) {
        const s = try std.fmt.allocPrint(alloc, "{d}", .{node.int_val});
        defer alloc.free(s);
        try out.appendSlice(alloc, s);
        return true;
    }
    if (node.kind == JsonKind.Float) {
        if (std.math.isNan(node.float_val) or std.math.isInf(node.float_val)) {
            try out.appendSlice(alloc, "null");
        } else {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{node.float_val});
            defer alloc.free(s);
            try out.appendSlice(alloc, s);
        }
        return true;
    }
    if (node.kind == JsonKind.String) {
        try writeJsonString(alloc, out, node.str_val);
        return true;
    }
    if (node.kind == JsonKind.Array) {
        if (node.arr_items.items.len == 0) {
            try out.appendSlice(alloc, "[]");
            return true;
        }
        try out.append(alloc, '[');
        for (i of 0..node.arr_items.items.len) {
            if (i > 0) try out.append(alloc, ',');
            try writeIndent(alloc, out, indent, depth + 1);
            const idx_key = try std.fmt.allocPrint(alloc, "{d}", .{i});
            try ser.owned_keys.append(alloc, idx_key);
            const wrote = try serializeNode(
                alloc,
                out,
                ser,
                node,
                idx_key,
                node.arr_items.items[i],
                indent,
                depth + 1,
            );
            if (!wrote) {
                try out.appendSlice(alloc, "null");
            }
        }
        try writeIndent(alloc, out, indent, depth);
        try out.append(alloc, ']');
        return true;
    }
    if (node.kind == JsonKind.Object) {
        let written: usize = 0;
        let tmp: std.ArrayList(u8) = .empty;
        defer tmp.deinit(alloc);

        for (field of node.obj_fields.items) {
            let val_buf: std.ArrayList(u8) = .empty;
            defer val_buf.deinit(alloc);

            const wrote = try serializeNode(
                alloc,
                &val_buf,
                ser,
                node,
                field.key,
                field.value,
                indent,
                depth + 1,
            );
            if (!wrote) continue;

            if (written > 0) try tmp.append(alloc, ',');
            try writeIndent(alloc, &tmp, indent, depth + 1);
            try writeJsonString(alloc, &tmp, field.key);
            try tmp.append(alloc, ':');
            if (indent.len > 0) try tmp.append(alloc, ' ');
            try tmp.appendSlice(alloc, val_buf.items);
            written += 1;
        }

        if (written == 0) {
            try out.appendSlice(alloc, "{}");
            return true;
        }
        try out.append(alloc, '{');
        try out.appendSlice(alloc, tmp.items);
        try writeIndent(alloc, out, indent, depth);
        try out.append(alloc, '}');
        return true;
    }
    return false;
}

/// Serializes `root` to a JSON string, safely handling circular references.
/// Mirrors `stringify(obj, replacer, spaces, cycleReplacer)` from `json-stringify-safe@5.0.1`.
pub fn stringify(
    alloc: std.mem.Allocator,
    root: *const JsonNode,
    opts: StringifyOptions,
): ([]u8)! {
    const space_str: []const u8 = "          ";
    let indent: []const u8 = "";
    if (custom := opts.indent_str) {
        const lim = if (custom.len > 10) 10 else custom.len;
        indent = custom[0..lim];
    } else if (opts.spaces > 0) {
        const lim = if (opts.spaces > 10) 10 else opts.spaces;
        indent = space_str[0..lim];
    }

    let ser = getSerialize(opts.replacer, opts.cycle_replacer);
    defer ser.deinit(alloc);

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    const wrote = try serializeNode(alloc, &out, &ser, null, "", root, indent, 0);
    if (!wrote) {
        out.deinit(alloc);
        return alloc.dupe(u8, "");
    }
    return out.toOwnedSlice(alloc);
}

/// Convenience helper for compact circular-safe JSON serialization (`spaces = 0`).
pub fn stringifyCompact(alloc: std.mem.Allocator, root: *const JsonNode): ([]u8)! {
    return stringify(alloc, root, StringifyOptions{});
}

/// Convenience helper for pretty-printed circular-safe JSON serialization with `spaces` indentation.
pub fn stringifyPretty(alloc: std.mem.Allocator, root: *const JsonNode, spaces: usize): ([]u8)! {
    return stringify(alloc, root, StringifyOptions{ .spaces = spaces });
}

export {
    JsonKind,
    JsonField,
    JsonNode,
    ReplacementKind,
    Replacement,
    CycleReplacerFn,
    ReplacerFn,
    StringifyOptions,
    Serializer,
    getSerialize,
    stringify,
    stringifyCompact,
    stringifyPretty,
};
