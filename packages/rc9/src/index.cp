// Source: npm/rc9@3.1.0 (https://github.com/unjs/rc9, MIT) | Upstream LOC: 189 -> CP LOC: 1005 (531.7%)

const std = @import("std");
import fs from "cap:fs";

/// Error set returned by `rc9` operations.
pub const RcError = error{
    OutOfMemory,
    InvalidConfig,
};

/// Options for configuring `flatten()`.
pub struct FlattenOptions {
    /// Key path delimiter (defaults to `"."`).
    delimiter: []const u8 = ".",
    /// Optional maximum nesting depth to flatten.
    maxDepth: usize? = null,
    /// When `true`, arrays are preserved as leaf values instead of flattened by index.
    safe: bool = false,
}

/// Options for configuring `unflatten()`.
pub struct UnflattenOptions {
    /// Key path delimiter (defaults to `"."`).
    delimiter: []const u8 = ".",
    /// When `true`, existing scalar values may be overwritten by nested containers.
    overwrite: bool = false,
    /// When `true`, numeric key segments create objects instead of arrays.
    object: bool = false,
}

/// Options for reading, writing, and updating RC configuration files.
pub struct RCOptions {
    /// The name of the configuration file (defaults to `".conf"`).
    name: ([]const u8)? = null,
    /// The directory where the configuration file is or should be written (defaults to `"."`).
    dir: ([]const u8)? = null,
    /// Specifies whether the configuration should be treated as a flat object (defaults to `false`).
    flat: bool? = null,
}

/// Resolved configuration options with all defaults applied.
pub struct ResolvedRCOptions {
    name: []const u8,
    dir: []const u8,
    flat: bool,
}

/// The default options for the configuration file.
pub const defaults = RCOptions{
    name: ".conf",
    dir: ".",
    flat: false,
};

/// A single key/value pair inside an `RcObject`.
pub struct RcEntry {
    key: []u8,
    value: RcValue,
}

/// Ordered key-value map representing an RC configuration object (1:1 with JS `Record<string, any>`).
pub struct RcObject {
    entries: std.ArrayListUnmanaged(RcEntry) = .empty,

    /// Creates an empty `RcObject`.
    pub static fn init(): RcObject {
        return RcObject{
            entries: .empty,
        };
    }

    /// Frees all owned keys and values in this object.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            allocator.free(_.entries.items[i].key);
            _.entries.items[i].value.deinit(allocator);
            i += 1;
        }
        _.entries.deinit(allocator);
    }

    /// Returns the number of entries in the object.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Looks up a value by key and returns a const pointer, or `null` if absent.
    pub fn get(*_, key: []const u8): (*const RcValue)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                return &_.entries.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Looks up a value by key and returns a mutable pointer, or `null` if absent.
    pub fn getPtr(*_, key: []const u8): (*RcValue)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                return &_.entries.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Returns `true` if the object contains `key`.
    pub fn has(key: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Sets `key` to `val` (taking ownership of `val`, duplicating `key`).
    /// If `key` already exists, its previous value is freed and replaced.
    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, val: RcValue): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                _.entries.items[i].value.deinit(allocator);
                _.entries.items[i].value = val;
                return;
            }
            i += 1;
        }
        const key_copy = try allocator.dupe(u8, key);
        errdefer allocator.free(key_copy);
        try _.entries.append(allocator, RcEntry{
            key: key_copy,
            value: val,
        });
    }

    /// Convenience helper to set a string value.
    pub fn setString(*_, allocator: std.mem.Allocator, key: []const u8, s: []const u8): !void {
        const dup = try allocator.dupe(u8, s);
        errdefer allocator.free(dup);
        try _.set(allocator, key, RcValue{ string_val: dup });
    }

    /// Convenience helper to set an integer value.
    pub fn setInt(*_, allocator: std.mem.Allocator, key: []const u8, n: i64): !void {
        try _.set(allocator, key, RcValue{ int_val: n });
    }

    /// Convenience helper to set a boolean value.
    pub fn setBool(*_, allocator: std.mem.Allocator, key: []const u8, b: bool): !void {
        try _.set(allocator, key, RcValue{ bool_val: b });
    }

    /// Deep-clones this `RcObject`.
    pub fn clone(allocator: std.mem.Allocator): !RcObject {
        let out = RcObject.init();
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const cloned_val = try _.entries.items[i].value.clone(allocator);
            try out.set(allocator, _.entries.items[i].key, cloned_val);
            i += 1;
        }
        return out;
    }
}

