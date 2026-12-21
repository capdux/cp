// Source: npm/jsonpath-plus@11.3.0 (https://github.com/s3u/JSONPath, MIT) | Upstream LOC: 2422 -> CP LOC: 2023 (83.5%)
//
// Full JSONPath-Plus evaluator supporting RFC 9535 + JSONPath-Plus extensions:
// recursive descent (..), wildcards (*), slices ([start:end:step]), unions,
// safe filter expressions ([?(@.price < 10)]), script index expressions ([(@.length-1)]),
// parent selector (^), property-name selector (~), type selectors (@string(), @number(), etc.),
// JSON Pointer conversion (toPointer/fromPointer), and resultType (value/path/pointer/parent/parentProperty/all).
const std = @import("std");

export * from "./safe_script.cp";
export * from "./path_parser.cp";
export * from "./types.cp";

import { SafeScriptError, EvalVal, EvalContext, evalSafeScript, isBlockedProperty, getSafeProperty } from "./safe_script.cp";
import { PathParseError, PathStep, UnionItem, SliceSpec, TypeSelectorKind, parsePathSteps, toPathString as fmtPathString, toPointer as fmtPointer, fromPointer as parsePointer } from "./path_parser.cp";
import { ValueType, toStringTag, isScalar, isInteger, isFiniteNumber, isNonFinite, isJsonReference, classifyValueType, stringifyJsonValue, jsonValuesEqual } from "./types.cp";

pub const JSONPathError = error {
    InvalidPath,
    UnclosedBracket,
    InvalidSlice,
    InvalidJson,
    EvalDisabled,
    BlockedProperty,
    SyntaxError,
    UnexpectedToken,
    UnterminatedString,
    InvalidExpression,
    DivisionByZero,
    OutOfMemory,
};

pub const ResultType = enum {
    value,
    path,
    pointer,
    parent,
    parentProperty,
    all,
};

/// Single matched entry produced by `JSONPath` evaluation.
pub struct MatchEntry {
    pub value: std.json.Value,
    pub path: []const u8,
    pub pointer: []const u8,
    pub parent: (*const std.json.Value)? = null,
    pub parent_property: ([]const u8)? = null,
    pub is_property_name: bool = false,
}

/// Configuration options for `JSONPath` queries (mirrors `jsonpath-plus` options).
pub struct JSONPathOptions {
    pub path: []const u8,
    pub result_type: ResultType = .value,
    pub flatten: bool = false,
    pub wrap: bool = true,
    pub ignore_eval_errors: bool = false,
    pub prevent_eval: bool = false,
    pub sandbox: (*const std.StringHashMapUnmanaged(std.json.Value))? = null,

    pub static fn forPath(path: []const u8): JSONPathOptions {
        return JSONPathOptions { path: path };
    }
}

/// Arena-owned query result from `JSONPath.query()` or `JSONPath.queryString()`.
pub struct JSONPathResult {
    pub matches: []const MatchEntry,
    arena: std.heap.ArenaAllocator,

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn len(): usize {
        return _.matches.len;
    }

    pub fn isEmpty(): bool {
        return _.matches.len == 0;
    }

    pub fn valueAt(idx: usize): std.json.Value {
        return _.matches[idx].value;
    }

    pub fn pathAt(idx: usize): []const u8 {
        return _.matches[idx].path;
    }

    pub fn pointerAt(idx: usize): []const u8 {
        return _.matches[idx].pointer;
    }

    /// Collect all matched values into a newly allocated slice (caller frees).
    pub fn values(alloc: std.mem.Allocator): ![]std.json.Value {
        let out = try unsafe { alloc.alloc(std.json.Value, _.matches.len) };
        for (i of 0.._.matches.len) out[i] = _.matches[i].value;
        return out;
    }

    /// Collect all matched canonical JSONPath strings into a newly allocated slice (caller frees).
    pub fn paths(alloc: std.mem.Allocator): ![][]const u8 {
        let out = try unsafe { alloc.alloc([]const u8, _.matches.len) };
        for (i of 0.._.matches.len) out[i] = _.matches[i].path;
        return out;
    }

