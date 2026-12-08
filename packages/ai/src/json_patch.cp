// RFC 6901 JSON Pointer, RFC 6902 JSON Patch, RFC 7396 JSON Merge Patch & Structural JSON Diff
// Used for streaming structured object deltas, UI state reconciliation, and agent checkpointing.

import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, jsonEqual, cloneJson } from "./types.cp";
const std = @import("std");

// ============================================================================
// RFC 6901 JSON Pointer Escape / Unescape / Resolve
// ============================================================================

pub fn escapeJsonPointerToken(allocator: std.mem.Allocator, token: string): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    for (c of token) {
        if (c == '~') {
            try buf.appendSlice(allocator, "~0");
        } else if (c == '/') {
            try buf.appendSlice(allocator, "~1");
        } else {
            try buf.append(allocator, c);
        }
    }
    return try buf.toOwnedSlice(allocator);
}

pub fn unescapeJsonPointerToken(allocator: std.mem.Allocator, token: string): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    let i: usize = 0;
    while (i < token.len) {
        if (token[i] == '~' && i + 1 < token.len) {
            if (token[i + 1] == '1') {
                try buf.append(allocator, '/');
                i += 2;
                continue;
            } else if (token[i + 1] == '0') {
                try buf.append(allocator, '~');
                i += 2;
                continue;
            }
        }
        try buf.append(allocator, token[i]);
        i += 1;
    }
    return try buf.toOwnedSlice(allocator);
}

pub fn splitJsonPointer(allocator: std.mem.Allocator, pointer: string): ![]string {
    if (pointer.len == 0) return try allocator.alloc(string, 0);
    if (pointer[0] != '/') return error.InvalidJsonPointer;

    let parts = std.ArrayListUnmanaged(string).empty;
    errdefer parts.deinit(allocator);

    let start: usize = 1;
    let i: usize = 1;
    while (i <= pointer.len) {
        if (i == pointer.len || pointer[i] == '/') {
            let unesc = try unescapeJsonPointerToken(allocator, pointer[start..i]);
            try parts.append(allocator, unesc);
            start = i + 1;
        }
        i += 1;
    }
    return try parts.toOwnedSlice(allocator);
}

pub fn resolveJsonPointer(allocator: std.mem.Allocator, root: JSONValue, pointer: string): !JSONValue? {
    if (pointer.len == 0) return root;
    let segs = try splitJsonPointer(allocator, pointer);
    defer {
        for (s of segs) allocator.free(s);
        allocator.free(segs);
    }
    let cur = root;
    for (seg of segs) {
        if (cur.kind == .Object) {
            if (nxt := cur.getField(seg)) {
                cur = nxt;
            } else {
                return null;
            }
        } else if (cur.kind == .Array) {
            let idx = std.fmt.parseInt(usize, seg, 10) catch return null;
            if (nxt := cur.getIndex(idx)) {
                cur = nxt;
            } else {
                return null;
            }
        } else {
            return null;
        }
    }
    return cur;
}

// ============================================================================
// RFC 6902 JSON Patch (add, remove, replace, move, copy, test)
// ============================================================================

pub enum JsonPatchOpKind {
    Add,
    Remove,
    Replace,
    Move,
    Copy,
    Test,
}

pub fn patchOpName(op: JsonPatchOpKind): string {
    switch (op) {
        .Add => return "add",
        .Remove => return "remove",
        .Replace => return "replace",
        .Move => return "move",
        .Copy => return "copy",
        .Test => return "test",
    }
}

pub struct JsonPatchOp {
    op: JsonPatchOpKind,
    path: string,
    from: string = "",
    value: JSONValue = JSONValue.nil(),
}

pub fn applyJsonPatch(
    allocator: std.mem.Allocator,
    doc: JSONValue,
    ops: []const JsonPatchOp
): !JSONValue {
    let cur = try cloneJson(allocator, doc);
    for (op of ops) {
        cur = try applySinglePatchOp(allocator, cur, op);
    }
    return cur;
}