/// Tagged union representing any configuration value parsed or serialized by `rc9`.
pub union RcValue {
    null_val,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    string_val: []u8,
    array_val: std.ArrayListUnmanaged(RcValue),
    object_val: RcObject,

    /// Frees any heap memory owned by this value.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .null_val => {},
            .bool_val => {},
            .int_val => {},
            .float_val => {},
            .string_val => |s| allocator.free(s),
            .array_val => |*arr| {
                let i: usize = 0;
                while (i < arr.items.len) {
                    arr.items[i].deinit(allocator);
                    i += 1;
                }
                arr.deinit(allocator);
            },
            .object_val => |*obj| obj.deinit(allocator),
        }
    }

    /// Deep-clones this `RcValue`.
    pub fn clone(allocator: std.mem.Allocator): !RcValue {
        switch (_.*) {
            .null_val => return RcValue.null_val,
            .bool_val => |b| return RcValue{ bool_val: b },
            .int_val => |n| return RcValue{ int_val: n },
            .float_val => |f| return RcValue{ float_val: f },
            .string_val => |s| {
                const dup = try allocator.dupe(u8, s);
                return RcValue{ string_val: dup };
            },
            .array_val => |arr| {
                let out: std.ArrayListUnmanaged(RcValue) = .empty;
                errdefer {
                    let k: usize = 0;
                    while (k < out.items.len) {
                        out.items[k].deinit(allocator);
                        k += 1;
                    }
                    out.deinit(allocator);
                }
                let i: usize = 0;
                while (i < arr.items.len) {
                    try out.append(allocator, try arr.items[i].clone(allocator));
                    i += 1;
                }
                return RcValue{ array_val: out };
            },
            .object_val => |obj| {
                return RcValue{ object_val: try obj.clone(allocator) };
            },
        }
    }

    /// Returns `true` if this value is an empty array or empty object.
    pub fn isEmptyContainer(): bool {
        switch (_.*) {
            .array_val => |arr| return arr.items.len == 0,
            .object_val => |obj| return obj.entries.items.len == 0,
            else => return false,
        }
    }
}

/// Applies `rc9` defaults to partial `RCOptions`.
pub fn withDefaults(options: RCOptions): ResolvedRCOptions {
    return ResolvedRCOptions{
        name: options.name ?? ".conf",
        dir: options.dir ?? ".",
        flat: options.flat ?? false,
    };
}

/// Applies `rc9` defaults when given only a filename string (1:1 with `withDefaults("name")`).
pub fn withDefaultsName(name: []const u8): ResolvedRCOptions {
    return ResolvedRCOptions{
        name: name,
        dir: ".",
        flat: false,
    };
}

/// Trims leading and trailing ASCII whitespace (`' '`, `'\t'`, `'\r'`, `'\n'`).
fn trimWhitespace(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\r\n");
}

/// Converts a `std.json.Value` into an owned `RcValue`.
fn fromJsonValue(allocator: std.mem.Allocator, jv: std.json.Value): !RcValue {
    switch (jv) {
        .null => return RcValue.null_val,
        .bool => |b| return RcValue{ bool_val: b },
        .integer => |n| return RcValue{ int_val: n },
        .float => |f| return RcValue{ float_val: f },
        .number_string => |s| {
            const dup = try allocator.dupe(u8, s);
            return RcValue{ string_val: dup };
        },
        .string => |s| {
            const dup = try allocator.dupe(u8, s);
            return RcValue{ string_val: dup };
        },
        .array => |arr| {
            let out: std.ArrayListUnmanaged(RcValue) = .empty;
            errdefer {
                let k: usize = 0;
                while (k < out.items.len) {
                    out.items[k].deinit(allocator);
                    k += 1;
                }
                out.deinit(allocator);
            }
            let i: usize = 0;
            while (i < arr.items.len) {
                try out.append(allocator, try fromJsonValue(allocator, arr.items[i]));
                i += 1;
            }
            return RcValue{ array_val: out };
        },
        .object => |obj| {
            let out = RcObject.init();
            errdefer out.deinit(allocator);
            let it = obj.iterator();
            while (entry := it.next()) {
                const k = entry.key_ptr.*;
                if (std.mem.eql(u8, k, "__proto__") || std.mem.eql(u8, k, "constructor")) {
                    continue;
                }
                const v = try fromJsonValue(allocator, entry.value_ptr.*);
                try out.set(allocator, k, v);
            }
            return RcValue{ object_val: out };
        },
    }
}

