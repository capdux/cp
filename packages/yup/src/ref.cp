// Reference (ref), MaybeRef, ReferenceSet, and topological field sorting for yup.
import { strEq, trim } from "cap:ascii";
import { YupValue, getPathValue, splitPath, printValue } from "./value.cp";
import { ValidationError } from "./locale.cp";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

pub const REF_PREFIX_CONTEXT: u8 = '$';
pub const REF_PREFIX_VALUE: u8 = '.';

pub type RefMapFn = fn (YupValue) YupValue;

pub struct RefDescription {
    kind: string = "ref",
    key: string = "",
}

pub struct Reference {
    key: string,
    is_context: bool = false,
    is_value: bool = false,
    is_sibling: bool = true,
    path: string = "",
    map_fn: RefMapFn? = null,

    static fn init(raw_key: string, map_fn: RefMapFn?): Reference {
        let trimmed = trim(raw_key);
        let is_ctx = trimmed.len > 0 && trimmed[0] == REF_PREFIX_CONTEXT;
        let is_val = trimmed.len > 0 && trimmed[0] == REF_PREFIX_VALUE;
        let p = if (is_ctx || is_val) trimmed[1..trimmed.len] else trimmed;
        return Reference{ key: trimmed, is_context: is_ctx, is_value: is_val, is_sibling: !is_ctx && !is_val, path: p, map_fn: map_fn };
    }

    fn getValue(allocator: std.mem.Allocator, value: YupValue, parent: YupValue, context: YupValue): YupValue {
        let base = if (_.is_context) context else if (_.is_value) value else parent;
        let result = if (_.path.len > 0) getPathValue(allocator, base, _.path) else base;
        if (mfn := _.map_fn) result = mfn(result);
        return result;
    }

    fn cast(allocator: std.mem.Allocator, value: YupValue, parent: YupValue, context: YupValue): YupValue {
        return _.getValue(allocator, value, parent, context);
    }

    fn describe(): RefDescription { return RefDescription{ kind: "ref", key: _.key }; }
    fn toString(allocator: std.mem.Allocator): string! { return try std.fmt.allocPrint(allocator, "Ref({s})", .{_.key}); }
    fn equals(other: Reference): bool { return strEq(_.key, other.key); }
}

pub fn createRef(key: string): Reference { return Reference.init(key, null); }
pub fn refWithMap(key: string, map_fn: RefMapFn): Reference { return Reference.init(key, map_fn); }

pub struct MaybeRef {
    is_ref: bool = false,
    literal: YupValue = YupValue.undef(),
    reference: Reference = Reference{ key: "" },

    static fn fromValue(val: YupValue): MaybeRef { return MaybeRef{ is_ref: false, literal: val }; }
    static fn fromRef(r: Reference): MaybeRef { return MaybeRef{ is_ref: true, reference: r }; }

    fn resolve(allocator: std.mem.Allocator, value: YupValue, parent: YupValue, context: YupValue): YupValue {
        return if (_.is_ref) _.reference.getValue(allocator, value, parent, context) else _.literal;
    }

    fn equals(other: MaybeRef): bool {
        if (_.is_ref != other.is_ref) return false;
        return if (_.is_ref) _.reference.equals(other.reference) else _.literal.equals(other.literal);
    }
}

pub fn resolveMaybeRef(allocator: std.mem.Allocator, item: MaybeRef, value: YupValue, parent: YupValue, context: YupValue): YupValue {
    return item.resolve(allocator, value, parent, context);
}

pub struct ReferenceSet {
    items: std.ArrayList(MaybeRef) = std.ArrayList(MaybeRef).empty,

    static fn empty(): ReferenceSet { return ReferenceSet{ items: std.ArrayList(MaybeRef).empty }; }
    fn len(): usize { return _.items.items.len; }

    fn has(item: MaybeRef): bool {
        for (existing of _.items.items) { if (existing.equals(item)) return true; }
        return false;
    }

    fn add(*_, allocator: std.mem.Allocator, item: MaybeRef)! {
        if (!_.has(item)) try _.items.append(allocator, item);
    }