fn applySinglePatchOp(allocator: std.mem.Allocator, doc: JSONValue, op: JsonPatchOp): !JSONValue {
    switch (op.op) {
        .Test => {
            let found = try resolveJsonPointer(allocator, doc, op.path);
            if (v := found) {
                if (!jsonEqual(v, op.value)) return error.JsonPatchTestFailed;
                return doc;
            }
            return error.JsonPatchTestFailed;
        },
        .Add => {
            if (op.path.len == 0) return try cloneJson(allocator, op.value);
            let segs = try splitJsonPointer(allocator, op.path);
            defer {
                for (s of segs) allocator.free(s);
                allocator.free(segs);
            }
            return try setAtSegments(allocator, doc, segs, op.value, true);
        },
        .Replace => {
            if (op.path.len == 0) return try cloneJson(allocator, op.value);
            let segs = try splitJsonPointer(allocator, op.path);
            defer {
                for (s of segs) allocator.free(s);
                allocator.free(segs);
            }
            return try setAtSegments(allocator, doc, segs, op.value, false);
        },
        .Remove => {
            if (op.path.len == 0) return JSONValue.nil();
            let segs = try splitJsonPointer(allocator, op.path);
            defer {
                for (s of segs) allocator.free(s);
                allocator.free(segs);
            }
            return try removeAtSegments(allocator, doc, segs);
        },
        .Copy => {
            let src = (try resolveJsonPointer(allocator, doc, op.from)) orelse return error.JsonPatchFromNotFound;
            let copied = try cloneJson(allocator, src);
            return try applySinglePatchOp(allocator, doc, JsonPatchOp{ op: .Add, path: op.path, value: copied });
        },
        .Move => {
            let src = (try resolveJsonPointer(allocator, doc, op.from)) orelse return error.JsonPatchFromNotFound;
            let copied = try cloneJson(allocator, src);
            let removed = try applySinglePatchOp(allocator, doc, JsonPatchOp{ op: .Remove, path: op.from });
            return try applySinglePatchOp(allocator, removed, JsonPatchOp{ op: .Add, path: op.path, value: copied });
        },
    }
}

fn setAtSegments(
    allocator: std.mem.Allocator,
    node: JSONValue,
    segs: []const string,
    val: JSONValue,
    allow_insert: bool
): !JSONValue {
    if (segs.len == 0) return try cloneJson(allocator, val);
    let head = segs[0];
    let tail = segs[1..];

    if (node.kind == .Object) {
        let out = std.ArrayListUnmanaged(JSONEntry).empty;
        errdefer out.deinit(allocator);
        let found: bool = false;
        for (e of node.obj_val) {
            if (strEq(e.key, head)) {
                found = true;
                let updated = try setAtSegments(allocator, e.value, tail, val, allow_insert);
                try out.append(allocator, JSONEntry{ key: e.key, value: updated });
            } else {
                try out.append(allocator, e);
            }
        }
        if (!found) {
            if (!allow_insert || tail.len > 0) return error.JsonPatchPathNotFound;
            try out.append(allocator, JSONEntry{
                key: try allocator.dupe(u8, head),
                value: try cloneJson(allocator, val),
            });
        }
        return JSONValue.fromObject(try out.toOwnedSlice(allocator));
    }

    if (node.kind == .Array) {
        let out = std.ArrayListUnmanaged(JSONValue).empty;
        errdefer out.deinit(allocator);
        if (strEq(head, "-") && tail.len == 0 && allow_insert) {
            for (el of node.arr_val) try out.append(allocator, el);
            try out.append(allocator, try cloneJson(allocator, val));
            return JSONValue.fromArray(try out.toOwnedSlice(allocator));
        }
        let idx = std.fmt.parseInt(usize, head, 10) catch return error.InvalidArrayIndex;
        if (tail.len == 0 && allow_insert && idx <= node.arr_val.len) {
            let i: usize = 0;
            while (i < idx) {
                try out.append(allocator, node.arr_val[i]);
                i += 1;
            }
            try out.append(allocator, try cloneJson(allocator, val));
            while (i < node.arr_val.len) {
                try out.append(allocator, node.arr_val[i]);
                i += 1;
            }
            return JSONValue.fromArray(try out.toOwnedSlice(allocator));
        }
        if (idx >= node.arr_val.len) return error.JsonPatchIndexOutOfBounds;
        let i: usize = 0;
        while (i < node.arr_val.len) {
            if (i == idx) {
                try out.append(allocator, try setAtSegments(allocator, node.arr_val[i], tail, val, allow_insert));
            } else {
                try out.append(allocator, node.arr_val[i]);
            }
            i += 1;
        }
        return JSONValue.fromArray(try out.toOwnedSlice(allocator));
    }

    return error.JsonPatchInvalidContainer;
}