    /// Collect all matched RFC 6901 JSON Pointers into a newly allocated slice (caller frees).
    pub fn pointers(alloc: std.mem.Allocator): ![][]const u8 {
        let out = try unsafe { alloc.alloc([]const u8, _.matches.len) };
        for (i of 0.._.matches.len) out[i] = _.matches[i].pointer;
        return out;
    }
}

/// Internal candidate node tracked during evaluation.
const Candidate = struct {
    val: *const std.json.Value,
    path_segs: []const []const u8,
    parent: (*const std.json.Value)? = null,
    parent_prop: ([]const u8)? = null,
    parent_chain: []const *const std.json.Value = &.{},
    is_prop_name: bool = false,
    prop_name_val: ([]const u8)? = null,
};

fn cloneAppendSeg(arena: std.mem.Allocator, base: []const []const u8, seg: []const u8): ![]const []const u8 {
    let out = try arena.alloc([]const u8, base.len + 1);
    for (i of 0..base.len) out[i] = base[i];
    out[base.len] = seg;
    return out;
}

fn cloneAppendParent(arena: std.mem.Allocator, base: []const *const std.json.Value, p: *const std.json.Value): ![]const *const std.json.Value {
    let out = try arena.alloc(*const std.json.Value, base.len + 1);
    for (i of 0..base.len) out[i] = base[i];
    out[base.len] = p;
    return out;
}

fn cloneJsonIntoArena(arena: std.mem.Allocator, jv: std.json.Value): !std.json.Value {
    return switch (jv) {
        .null => .null,
        .bool => |b| .{ .bool = b },
        .integer => |n| .{ .integer = n },
        .float => |f| .{ .float = f },
        .number_string => |s| .{ .number_string = try arena.dupe(u8, s) },
        .string => |s| .{ .string = try arena.dupe(u8, s) },
        .array => |arr| blk: {
            let na = std.json.Array.init(arena);
            for (it of arr.items) try na.append(try cloneJsonIntoArena(arena, it));
            break :blk .{ .array = na };
        },
        .object => |obj| blk: {
            let no: std.json.ObjectMap = .empty;
            let it = obj.iterator();
            while (kv := it.next()) {
                try no.put(arena, try arena.dupe(u8, kv.key_ptr.*), try cloneJsonIntoArena(arena, kv.value_ptr.*));
            }
            break :blk .{ .object = no };
        },
    };
}