/// Pure-CP port of `destr`: safely parses JSON primitives/objects/arrays from a raw string,
/// falling back to the original string if the input is not valid JSON.
pub fn destr(allocator: std.mem.Allocator, raw: []const u8): !RcValue {
    const trimmed = trimWhitespace(raw);
    if (trimmed.len == 0) {
        const dup = try allocator.dupe(u8, "");
        return RcValue{ string_val: dup };
    }

    if (std.mem.eql(u8, trimmed, "true") || std.mem.eql(u8, trimmed, "TRUE")) {
        return RcValue{ bool_val: true };
    }
    if (std.mem.eql(u8, trimmed, "false") || std.mem.eql(u8, trimmed, "FALSE")) {
        return RcValue{ bool_val: false };
    }
    if (std.mem.eql(u8, trimmed, "null") || std.mem.eql(u8, trimmed, "NULL")) {
        return RcValue.null_val;
    }
    if (std.mem.eql(u8, trimmed, "undefined")) {
        return RcValue.null_val;
    }

    // Try strict JSON parse for quoted strings, numbers, arrays, and objects.
    const first = trimmed[0];
    if (first == '"' || first == '[' || first == '{' ||
        first == '-' || (first >= '0' && first <= '9'))
    {
        const maybe_parsed = std.json.parseFromSlice(std.json.Value, allocator, trimmed, .{}) catch null;
        if (parsed := maybe_parsed) {
            defer parsed.deinit();
            return try fromJsonValue(allocator, parsed.value);
        }
    }

    const dup = try allocator.dupe(u8, raw);
    return RcValue{ string_val: dup };
}

/// Appends JSON-encoded representation of `val` into `out` (1:1 with `JSON.stringify`).
fn writeJsonValue(allocator: std.mem.Allocator, val: *const RcValue, out: *std.ArrayListUnmanaged(u8)): !void {
    switch (val.*) {
        .null_val => try out.appendSlice(allocator, "null"),
        .bool_val => |b| try out.appendSlice(allocator, if (b) "true" else "false"),
        .int_val => |n| {
            const s = try std.fmt.allocPrint(allocator, "{d}", .{n});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        },
        .float_val => |f| {
            const s = try std.fmt.allocPrint(allocator, "{d}", .{f});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        },
        .string_val => |s| {
            try out.append(allocator, '"');
            let i: usize = 0;
            while (i < s.len) {
                const c = s[i];
                if (c == '"') {
                    try out.appendSlice(allocator, "\\\"");
                } else if (c == '\\') {
                    try out.appendSlice(allocator, "\\\\");
                } else if (c == '\n') {
                    try out.appendSlice(allocator, "\\n");
                } else if (c == '\r') {
                    try out.appendSlice(allocator, "\\r");
                } else if (c == '\t') {
                    try out.appendSlice(allocator, "\\t");
                } else {
                    try out.append(allocator, c);
                }
                i += 1;
            }
            try out.append(allocator, '"');
        },
        .array_val => |arr| {
            try out.append(allocator, '[');
            let i: usize = 0;
            while (i < arr.items.len) {
                if (i > 0) try out.append(allocator, ',');
                try writeJsonValue(allocator, &arr.items[i], out);
                i += 1;
            }
            try out.append(allocator, ']');
        },
        .object_val => |obj| {
            try out.append(allocator, '{');
            let i: usize = 0;
            while (i < obj.entries.items.len) {
                if (i > 0) try out.append(allocator, ',');
                const key_val = RcValue{ string_val: obj.entries.items[i].key };
                try writeJsonValue(allocator, &key_val, out);
                try out.append(allocator, ':');
                try writeJsonValue(allocator, &obj.entries.items[i].value, out);
                i += 1;
            }
            try out.append(allocator, '}');
        },
    }
}

