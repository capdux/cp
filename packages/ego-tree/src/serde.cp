// Recursive JSON serialization and deserialization for `ego-tree` (`{"value": ..., "children": [...]}`).
const std = @import("std");

import { ManagedVec } from "cap:col";

pub const SerdeError = error {
    DuplicateField,
    MissingField,
    UnknownField,
    InvalidJson,
    OutOfMemory,
};

fn writeJsonString(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    for (ch of s) {
        if (ch == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (ch == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (ch == '\n') {
            try out.appendSlice(allocator, "\\n");
        } else if (ch == '\r') {
            try out.appendSlice(allocator, "\\r");
        } else if (ch == '\t') {
            try out.appendSlice(allocator, "\\t");
        } else if (ch < 0x20) {
            const hex = try std.fmt.allocPrint(allocator, "\\u{x:0>4}", .{ch});
            defer { unsafe { allocator.free(hex); } }
            try out.appendSlice(allocator, hex);
        } else {
            try out.append(allocator, ch);
        }
    }
    try out.append(allocator, '"');
}

fn writeJsonValue(comptime T: type, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: T): !void {
    if (T == []const u8 or T == []u8) {
        try writeJsonString(allocator, out, val);
    } else if (T == bool) {
        try out.appendSlice(allocator, if (val) "true" else "false");
    } else if (@typeInfo(T) == .int or @typeInfo(T) == .float) {
        const s = try std.fmt.allocPrint(allocator, "{d}", .{val});
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(allocator, s);
    } else {
        const s = try std.fmt.allocPrint(allocator, "{any}", .{val});
        defer { unsafe { allocator.free(s); } }
        try writeJsonString(allocator, out, s);
    }
}

fn serializeNodeRef(
    comptime T: type,
    comptime NodeRefT: type,
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    node: NodeRefT,
): !void {
    try out.appendSlice(allocator, "{\"value\":");
    try writeJsonValue(T, allocator, out, node.value());
    try out.appendSlice(allocator, ",\"children\":[");
    let first = true;
    let it = node.children();
    while (child := it.next()) {
        if (!first) {
            try out.append(allocator, ',');
        }
        first = false;
        try serializeNodeRef(T, NodeRefT, allocator, out, child);
    }
    try out.appendSlice(allocator, "]}");
}

/// Serialize a `Tree(T)` to JSON in the exact `ego-tree` serde schema:
/// `{"value": <val>, "children": [<child>, ...]}`.
pub fn serializeTreeJson(
    comptime T: type,
    comptime TreeT: type,
    comptime NodeRefT: type,
    allocator: std.mem.Allocator,
    tree: *const TreeT,
): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try serializeNodeRef(T, NodeRefT, allocator, &out, tree.root());
    return try out.toOwnedSlice(allocator);
}

/// Minimal recursive JSON parser for deserializing `{"value": ..., "children": [...]}` trees.
struct JsonCursor {
    pub src: []const u8;
    pub pos: usize = 0;

    pub fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' or c == '\t' or c == '\n' or c == '\r') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    pub fn peek(): u8? {
        if (_.pos >= _.src.len) {
            return null;
        }
        return _.src[_.pos];
    }

    pub fn expectByte(*_, b: u8): SerdeError!void {
        _.skipWs();
        if (_.pos >= _.src.len or _.src[_.pos] != b) {
            return SerdeError.InvalidJson;
        }
        _.pos += 1;
    }

    pub fn parseStringAlloc(*_, allocator: std.mem.Allocator): SerdeError![]u8 {
        try _.expectByte('"');
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') {
                return try out.toOwnedSlice(allocator);
            }
            if (c == '\\') {
                if (_.pos >= _.src.len) {
                    return SerdeError.InvalidJson;
                }
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"' or esc == '\\' or esc == '/') {
                    try out.append(allocator, esc);
                } else if (esc == 'n') {
                    try out.append(allocator, '\n');
                } else if (esc == 'r') {
                    try out.append(allocator, '\r');
                } else if (esc == 't') {
                    try out.append(allocator, '\t');
                } else {
                    return SerdeError.InvalidJson;
                }
            } else {
                try out.append(allocator, c);
            }
        }
        return SerdeError.InvalidJson;
    }

    pub fn parseInt(*_, comptime T: type): SerdeError!T {
        _.skipWs();
        const start = _.pos;
        if (_.pos < _.src.len and _.src[_.pos] == '-') {
            _.pos += 1;
        }
        while (_.pos < _.src.len and _.src[_.pos] >= '0' and _.src[_.pos] <= '9') {
            _.pos += 1;
        }
        if (_.pos == start) {
            return SerdeError.InvalidJson;
        }
        return std.fmt.parseInt(T, _.src[start.._.pos], 10) catch SerdeError.InvalidJson;
    }

    pub fn parseBool(*_): SerdeError!bool {
        _.skipWs();
        if (_.pos + 4 <= _.src.len and std.mem.eql(u8, _.src[_.pos.._.pos + 4], "true")) {
            _.pos += 4;
            return true;
        }
        if (_.pos + 5 <= _.src.len and std.mem.eql(u8, _.src[_.pos.._.pos + 5], "false")) {
            _.pos += 5;
            return false;
        }
        return SerdeError.InvalidJson;
    }
}