/// Core JSONPath-Plus evaluator engine.
const Engine = struct {
    arena: std.mem.Allocator,
    root: *const std.json.Value,
    options: JSONPathOptions,
    results: std.ArrayListUnmanaged(MatchEntry) = .empty,

    fn record(*_, cand: Candidate): !void {
        const path_str = try fmtPathString(_.arena, cand.path_segs);
        const ptr_str = try fmtPointer(_.arena, cand.path_segs);
        if (cand.is_prop_name) {
            const prop = cand.prop_name_val orelse "";
            try _.results.append(_.arena, MatchEntry {
                value: .{ .string = try _.arena.dupe(u8, prop) },
                path: path_str,
                pointer: ptr_str,
                parent: cand.parent,
                parent_property: cand.parent_prop,
                is_property_name: true,
            });
            return;
        }
        if (_.options.flatten and cand.val.* == .array) {
            for (i of 0..cand.val.array.items.len) {
                const idx_s = try std.fmt.allocPrint(_.arena, "{d}", .{ i });
                const sub_segs = try cloneAppendSeg(_.arena, cand.path_segs, idx_s);
                try _.results.append(_.arena, MatchEntry {
                    value: cand.val.array.items[i],
                    path: try fmtPathString(_.arena, sub_segs),
                    pointer: try fmtPointer(_.arena, sub_segs),
                    parent: cand.val,
                    parent_property: idx_s,
                });
            }
            return;
        }
        try _.results.append(_.arena, MatchEntry {
            value: cand.val.*,
            path: path_str,
            pointer: ptr_str,
            parent: cand.parent,
            parent_property: cand.parent_prop,
        });
    }

    fn applyChild(*_, cand: Candidate, key: []const u8, out: *std.ArrayListUnmanaged(Candidate)): !void {
        switch (cand.val.*) {
            .object => |map| {
                if (ptr := map.getPtr(key)) {
                    const segs = try cloneAppendSeg(_.arena, cand.path_segs, key);
                    const pchain = try cloneAppendParent(_.arena, cand.parent_chain, cand.val);
                    try out.append(_.arena, Candidate {
                        val: ptr,
                        path_segs: segs,
                        parent: cand.val,
                        parent_prop: key,
                        parent_chain: pchain,
                    });
                }
            },
            .array => |arr| {
                if (raw_idx := std.fmt.parseInt(i64, key, 10) catch null) {
                    const len_i: i64 = @intCast(arr.items.len);
                    const norm = if (raw_idx < 0) len_i + raw_idx else raw_idx;
                    if (norm >= 0 and norm < len_i) {
                        const u_idx: usize = @intCast(norm);
                        const idx_s = try std.fmt.allocPrint(_.arena, "{d}", .{ u_idx });
                        const segs = try cloneAppendSeg(_.arena, cand.path_segs, idx_s);
                        const pchain = try cloneAppendParent(_.arena, cand.parent_chain, cand.val);
                        try out.append(_.arena, Candidate {
                            val: &arr.items[u_idx],
                            path_segs: segs,
                            parent: cand.val,
                            parent_prop: idx_s,
                            parent_chain: pchain,
                        });
                    }
                }
            },
            else => {},
        }
    }

    fn applyWildcard(*_, cand: Candidate, out: *std.ArrayListUnmanaged(Candidate)): !void {
        switch (cand.val.*) {
            .object => |map| {
                const pchain = try cloneAppendParent(_.arena, cand.parent_chain, cand.val);
                let it = map.iterator();
                while (kv := it.next()) {
                    const segs = try cloneAppendSeg(_.arena, cand.path_segs, kv.key_ptr.*);
                    try out.append(_.arena, Candidate {
                        val: kv.value_ptr,
                        path_segs: segs,
                        parent: cand.val,
                        parent_prop: kv.key_ptr.*,
                        parent_chain: pchain,
                    });
                }
            },
            .array => |arr| {
                const pchain = try cloneAppendParent(_.arena, cand.parent_chain, cand.val);
                for (i of 0..arr.items.len) {
                    const idx_s = try std.fmt.allocPrint(_.arena, "{d}", .{ i });
                    const segs = try cloneAppendSeg(_.arena, cand.path_segs, idx_s);
                    try out.append(_.arena, Candidate {
                        val: &arr.items[i],
                        path_segs: segs,
                        parent: cand.val,
                        parent_prop: idx_s,
                        parent_chain: pchain,
                    });
                }
            },
            else => {},
        }
    }

    fn applySlice(*_, cand: Candidate, spec: SliceSpec, out: *std.ArrayListUnmanaged(Candidate)): !void {
        if (cand.val.* != .array) return;
        const arr = cand.val.array.items;
        if (spec.step == 0) return;
        const len_i: i64 = @intCast(arr.len);
        if (len_i == 0) return;
        const pchain = try cloneAppendParent(_.arena, cand.parent_chain, cand.val);

        if (spec.step > 0) {
            let s = spec.start orelse 0;
            let e = spec.end orelse len_i;
            if (s < 0) s = @max(0, len_i + s);
            if (e < 0) e = @max(0, len_i + e);
            if (s > len_i) s = len_i;
            if (e > len_i) e = len_i;
            let idx = s;
            while (idx < e) {
                const u: usize = @intCast(idx);
                const idx_s = try std.fmt.allocPrint(_.arena, "{d}", .{ u });
                const segs = try cloneAppendSeg(_.arena, cand.path_segs, idx_s);
                try out.append(_.arena, Candidate {
                    val: &arr[u],
                    path_segs: segs,
                    parent: cand.val,
                    parent_prop: idx_s,
                    parent_chain: pchain,
                });
                idx += spec.step;
            }
        } else {
            let s = spec.start orelse (len_i - 1);
            let e = spec.end orelse (-len_i - 1);
            if (s < 0) s = len_i + s;
            if (e < 0) e = len_i + e;
            if (s >= len_i) s = len_i - 1;
            let idx = s;
            while (idx > e and idx >= 0) {
                const u: usize = @intCast(idx);
                const idx_s = try std.fmt.allocPrint(_.arena, "{d}", .{ u });
                const segs = try cloneAppendSeg(_.arena, cand.path_segs, idx_s);
                try out.append(_.arena, Candidate {
                    val: &arr[u],
                    path_segs: segs,
                    parent: cand.val,
                    parent_prop: idx_s,
                    parent_chain: pchain,
                });
                idx += spec.step;
            }
        }
    }

    fn collectRecursive(*_, cand: Candidate, out: *std.ArrayListUnmanaged(Candidate)): !void {
        try out.append(_.arena, cand);
        switch (cand.val.*) {
            .object => |map| {
                const pchain = try cloneAppendParent(_.arena, cand.parent_chain, cand.val);
                let it = map.iterator();
                while (kv := it.next()) {
                    const segs = try cloneAppendSeg(_.arena, cand.path_segs, kv.key_ptr.*);
                    try _.collectRecursive(Candidate {
                        val: kv.value_ptr,
                        path_segs: segs,
                        parent: cand.val,
                        parent_prop: kv.key_ptr.*,
                        parent_chain: pchain,
                    }, out);
                }
            },
            .array => |arr| {
                const pchain = try cloneAppendParent(_.arena, cand.parent_chain, cand.val);
                for (i of 0..arr.items.len) {
                    const idx_s = try std.fmt.allocPrint(_.arena, "{d}", .{ i });
                    const segs = try cloneAppendSeg(_.arena, cand.path_segs, idx_s);
                    try _.collectRecursive(Candidate {
                        val: &arr.items[i],
                        path_segs: segs,
                        parent: cand.val,
                        parent_prop: idx_s,
                        parent_chain: pchain,
                    }, out);
                }
            },
            else => {},
        }
    }

    fn applyFilter(*_, cand: Candidate, expr: []const u8, out: *std.ArrayListUnmanaged(Candidate)): !void {
        if (_.options.prevent_eval) return JSONPathError.EvalDisabled;
        let children: std.ArrayListUnmanaged(Candidate) = .empty;
        try _.applyWildcard(cand, &children);
        for (ch of children.items) {
            const pstr = try fmtPathString(_.arena, ch.path_segs);
            const ctx = EvalContext {
                current: ch.val,
                root: _.root,
                parent: ch.parent,
                parent_property: ch.parent_prop,
                path_str: pstr,
                sandbox: _.options.sandbox,
            };
            const eval_res = evalSafeScript(_.arena, expr, ctx) catch |err| {
                if (_.options.ignore_eval_errors) continue;
                return err;
            };
            if (eval_res.isTruthy()) {
                try out.append(_.arena, ch);
            }
        }
    }

    fn applyScript(*_, cand: Candidate, expr: []const u8, out: *std.ArrayListUnmanaged(Candidate)): !void {
        if (_.options.prevent_eval) return JSONPathError.EvalDisabled;
        const pstr = try fmtPathString(_.arena, cand.path_segs);
        const ctx = EvalContext {
            current: cand.val,
            root: _.root,
            parent: cand.parent,
            parent_property: cand.parent_prop,
            path_str: pstr,
            sandbox: _.options.sandbox,
        };
        const eval_res = evalSafeScript(_.arena, expr, ctx) catch |err| {
            if (_.options.ignore_eval_errors) return;
            return err;
        };
        if (eval_res == .undefined_val or eval_res == .null_val) return;
        const key_str = try eval_res.toStringAlloc(_.arena);
        try _.applyChild(cand, key_str, out);
    }

    fn applyStep(*_, current: []const Candidate, step: PathStep): ![]Candidate {
        let next: std.ArrayListUnmanaged(Candidate) = .empty;
        for (cand of current) {
            switch (step) {
                .root => try next.append(_.arena, cand),
                .recursive_descent => try _.collectRecursive(cand, &next),
                .wildcard => try _.applyWildcard(cand, &next),
                .child => |key| try _.applyChild(cand, key, &next),
                .slice => |spec| try _.applySlice(cand, spec, &next),
                .union_step => |items| {
                    for (item of items) {
                        switch (item) {
                            .wildcard => try _.applyWildcard(cand, &next),
                            .property => |p| try _.applyChild(cand, p, &next),
                            .index => |n| {
                                const s = try std.fmt.allocPrint(_.arena, "{d}", .{ n });
                                try _.applyChild(cand, s, &next);
                            },
                            .slice => |sp| try _.applySlice(cand, sp, &next),
                        }
                    }
                },
                .filter => |expr| try _.applyFilter(cand, expr, &next),
                .script => |expr| try _.applyScript(cand, expr, &next),
                .parent => {
                    if (cand.parent_chain.len > 0 and cand.path_segs.len > 1) {
                        const p_val = cand.parent_chain[cand.parent_chain.len - 1];
                        const new_segs = cand.path_segs[0..(cand.path_segs.len - 1)];
                        const new_chain = cand.parent_chain[0..(cand.parent_chain.len - 1)];
                        const gp: (*const std.json.Value)? = if (new_chain.len > 0) new_chain[new_chain.len - 1] else null;
                        const gp_prop: ([]const u8)? = if (new_segs.len > 1) new_segs[new_segs.len - 1] else null;
                        try next.append(_.arena, Candidate {
                            val: p_val,
                            path_segs: new_segs,
                            parent: gp,
                            parent_prop: gp_prop,
                            parent_chain: new_chain,
                        });
                    }
                },
                .property_name => {
                    if (pp := cand.parent_prop) {
                        let copy = cand;
                        copy.is_prop_name = true;
                        copy.prop_name_val = pp;
                        try next.append(_.arena, copy);
                    }
                },
                .type_selector => |kind| {
                    if (kind.matchesValue(cand.val.*)) {
                        try next.append(_.arena, cand);
                    }
                },
            }
        }
        return try next.toOwnedSlice(_.arena);
    }
};