/// Recursive helper for `flatten()`.
fn flattenStep(
    allocator: std.mem.Allocator,
    obj: *const RcObject,
    prev: ([]const u8)?,
    current_depth: usize,
    opts: FlattenOptions,
    output: *RcObject,
): !void {
    let i: usize = 0;
    while (i < obj.entries.items.len) {
        const entry = &obj.entries.items[i];
        let new_key: []u8 = undefined;
        if (p := prev) {
            new_key = try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ p, opts.delimiter, entry.key });
        } else {
            new_key = try allocator.dupe(u8, entry.key);
        }
        defer allocator.free(new_key);

        let can_descend = true;
        if (max_d := opts.maxDepth) {
            can_descend = current_depth < max_d;
        }

        switch (entry.value) {
            .object_val => |*nested| {
                if (nested.entries.items.len > 0 && can_descend) {
                    try flattenStep(allocator, nested, new_key, current_depth + 1, opts, output);
                } else {
                    try output.set(allocator, new_key, try entry.value.clone(allocator));
                }
            },
            .array_val => |*arr| {
                if (!opts.safe && arr.items.len > 0 && can_descend) {
                    try flattenArrayStep(allocator, arr, new_key, current_depth + 1, opts, output);
                } else {
                    try output.set(allocator, new_key, try entry.value.clone(allocator));
                }
            },
            else => {
                try output.set(allocator, new_key, try entry.value.clone(allocator));
            },
        }
        i += 1;
    }
}

/// Recursive array helper for `flatten()`.
fn flattenArrayStep(
    allocator: std.mem.Allocator,
    arr: *const std.ArrayListUnmanaged(RcValue),
    prev: []const u8,
    current_depth: usize,
    opts: FlattenOptions,
    output: *RcObject,
): !void {
    let i: usize = 0;
    while (i < arr.items.len) {
        const new_key = try std.fmt.allocPrint(allocator, "{s}{s}{d}", .{ prev, opts.delimiter, i });
        defer allocator.free(new_key);

        let can_descend = true;
        if (max_d := opts.maxDepth) {
            can_descend = current_depth < max_d;
        }
        switch (arr.items[i]) {
            .object_val => |*nested| {
                if (nested.entries.items.len > 0 && can_descend) {
                    try flattenStep(allocator, nested, new_key, current_depth + 1, opts, output);
                } else {
                    try output.set(allocator, new_key, try arr.items[i].clone(allocator));
                }
            },
            .array_val => |*sub_arr| {
                if (!opts.safe && sub_arr.items.len > 0 && can_descend) {
                    try flattenArrayStep(allocator, sub_arr, new_key, current_depth + 1, opts, output);
                } else {
                    try output.set(allocator, new_key, try arr.items[i].clone(allocator));
                }
            },
            else => {
                try output.set(allocator, new_key, try arr.items[i].clone(allocator));
            },
        }
        i += 1;
    }
}

/// Flattens a nested `RcObject` into a single-level `RcObject` with delimited keys
/// (1:1 port of `flat.mjs` `flatten()`).
pub fn flatten(allocator: std.mem.Allocator, target: *const RcObject, opts: FlattenOptions): !RcObject {
    let output = RcObject.init();
    errdefer output.deinit(allocator);
    try flattenStep(allocator, target, null, 1, opts, &output);
    return output;
}

/// Checks if a key segment is a non-negative integer index for `unflatten()`.
fn parseArrayIndex(seg: []const u8): usize? {
    if (seg.len == 0) return null;
    if (std.mem.indexOfScalar(u8, seg, '.') != null) return null;
    return std.fmt.parseInt(usize, seg, 10) catch null;
}

/// Ensures an array has at least `idx + 1` elements (padding with `null_val`).
fn ensureArrayLen(allocator: std.mem.Allocator, arr: *std.ArrayListUnmanaged(RcValue), idx: usize): !void {
    while (arr.items.len <= idx) {
        try arr.append(allocator, RcValue.null_val);
    }
}