    fn delete(*_, item: MaybeRef) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].equals(item)) { * = _.items.orderedRemove(i); return; }
            i += 1;
        }
    }

    fn clone(allocator: std.mem.Allocator): ReferenceSet! {
        let next = ReferenceSet.empty();
        for (item of _.items.items) try next.items.append(allocator, item);
        return next;
    }

    fn merge(allocator: std.mem.Allocator, new_items: ReferenceSet, remove_items: ReferenceSet): ReferenceSet! {
        let next = try _.clone(allocator);
        for (item of new_items.items.items) try next.add(allocator, item);
        for (item of remove_items.items.items) next.delete(item);
        return next;
    }

    fn resolveAll(allocator: std.mem.Allocator, value: YupValue, parent: YupValue, context: YupValue): ([]YupValue)! {
        let out = try unsafe { allocator.alloc(YupValue, _.items.items.len) };
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) out[i] = _.items.items[i].resolve(allocator, value, parent, context);
        return out;
    }

    fn formatValues(allocator: std.mem.Allocator): string! {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (i > 0) try out.appendSlice(", ");
            let item = _.items.items[i];
            let s = if (item.is_ref) try item.reference.toString(allocator) else try printValue(allocator, item.literal, false);
            try out.appendSlice(s);
        }
        return try out.toOwnedSlice();
    }

    fn describe(allocator: std.mem.Allocator): ([]MaybeRef)! { return try unsafe { allocator.dupe(MaybeRef, _.items.items) }; }
}

pub struct EdgePair { from: string, to: string }
pub struct FieldDeps { key: string, deps: []const string = [] }

fn containsStr(list: []const string, target: string): bool {
    for (s of list) { if (strEq(s, target)) return true; }
    return false;
}

fn isExcludedEdge(excluded: []const EdgePair, a: string, b: string): bool {
    for (e of excluded) {
        if ((strEq(e.from, a) && strEq(e.to, b)) || (strEq(e.from, b) && strEq(e.to, a))) return true;
    }
    return false;
}

pub fn sortFields(allocator: std.mem.Allocator, field_deps: []const FieldDeps, excluded_edges: []const EdgePair): ([]string)! {
    let nodes = ManagedVec<string>.init(allocator);
    let edges = ManagedVec<EdgePair>.init(allocator);
    for (fd of field_deps) {
        if (!containsStr(nodes.items, fd.key)) try nodes.push(fd.key);
        for (dep_path of fd.deps) {
            let parts = splitPath(allocator, dep_path) catch [];
            let dep_node = if (parts.len > 0) parts[0].name else dep_path;
            if (dep_node.len == 0) continue;
            if (!containsStr(nodes.items, dep_node)) try nodes.push(dep_node);
            if (!isExcludedEdge(excluded_edges, fd.key, dep_node)) try edges.push(EdgePair{ from: fd.key, to: dep_node });
        }
    }
    let n = nodes.items.len;
    let state = try unsafe { allocator.alloc(u8, n) };
    let idx: usize = 0;
    while (idx < n) : (idx += 1) state[idx] = 0;
    let sorted = std.ArrayList(string).empty;
    idx = 0;
    while (idx < n) : (idx += 1) {
        if (state[idx] == 0) try topoVisit(allocator, idx, nodes.items, edges.items, state, *sorted);
    }
    return try sorted.toOwnedSlice(allocator);
}

fn findNodeIndex(nodes: []const string, name: string): usize? {
    let i: usize = 0;
    while (i < nodes.len) : (i += 1) { if (strEq(nodes[i], name)) return i; }
    return null;
}

fn topoVisit(allocator: std.mem.Allocator, u: usize, nodes: []const string, edges: []const EdgePair, state: []u8, sorted: *std.ArrayList(string))! {
    state[u] = 1;
    for (e of edges) {
        if (strEq(e.from, nodes[u])) {
            if (v := findNodeIndex(nodes, e.to)) {
                if (state[v] == 0) try topoVisit(allocator, v, nodes, edges, state, sorted);
            }
        }
    }
    state[u] = 2;
    try sorted.append(allocator, nodes[u]);
}

fn findKeyOrderIndex(keys: []const string, err_path: string): usize {
    let i: usize = 0;
    while (i < keys.len) : (i += 1) {
        if (std.mem.indexOf(u8, err_path, keys[i]) != null) return i;
    }
    return keys.len + 1;
}

pub fn sortErrorsByKeyOrder(keys: []const string, errs: []ValidationError) {
    if (errs.len <= 1 || keys.len == 0) return;
    let i: usize = 1;
    while (i < errs.len) : (i += 1) {
        let cur = errs[i];
        let cur_idx = findKeyOrderIndex(keys, cur.path);
        let j = i;
        while (j > 0 && findKeyOrderIndex(keys, errs[j - 1].path) > cur_idx) {
            errs[j] = errs[j - 1];
            j -= 1;
        }
        errs[j] = cur;
    }
}