/// Main JSONPath-Plus API namespace.
pub struct JSONPath {
    /// Execute a JSONPath-Plus query against an already-parsed `std.json.Value`.
    pub static fn query(
        allocator: std.mem.Allocator,
        json_val: std.json.Value,
        options: JSONPathOptions,
    ): !JSONPathResult {
        let arena = std.heap.ArenaAllocator.init(allocator);
        errdefer arena.deinit();
        const a = arena.allocator();

        // Clone root into arena so returned MatchEntry pointers remain valid for result lifetime
        let root_ptr = try a.create(std.json.Value);
        root_ptr.* = try cloneJsonIntoArena(a, json_val);

        const steps = try parsePathSteps(a, options.path);
        let root_segs = try a.alloc([]const u8, 1);
        root_segs[0] = "$";

        let candidates = try a.alloc(Candidate, 1);
        candidates[0] = Candidate { val: root_ptr, path_segs: root_segs };

        let engine = Engine { arena: a, root: root_ptr, options: options };
        for (step of steps) {
            candidates = try engine.applyStep(candidates, step);
            if (candidates.len == 0) break;
        }

        for (c of candidates) {
            try engine.record(c);
        }

        return JSONPathResult {
            matches: try engine.results.toOwnedSlice(a),
            arena: arena,
        };
    }