/// Unflattens a delimited-key `RcObject` back into a nested `RcObject`
/// (1:1 port of `flat.mjs` `unflatten()`).
pub fn unflatten(allocator: std.mem.Allocator, target: *const RcObject, opts: UnflattenOptions): !RcObject {
    let result = RcObject.init();
    errdefer result.deinit(allocator);

    // First flatten any nested values inside target keys (matches flat.mjs lines 54-60).
    let normalized = RcObject.init();
    defer normalized.deinit(allocator);

    let t_idx: usize = 0;
    while (t_idx < target.entries.items.len) {
        const entry = &target.entries.items[t_idx];
        switch (entry.value) {
            .object_val => |*nested| {
                if (nested.entries.items.len == 0) {
                    try normalized.set(allocator, entry.key, try entry.value.clone(allocator));
                } else {
                    let sub_flat = try flatten(allocator, nested, FlattenOptions{ delimiter: opts.delimiter });
                    defer sub_flat.deinit(allocator);
                    let k: usize = 0;
                    while (k < sub_flat.entries.items.len) {
                        const full_k = try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{
                            entry.key,
                            opts.delimiter,
                            sub_flat.entries.items[k].key,
                        });
                        defer allocator.free(full_k);
                        try normalized.set(allocator, full_k, try sub_flat.entries.items[k].value.clone(allocator));
                        k += 1;
                    }
                }
            },
            else => {
                try normalized.set(allocator, entry.key, try entry.value.clone(allocator));
            },
        }
        t_idx += 1;
    }

    // Now walk each delimited key and build nested objects/arrays.
    let e_idx: usize = 0;
    while (e_idx < normalized.entries.items.len) {
        const entry = &normalized.entries.items[e_idx];
        let segs: std.ArrayListUnmanaged([]const u8) = .empty;
        defer segs.deinit(allocator);

        let it = std.mem.splitSequence(u8, entry.key, opts.delimiter);
        while (part := it.next()) {
            try segs.append(allocator, part);
        }

        if (segs.items.len == 0) {
            e_idx += 1;
            continue;
        }

        // Guard against prototype pollution keys
        let blocked = false;
        let s_chk: usize = 0;
        while (s_chk < segs.items.len) {
            if (std.mem.eql(u8, segs.items[s_chk], "__proto__") ||
                std.mem.eql(u8, segs.items[s_chk], "constructor"))
            {
                blocked = true;
                break;
            }
            s_chk += 1;
        }
        if (blocked) {
            e_idx += 1;
            continue;
        }

        try insertPath(allocator, &result, segs.items, 0, &entry.value, opts);
        e_idx += 1;
    }

    return result;
}

/// Recursively inserts `val` along `segs[depth..]` inside `obj`.
fn insertPath(
    allocator: std.mem.Allocator,
    obj: *RcObject,
    segs: []const []const u8,
    depth: usize,
    val: *const RcValue,
    opts: UnflattenOptions,
): !void {
    const key1 = segs[depth];
    if (depth + 1 == segs.len) {
        if (!opts.overwrite && obj.has(key1)) {
            return;
        }
        try obj.set(allocator, key1, try val.clone(allocator));
        return;
    }

    const key2 = segs[depth + 1];
    const next_is_array = !opts.object && parseArrayIndex(key2) != null;

    let existing = obj.getPtr(key1);
    let is_container = false;
    if (ex := existing) {
        switch (ex.*) {
            .object_val, .array_val => is_container = true,
            else => {},
        }
    }

    if (!opts.overwrite && !is_container && existing != null) {
        return;
    }

    if (existing == null || (opts.overwrite && !is_container)) {
        if (next_is_array) {
            try obj.set(allocator, key1, RcValue{ array_val: .empty });
        } else {
            try obj.set(allocator, key1, RcValue{ object_val: RcObject.init() });
        }
    }

    const slot = obj.getPtr(key1).?;
    switch (slot.*) {
        .object_val => |*child_obj| {
            try insertPath(allocator, child_obj, segs, depth + 1, val, opts);
        },
        .array_val => |*child_arr| {
            try insertPathArray(allocator, child_arr, segs, depth + 1, val, opts);
        },
        else => {},
    }
}

