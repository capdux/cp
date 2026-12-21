// Source: npm/copy-anything@4.1.5 (https://github.com/mesqueeb/copy-anything, MIT) | Upstream LOC: 126 -> CP LOC: 142 (112.7%)
const std = @import("std");

import { ManagedVec } from "cap:col";

pub const CopyError = error { OutOfMemory };

pub struct ObjectProp {
    pub key: []const u8,
    pub value: *CopyValue,
    pub enumerable: bool = true,
}

pub enum CopyKind {
    null_val,
    bool_val,
    int_val,
    float_val,
    string_val,
    array_val,
    object_val,
    opaque_val,
}

pub struct CopyValue {
    pub kind: CopyKind = CopyKind.null_val,
    pub bool_v: bool = false,
    pub int_v: i64 = 0,
    pub float_v: f64 = 0.0,
    pub str_v: []const u8 = "",
    pub items: std.ArrayListUnmanaged(*CopyValue) = .empty,
    pub props: std.ArrayListUnmanaged(ObjectProp) = .empty,
    pub opaque_ptr: usize = 0,
}

pub struct CopyOptions {
    pub props: ([]const []const u8)? = null,
    pub nonenumerable: bool = false,
}

/// Whether `val` is a plain object (as opposed to primitives, arrays, or opaque non-plain instances).
pub fn isPlainObject(val: *const CopyValue): bool {
    return val.kind == CopyKind.object_val;
}

fn containsKey(keys: []const []const u8, key: []const u8): bool {
    for (k of keys) {
        if (std.mem.eql(u8, k, key)) return true;
    }
    return false;
}

fn cloneRef(
    alloc: std.mem.Allocator,
    val: *CopyValue,
    clones: *std.AutoHashMapUnmanaged(usize, *CopyValue),
    sources: *std.ArrayListUnmanaged(*CopyValue),
    dests: *std.ArrayListUnmanaged(*CopyValue),
): (*CopyValue) ! CopyError {
    if (val.kind == CopyKind.opaque_val) return val;
    if (val.kind != CopyKind.array_val && !isPlainObject(val)) {
        let leaf = try unsafe { alloc.create(CopyValue) };
        leaf.* = val.*;
        if (val.kind == CopyKind.string_val) {
            leaf.str_v = try unsafe { alloc.dupe(u8, val.str_v) };
        }
        return leaf;
    }
    const addr = unsafe { @intFromPtr(val) };
    if (existing := clones.get(addr)) return existing;
    let clone = try unsafe { alloc.create(CopyValue) };
    clone.* = CopyValue { kind: val.kind };
    try clones.put(alloc, addr, clone);
    try sources.append(alloc, val);
    try dests.append(alloc, clone);
    return clone;
}

/// Deeply clone `target` using an explicit heap work-list (safe for deep nesting and circular refs).
pub fn copy(alloc: std.mem.Allocator, target: *CopyValue, options: CopyOptions): (*CopyValue) ! CopyError {
    let clones: std.AutoHashMapUnmanaged(usize, *CopyValue) = .{};
    defer clones.deinit(alloc);
    let sources: std.ArrayListUnmanaged(*CopyValue) = .empty;
    defer sources.deinit(alloc);
    let dests: std.ArrayListUnmanaged(*CopyValue) = .empty;
    defer dests.deinit(alloc);

    const result = try cloneRef(alloc, target, &clones, &sources, &dests);
    while (sources.items.len > 0) {
        const source = sources.pop().?;
        const dest = dests.pop().?;
        if (source.kind == CopyKind.array_val) {
            try dest.items.ensureTotalCapacity(alloc, source.items.items.len);
            for (item of source.items.items) {
                const cloned_item = try cloneRef(alloc, item, &clones, &sources, &dests);
                try dest.items.append(alloc, cloned_item);
            }
            continue;
        }
        for (prop of source.props.items) {
            if (!options.nonenumerable && !prop.enumerable) continue;
            if (std.mem.eql(u8, prop.key, "__proto__")) continue;
            if (only := options.props) {
                if (!containsKey(only, prop.key)) continue;
            }
            const cloned_val = try cloneRef(alloc, prop.value, &clones, &sources, &dests);
            const dup_key = try unsafe { alloc.dupe(u8, prop.key) };
            try dest.props.append(alloc, ObjectProp {
                key: dup_key,
                value: cloned_val,
                enumerable: prop.enumerable,
            });
        }
    }
    return result;
}

/// Free a cloned `CopyValue` graph safely (handles shared and circular references).
pub fn freeCopyValue(alloc: std.mem.Allocator, root: *CopyValue) {
    let visited: std.AutoHashMapUnmanaged(usize, void) = .{};
    defer visited.deinit(alloc);
    let stack = ManagedVec<*CopyValue>.init(alloc);
    stack.push(root) catch return;
    while (stack.items.len > 0) {
        const node = stack.pop().?;
        const addr = unsafe { @intFromPtr(node) };
        if (visited.contains(addr)) continue;
        visited.put(alloc, addr, {}) catch {};
        if (node.kind == CopyKind.opaque_val) continue;
        if (node.kind == CopyKind.string_val && node.str_v.len > 0) unsafe { alloc.free(node.str_v); }
        if (node.kind == CopyKind.array_val) {
            for (it of node.items.items) stack.push(it) catch {};
            node.items.deinit(alloc);
        } else if (node.kind == CopyKind.object_val) {
            for (p of node.props.items) {
                if (p.key.len > 0) unsafe { alloc.free(p.key); }
                stack.push(p.value) catch {};
            }
            node.props.deinit(alloc);
        }
        unsafe { alloc.destroy(node); }
    }
}