    /// Parse a JSON string and execute a JSONPath-Plus query in one step.
    pub static fn queryJsonString(
        allocator: std.mem.Allocator,
        json_str: []const u8,
        options: JSONPathOptions,
    ): !JSONPathResult {
        const parsed = std.json.parseFromSlice(std.json.Value, allocator, json_str, .{}) catch {
            return JSONPathError.InvalidJson;
        };
        defer parsed.deinit();
        return try JSONPath.query(allocator, parsed.value, options);
    }

    /// Convenience: query a JSON string with just a path expression.
    pub static fn eval(allocator: std.mem.Allocator, path: []const u8, json_str: []const u8): !JSONPathResult {
        return try JSONPath.queryJsonString(allocator, json_str, JSONPathOptions.forPath(path));
    }

    /// Re-export static helpers matching `JSONPath.toPathString`, `JSONPath.toPointer`, `JSONPath.fromPointer`.
    pub static fn toPathString(allocator: std.mem.Allocator, segs: []const []const u8): ![]u8 {
        return try fmtPathString(allocator, segs);
    }

    pub static fn toPointer(allocator: std.mem.Allocator, segs: []const []const u8): ![]u8 {
        return try fmtPointer(allocator, segs);
    }

    pub static fn fromPointer(allocator: std.mem.Allocator, pointer: []const u8): ![][]u8 {
        return try parsePointer(allocator, pointer);
    }
}