/// Recursively inserts `val` along `segs[depth..]` inside an array container.
fn insertPathArray(
    allocator: std.mem.Allocator,
    arr: *std.ArrayListUnmanaged(RcValue),
    segs: []const []const u8,
    depth: usize,
    val: *const RcValue,
    opts: UnflattenOptions,
): !void {
    const idx = parseArrayIndex(segs[depth]) ?? return;
    try ensureArrayLen(allocator, arr, idx);

    if (depth + 1 == segs.len) {
        if (!opts.overwrite && arr.items[idx] != .null_val) {
            return;
        }
        arr.items[idx].deinit(allocator);
        arr.items[idx] = try val.clone(allocator);
        return;
    }

    const key2 = segs[depth + 1];
    const next_is_array = !opts.object && parseArrayIndex(key2) != null;
    let is_container = false;
    switch (arr.items[idx]) {
        .object_val, .array_val => is_container = true,
        else => {},
    }

    if (!opts.overwrite && !is_container && arr.items[idx] != .null_val) {
        return;
    }
    if (arr.items[idx] == .null_val || (opts.overwrite && !is_container)) {
        arr.items[idx].deinit(allocator);
        arr.items[idx] = if (next_is_array)
            RcValue{ array_val: .empty }
        else
            RcValue{ object_val: RcObject.init() };
    }

    switch (arr.items[idx]) {
        .object_val => |*child_obj| {
            try insertPath(allocator, child_obj, segs, depth + 1, val, opts);
        },
        .array_val => |*child_arr| {
            try insertPathArray(allocator, child_arr, segs, depth + 1, val, opts);
        },
        else => {},
    }
}

/// Pure-CP port of `defu`: recursively merges `source` with fallback `defaults_obj`
/// (keys present in `source` win; nested objects are merged recursively).
pub fn defu(allocator: std.mem.Allocator, source: *const RcObject, defaults_obj: *const RcObject): !RcObject {
    let out = try source.clone(allocator);
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < defaults_obj.entries.items.len) {
        const d_entry = &defaults_obj.entries.items[i];
        if (existing := out.getPtr(d_entry.key)) {
            if (existing.* == .object_val && d_entry.value == .object_val) {
                const merged = try defu(allocator, &existing.object_val, &d_entry.value.object_val);
                existing.object_val.deinit(allocator);
                existing.* = RcValue{ object_val: merged };
            }
        } else {
            try out.set(allocator, d_entry.key, try d_entry.value.clone(allocator));
        }
        i += 1;
    }
    return out;
}

/// Parses a configuration string into an `RcObject` (1:1 with `rc9.parse`).
pub fn parse(allocator: std.mem.Allocator, contents: []const u8, options: RCOptions): !RcObject {
    let config = RcObject.init();
    errdefer config.deinit(allocator);

    let i: usize = 0;
    while (i < contents.len) {
        const line_start = i;
        while (i < contents.len && contents[i] != '\n' && contents[i] != '\r') {
            i += 1;
        }
        const line = contents[line_start..i];
        if (i < contents.len) {
            if (contents[i] == '\r' && i + 1 < contents.len && contents[i + 1] == '\n') {
                i += 2;
            } else {
                i += 1;
            }
        }

        // Match RE_KEY_VAL: /^\s*([^\s=]+)\s*=\s*(.*)?\s*$/
        const trimmed_line = trimWhitespace(line);
        if (trimmed_line.len == 0) continue;
        const eq_idx = std.mem.indexOfScalar(u8, trimmed_line, '=') ?? continue;

        const key = trimWhitespace(trimmed_line[0..eq_idx]);
        if (key.len == 0) continue;
        // Key must not contain whitespace
        if (std.mem.indexOfAny(u8, key, " \t") != null) continue;
        if (std.mem.eql(u8, key, "__proto__") || std.mem.eql(u8, key, "constructor")) continue;

        const raw_val = trimWhitespace(trimmed_line[eq_idx + 1 ..]);
        const value = try destr(allocator, raw_val);

        if (std.mem.endsWith(u8, key, "[]")) {
            const nkey = key[0 .. key.len - 2];
            if (existing := config.getPtr(nkey)) {
                if (existing.* == .array_val) {
                    try existing.array_val.append(allocator, value);
                    continue;
                }
            }
            let arr: std.ArrayListUnmanaged(RcValue) = .empty;
            try arr.append(allocator, value);
            try config.set(allocator, nkey, RcValue{ array_val: arr });
            continue;
        }

        try config.set(allocator, key, value);
    }

    const is_flat = options.flat ?? false;
    if (is_flat) {
        return config;
    }

    const unflattened = try unflatten(allocator, &config, UnflattenOptions{ overwrite: true });
    config.deinit(allocator);
    return unflattened;
}