fn parseScalar(comptime T: type, cursor: *JsonCursor): SerdeError!T {
    if (T == bool) {
        return try cursor.parseBool();
    }
    if (@typeInfo(T) == .int) {
        return try cursor.parseInt(T);
    }
    return SerdeError.InvalidJson;
}

fn parseNodeIntoTree(
    comptime T: type,
    comptime TreeT: type,
    comptime NodeIdT: type,
    allocator: std.mem.Allocator,
    cursor: *JsonCursor,
    tree: *TreeT,
    parent_id: NodeIdT?,
): SerdeError!NodeIdT {
    try cursor.expectByte('{');
    let has_value = false;
    let has_children = false;
    let val: T = undefined;
    let my_id: NodeIdT? = null;
    let child_ids = ManagedVec<NodeIdT>.init(allocator);

    cursor.skipWs();
    if (cursor.peek() == '}') {
        cursor.pos += 1;
        return SerdeError.MissingField;
    }

    while (true) {
        const key = try cursor.parseStringAlloc(allocator);
        defer { unsafe { allocator.free(key); } }
        try cursor.expectByte(':');

        if (std.mem.eql(u8, key, "value")) {
            if (has_value) {
                return SerdeError.DuplicateField;
            }
            val = try parseScalar(T, cursor);
            has_value = true;
            if (parent_id == null) {
                let rm = tree.rootMut();
                rm.valuePtr().* = val;
                my_id = tree.root().id();
            } else {
                const nid = (tree.orphan(allocator, val) catch return SerdeError.OutOfMemory).id();
                my_id = nid;
            }
        } else if (std.mem.eql(u8, key, "children")) {
            if (has_children) {
                return SerdeError.DuplicateField;
            }
            has_children = true;
            try cursor.expectByte('[');
            cursor.skipWs();
            if (cursor.peek() == ']') {
                cursor.pos += 1;
            } else {
                while (true) {
                    const cid = try parseNodeIntoTree(T, TreeT, NodeIdT, allocator, cursor, tree, tree.root().id());
                    try child_ids.push(cid);
                    cursor.skipWs();
                    if (cursor.peek() == ',') {
                        cursor.pos += 1;
                    } else if (cursor.peek() == ']') {
                        cursor.pos += 1;
                        break;
                    } else {
                        return SerdeError.InvalidJson;
                    }
                }
            }
        } else {
            return SerdeError.UnknownField;
        }

        cursor.skipWs();
        if (cursor.peek() == ',') {
            cursor.pos += 1;
        } else if (cursor.peek() == '}') {
            cursor.pos += 1;
            break;
        } else {
            return SerdeError.InvalidJson;
        }
    }

    if (!has_value or !has_children) {
        return SerdeError.MissingField;
    }

    const nid = my_id.?;
    let node_mut = tree.getUncheckedMut(nid);
    for (cid of child_ids.items) {
        * = node_mut.appendId(cid);
    }
    return nid;
}

/// Deserialize a `Tree(T)` from JSON (`{"value": ..., "children": [...]}`).
pub fn deserializeTreeJson(
    comptime T: type,
    comptime TreeT: type,
    comptime NodeIdT: type,
    allocator: std.mem.Allocator,
    json_str: []const u8,
): SerdeError!TreeT {
    let cursor = JsonCursor { src: json_str, pos: 0 };
    let tree = TreeT.new(allocator, std.mem.zeroes(T)) catch return SerdeError.OutOfMemory;
    errdefer tree.deinit(allocator);
    * = try parseNodeIntoTree(T, TreeT, NodeIdT, allocator, &cursor, &tree, null);
    cursor.skipWs();
    if (cursor.pos != cursor.src.len) {
        return SerdeError.InvalidJson;
    }
    return tree;
}