fn removeAtSegments(allocator: std.mem.Allocator, node: JSONValue, segs: []const string): !JSONValue {
    if (segs.len == 0) return JSONValue.nil();
    let head = segs[0];
    let tail = segs[1..];

    if (node.kind == .Object) {
        let out = std.ArrayListUnmanaged(JSONEntry).empty;
        errdefer out.deinit(allocator);
        let found: bool = false;
        for (e of node.obj_val) {
            if (strEq(e.key, head)) {
                found = true;
                if (tail.len > 0) {
                    let updated = try removeAtSegments(allocator, e.value, tail);
                    try out.append(allocator, JSONEntry{ key: e.key, value: updated });
                }
            } else {
                try out.append(allocator, e);
            }
        }
        if (!found) return error.JsonPatchPathNotFound;
        return JSONValue.fromObject(try out.toOwnedSlice(allocator));
    }

    if (node.kind == .Array) {
        let idx = std.fmt.parseInt(usize, head, 10) catch return error.InvalidArrayIndex;
        if (idx >= node.arr_val.len) return error.JsonPatchIndexOutOfBounds;
        let out = std.ArrayListUnmanaged(JSONValue).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < node.arr_val.len) {
            if (i == idx) {
                if (tail.len > 0) {
                    try out.append(allocator, try removeAtSegments(allocator, node.arr_val[i], tail));
                }
            } else {
                try out.append(allocator, node.arr_val[i]);
            }
            i += 1;
        }
        return JSONValue.fromArray(try out.toOwnedSlice(allocator));
    }

    return error.JsonPatchInvalidContainer;
}

// ============================================================================
// Structural JSON Diff -> []JsonPatchOp & RFC 7396 Merge Patch
// ============================================================================

pub fn diffJson(allocator: std.mem.Allocator, before: JSONValue, after: JSONValue): ![]JsonPatchOp {
    let ops = std.ArrayListUnmanaged(JsonPatchOp).empty;
    errdefer ops.deinit(allocator);
    try diffNode(allocator, before, after, "", &ops);
    return try ops.toOwnedSlice(allocator);
}

fn diffNode(
    allocator: std.mem.Allocator,
    before: JSONValue,
    after: JSONValue,
    path: string,
    ops: *std.ArrayListUnmanaged(JsonPatchOp)
)! {
    if (jsonEqual(before, after)) return;

    if (before.kind == .Object && after.kind == .Object) {
        for (eb of before.obj_val) {
            let esc = try escapeJsonPointerToken(allocator, eb.key);
            let child_path = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ path, esc });
            if (va := after.getField(eb.key)) {
                try diffNode(allocator, eb.value, va, child_path, ops);
            } else {
                try ops.append(allocator, JsonPatchOp{ op: .Remove, path: child_path });
            }
        }
        for (ea of after.obj_val) {
            if (!before.hasField(ea.key)) {
                let esc = try escapeJsonPointerToken(allocator, ea.key);
                let child_path = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ path, esc });
                try ops.append(allocator, JsonPatchOp{ op: .Add, path: child_path, value: ea.value });
            }
        }
        return;
    }

    try ops.append(allocator, JsonPatchOp{ op: .Replace, path: path, value: after });
}

pub fn applyJsonMergePatch(allocator: std.mem.Allocator, target: JSONValue, patch: JSONValue): !JSONValue {
    if (patch.kind != .Object) return try cloneJson(allocator, patch);
    let base_entries: []const JSONEntry = if (target.kind == .Object) target.obj_val else [];
    let out = std.ArrayListUnmanaged(JSONEntry).empty;
    errdefer out.deinit(allocator);

    for (eb of base_entries) {
        if (vp := patch.getField(eb.key)) {
            if (!vp.isNull()) {
                let merged = try applyJsonMergePatch(allocator, eb.value, vp);
                try out.append(allocator, JSONEntry{ key: eb.key, value: merged });
            }
        } else {
            try out.append(allocator, eb);
        }
    }
    for (ep of patch.obj_val) {
        let existed = (target.kind == .Object && target.hasField(ep.key));
        if (!existed && !ep.value.isNull()) {
            let val = try applyJsonMergePatch(allocator, JSONValue.fromObject([]), ep.value);
            try out.append(allocator, JSONEntry{ key: ep.key, value: val });
        }
    }
    return JSONValue.fromObject(try out.toOwnedSlice(allocator));
}