/// Parses a configuration file at `path`. Returns an empty `RcObject` if the file does not exist.
pub fn parseFile(allocator: std.mem.Allocator, path: []const u8, options: RCOptions): !RcObject {
    if (!fs.exists(path)) {
        return RcObject.init();
    }
    const content = fs.readFileSync(path);
    return try parse(allocator, content, options);
}

/// Joins `dir` and `name` into a normalized path.
fn joinDirName(allocator: std.mem.Allocator, dir: []const u8, name: []const u8): ![]u8 {
    if (name.len > 0 && name[0] == '/') {
        return allocator.dupe(u8, name);
    }
    if (dir.len == 0 || std.mem.eql(u8, dir, ".")) {
        return allocator.dupe(u8, name);
    }
    if (dir[dir.len - 1] == '/') {
        return std.fmt.allocPrint(allocator, "{s}{s}", .{ dir, name });
    }
    return std.fmt.allocPrint(allocator, "{s}/{s}", .{ dir, name });
}

/// Returns the directory portion of `path`.
fn dirnameSlice(path: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) {
        if (idx == 0) return "/";
        return path[0..idx];
    }
    return ".";
}

/// Reads an environment variable via `std.c.getenv`, or `null` if unset/empty.
fn getEnvSlice(name: [:0]const u8): ([]const u8)? {
    if (ptr := std.c.getenv(name)) {
        const s = std.mem.span(ptr);
        if (s.len > 0) return s;
    }
    return null;
}

/// Returns the user's home directory (`$HOME` or `"."`).
fn homeDir(): []const u8 {
    return getEnvSlice("HOME") ?? ".";
}

/// Resolves the directory used by the `*UserConfig` helpers: `$XDG_CONFIG_HOME` or `$HOME/.config`.
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn userConfigDir(allocator: std.mem.Allocator): ![]u8 {
    if (xdg := getEnvSlice("XDG_CONFIG_HOME")) {
        return allocator.dupe(u8, xdg);
    }
    return joinDirName(allocator, homeDir(), ".config");
}

/// Reads a configuration file from a default or specified location and parses its contents.
pub fn read(allocator: std.mem.Allocator, options: RCOptions): !RcObject {
    const resolved = withDefaults(options);
    const full_path = try joinDirName(allocator, resolved.dir, resolved.name);
    defer allocator.free(full_path);
    return try parseFile(allocator, full_path, RCOptions{
        name: resolved.name,
        dir: resolved.dir,
        flat: resolved.flat,
    });
}

/// Reads a custom configuration file from `$XDG_CONFIG_HOME` or `$HOME` and parses its contents.
pub fn readUser(allocator: std.mem.Allocator, options: RCOptions): !RcObject {
    const resolved = withDefaults(options);
    const user_dir = getEnvSlice("XDG_CONFIG_HOME") ?? homeDir();
    return try read(allocator, RCOptions{
        name: resolved.name,
        dir: user_dir,
        flat: resolved.flat,
    });
}

/// Reads a configuration file from `$XDG_CONFIG_HOME` or `$HOME/.config` and parses its contents.
pub fn readUserConfig(allocator: std.mem.Allocator, options: RCOptions): !RcObject {
    const resolved = withDefaults(options);
    const cfg_dir = try userConfigDir(allocator);
    defer allocator.free(cfg_dir);
    return try read(allocator, RCOptions{
        name: resolved.name,
        dir: cfg_dir,
        flat: resolved.flat,
    });
}

/// Serializes an `RcObject` into `key=json_value` lines joined by `\n` (1:1 with `rc9.serialize`).
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn serialize(allocator: std.mem.Allocator, config: *const RcObject): ![]u8 {
    let flat_obj = try flatten(allocator, config, FlattenOptions{});
    defer flat_obj.deinit(allocator);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < flat_obj.entries.items.len) {
        if (i > 0) try out.append(allocator, '\n');
        try out.appendSlice(allocator, flat_obj.entries.items[i].key);
        try out.append(allocator, '=');
        try writeJsonValue(allocator, &flat_obj.entries.items[i].value, &out);
        i += 1;
    }

    return out.toOwnedSlice(allocator);
}

/// Internal helper that creates parent directories and writes serialized config to disk.
fn writeInternal(allocator: std.mem.Allocator, config: *const RcObject, resolved: ResolvedRCOptions): !void {
    const full_path = try joinDirName(allocator, resolved.dir, resolved.name);
    defer allocator.free(full_path);

    const parent = dirnameSlice(full_path);
    if (!std.mem.eql(u8, parent, ".") && !fs.exists(parent)) {
        fs.mkdir(parent);
    }

    const body = try serialize(allocator, config);
    defer allocator.free(body);
    fs.writeFileSync(full_path, body);
}

/// Writes a configuration object to a file in a default or specified location.
pub fn write(allocator: std.mem.Allocator, config: *const RcObject, options: RCOptions): !void {
    try writeInternal(allocator, config, withDefaults(options));
}

/// Writes a custom configuration object to `$XDG_CONFIG_HOME` or `$HOME`.
pub fn writeUser(allocator: std.mem.Allocator, config: *const RcObject, options: RCOptions): !void {
    const resolved = withDefaults(options);
    const user_dir = getEnvSlice("XDG_CONFIG_HOME") ?? homeDir();
    try writeInternal(allocator, config, ResolvedRCOptions{
        name: resolved.name,
        dir: user_dir,
        flat: resolved.flat,
    });
}

/// Writes a configuration object to `$XDG_CONFIG_HOME` or `$HOME/.config`.
pub fn writeUserConfig(allocator: std.mem.Allocator, config: *const RcObject, options: RCOptions): !void {
    const resolved = withDefaults(options);
    const cfg_dir = try userConfigDir(allocator);
    defer allocator.free(cfg_dir);
    try writeInternal(allocator, config, ResolvedRCOptions{
        name: resolved.name,
        dir: cfg_dir,
        flat: resolved.flat,
    });
}

/// Internal helper that merges `config` with existing file contents via `defu` and writes back.
fn updateInternal(allocator: std.mem.Allocator, config: *const RcObject, resolved: ResolvedRCOptions): !RcObject {
    let prepared = if (!resolved.flat)
        try unflatten(allocator, config, UnflattenOptions{ overwrite: true })
    else
        try config.clone(allocator);
    defer prepared.deinit(allocator);

    let existing = try read(allocator, RCOptions{
        name: resolved.name,
        dir: resolved.dir,
        flat: resolved.flat,
    });
    defer existing.deinit(allocator);

    const new_config = try defu(allocator, &prepared, &existing);
    try writeInternal(allocator, &new_config, resolved);
    return new_config;
}

/// Updates an existing configuration file by merging `config` with existing contents and writing back.
pub fn update(allocator: std.mem.Allocator, config: *const RcObject, options: RCOptions): !RcObject {
    return try updateInternal(allocator, config, withDefaults(options));
}

/// Updates a user configuration file in `$XDG_CONFIG_HOME` or `$HOME`.
pub fn updateUser(allocator: std.mem.Allocator, config: *const RcObject, options: RCOptions): !RcObject {
    const resolved = withDefaults(options);
    const user_dir = getEnvSlice("XDG_CONFIG_HOME") ?? homeDir();
    return try updateInternal(allocator, config, ResolvedRCOptions{
        name: resolved.name,
        dir: user_dir,
        flat: resolved.flat,
    });
}

/// Updates a user configuration file in `$XDG_CONFIG_HOME` or `$HOME/.config`.
pub fn updateUserConfig(allocator: std.mem.Allocator, config: *const RcObject, options: RCOptions): !RcObject {
    const resolved = withDefaults(options);
    const cfg_dir = try userConfigDir(allocator);
    defer allocator.free(cfg_dir);
    return try updateInternal(allocator, config, ResolvedRCOptions{
        name: resolved.name,
        dir: cfg_dir,
        flat: resolved.flat,
    });
}
