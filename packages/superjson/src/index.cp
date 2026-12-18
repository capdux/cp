// Source: npm/superjson@2.2.7 (https://github.com/blitz-js/superjson, MIT) | Upstream LOC: 1162 -> CP LOC: 1357 (116.8%)
//
// Safely serialize JavaScript expressions to a superset of JSON, including
// undefined, Date, RegExp, Set, Map, BigInt, NaN, Infinity, -Infinity, -0,
// Error, URL, Symbol, TypedArray, registered classes, and custom transformers.
const std = @import("std");

export * from "./path.cp";
export * from "./value.cp";

import { PathError, escapeKey, stringifyPath, parsePath, freePath, isForbiddenKey, validatePath, isArrayIndex, toISOString, parseISOString } from "./path.cp";
import { TypedArrayKind, RegExpValue, ErrorValue, TypedArrayValue, MapEntry, ObjectEntry, CustomValue, ClassInstance, SuperValue, superFromJson, writeJsonValue, writeJsonString } from "./value.cp";

pub const SuperJSONError = error {
    UnknownTransformation,
    UnknownSymbol,
    UnknownClass,
    UnknownCustomTransformer,
    UnknownTypedArray,
    InvalidPayload,
    InvalidPath,
    PrototypePollution,
    InvalidDate,
    InvalidRegExp,
    IndexOutOfBounds,
    OutOfMemory,
};

/// Bidirectional key-value store mirroring `double-indexed-kv.js` and `registry.js`.
pub struct DoubleIndexedKV {
    key_to_val: std.StringHashMapUnmanaged([]const u8) = .empty,
    val_to_key: std.StringHashMapUnmanaged([]const u8) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.key_to_val.deinit(alloc); _.val_to_key.deinit(alloc); }

    pub fn set(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        if (old_val := _.key_to_val.get(key)) * = _.val_to_key.remove(old_val);
        if (old_key := _.val_to_key.get(val)) * = _.key_to_val.remove(old_key);
        try _.key_to_val.put(alloc, key, val);
        try _.val_to_key.put(alloc, val, key);
    }

    pub fn getByKey(key: []const u8): ([]const u8)? { return _.key_to_val.get(key); }
    pub fn getByValue(val: []const u8): ([]const u8)? { return _.val_to_key.get(val); }
    pub fn clear(*_) { _.key_to_val.clearRetainingCapacity(); _.val_to_key.clearRetainingCapacity(); }
    pub fn count(): usize { return _.key_to_val.count(); }
}

/// Registered class metadata mirroring `class-registry.js`.
pub struct ClassRegistration {
    pub identifier: []const u8,
    pub allowed_props: ([]const []const u8)? = null,
}

/// Custom transformer entry mirroring `custom-transformer-registry.js`.
pub struct CustomTransformer {
    pub name: []const u8,
    pub serialize_fn: *const fn (std.mem.Allocator, SuperValue) anyerror!std.json.Value,
    pub deserialize_fn: *const fn (std.mem.Allocator, std.json.Value) anyerror!SuperValue,
}

/// Owned result of `SuperJSON.parse()` or `SuperJSON.deserialize()`.
/// Call `deinit()` to release all arena-allocated memory cleanly.
pub struct ParsedSuperValue {
    pub value: SuperValue,
    arena: std.heap.ArenaAllocator,

    pub fn deinit(*_) {
        _.arena.deinit();
    }
}

/// Owned result of `SuperJSON.serialize()` with `json` and optional `meta` JSON trees.
pub struct SerializedPayload {
    pub json: std.json.Value,
    pub meta: std.json.Value?,
    arena: std.heap.ArenaAllocator,

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    /// Encode the `{ "json": ..., "meta": ... }` payload into a compact JSON string.
    pub fn toJsonString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{\"json\":");
        try writeJsonValue(alloc, &out, _.json);
        if (m := _.meta) {
            try out.appendSlice(alloc, ",\"meta\":");
            try writeJsonValue(alloc, &out, m);
        }
        try out.append(alloc, '}');
        return try out.toOwnedSlice(alloc);
    }
}

/// Internal pending annotation tree mirroring `plainer.js:PendingAnnotations`.
const PendingEntry = struct {
    key: []const u8,
    child: *PendingNode,
};

const PendingNode = union(enum) {
    leaf: std.json.Value,
    pending: PendingAnnotations,
};

const PendingAnnotations = struct {
    indices: std.ArrayListUnmanaged(PendingEntry) = .empty,
    rest: std.ArrayListUnmanaged(PendingEntry) = .empty,
};

fn materializePending(
    arena: std.mem.Allocator,
    pending: PendingAnnotations,
    prefix: []const u8,
    out: *std.json.ObjectMap,
): !void {
    for (entry of pending.indices.items) {
        const full_key = if (prefix.len == 0) entry.key else try std.fmt.allocPrint(arena, "{s}{s}", .{ prefix, entry.key });
        switch (entry.child.*) {
            .leaf => |jv| try out.put(arena, full_key, jv),
            .pending => |sub| try materializePending(arena, sub, full_key, out),
        }
    }
    for (entry of pending.rest.items) {
        const full_key = if (prefix.len == 0) entry.key else try std.fmt.allocPrint(arena, "{s}{s}", .{ prefix, entry.key });
        switch (entry.child.*) {
            .leaf => |jv| try out.put(arena, full_key, jv),
            .pending => |sub| try materializePending(arena, sub, full_key, out),
        }
    }
}

fn makeJsonArray1(arena: std.mem.Allocator, a: std.json.Value): !std.json.Value {
    let arr = std.json.Array.init(arena);
    try arr.append(a);
    return .{ .array = arr };
}

fn makeJsonArray2(arena: std.mem.Allocator, a: std.json.Value, b: std.json.Value): !std.json.Value {
    let arr = std.json.Array.init(arena);
    try arr.append(a);
    try arr.append(b);
    return .{ .array = arr };
}

fn makeCompositeTag(arena: std.mem.Allocator, kind: []const u8, name: []const u8): !std.json.Value {
    return try makeJsonArray2(arena, .{ .string = kind }, .{ .string = name });
}

fn setSimpleLeaf(arena: std.mem.Allocator, out_ann: *((*PendingNode)?), tag: []const u8): !void {
    let node = try arena.create(PendingNode);
    node.* = .{ .leaf = try makeJsonArray1(arena, .{ .string = tag }) };
    out_ann.* = node;
}

fn setCompositeLeaf(arena: std.mem.Allocator, out_ann: *((*PendingNode)?), kind: []const u8, name: []const u8): !void {
    let node = try arena.create(PendingNode);
    node.* = .{ .leaf = try makeJsonArray1(arena, try makeCompositeTag(arena, kind, name)) };
    out_ann.* = node;
}

fn setContainerAnn(arena: std.mem.Allocator, out_ann: *((*PendingNode)?), tag: std.json.Value, inner: PendingAnnotations, has_inner: bool): !void {
    let node = try arena.create(PendingNode);
    if (has_inner) {
        let mat = std.json.ObjectMap.empty;
        try materializePending(arena, inner, "", &mat);
        node.* = .{ .leaf = try makeJsonArray2(arena, tag, .{ .object = mat }) };
    } else {
        node.* = .{ .leaf = try makeJsonArray1(arena, tag) };
    }
    out_ann.* = node;
}

fn formatFloatForJson(arena: std.mem.Allocator, f: f64): !std.json.Value {
    if (std.math.isNan(f)) return .{ .string = "NaN" };
    if (std.math.isInf(f)) {
        return .{ .string = if (f > 0.0) "Infinity" else "-Infinity" };
    }
    if (f == 0.0 and std.math.signbit(f)) {
        return .{ .string = "-0" };
    }
    return .{ .float = f };
}

fn parseSpecialFloat(jv: std.json.Value): f64 {
    return switch (jv) {
        .float => |f| f,
        .integer => |n| @floatFromInt(n),
        .number_string => |s| std.fmt.parseFloat(f64, s) catch 0.0,
        .string => |s| {
            if (std.mem.eql(u8, s, "NaN")) return std.math.nan(f64);
            if (std.mem.eql(u8, s, "Infinity")) return std.math.inf(f64);
            if (std.mem.eql(u8, s, "-Infinity")) return -std.math.inf(f64);
            if (std.mem.eql(u8, s, "-0")) return -0.0;
            return std.fmt.parseFloat(f64, s) catch std.math.nan(f64);
        },
        else => std.math.nan(f64),
    };
}

/// Configuration options for `SuperJSON`.
pub struct SuperJSONOptions {
    pub dedupe: bool = false,

    pub static fn default(): SuperJSONOptions {
        return .{};
    }
}

/// Main `SuperJSON` serializer/deserializer instance mirroring `index.js:SuperJSON`.
pub struct SuperJSON {
    allocator: std.mem.Allocator,
    dedupe: bool,
    symbol_registry: DoubleIndexedKV,
    class_registry: std.StringHashMapUnmanaged(ClassRegistration),
    custom_transformers: std.ArrayListUnmanaged(CustomTransformer),
    allowed_error_props: std.ArrayListUnmanaged([]const u8),

    pub static fn init(allocator: std.mem.Allocator, options: SuperJSONOptions): SuperJSON {
        return SuperJSON {
            allocator: allocator,
            dedupe: options.dedupe,
            symbol_registry: DoubleIndexedKV {},
            class_registry: .{},
            custom_transformers: .empty,
            allowed_error_props: .empty,
        };
    }

    pub fn deinit(*_) {
        _.symbol_registry.deinit(_.allocator);
        _.class_registry.deinit(_.allocator);
        _.custom_transformers.deinit(_.allocator);
        _.allowed_error_props.deinit(_.allocator);
    }

    /// Register a Symbol by description and optional custom identifier.
    pub fn registerSymbol(*_, symbol_desc: []const u8, identifier: ([]const u8)?): !void {
        const id = identifier orelse symbol_desc;
        try _.symbol_registry.set(_.allocator, id, symbol_desc);
    }

    /// Register a Class by name with optional `allowed_props` filter.
    pub fn registerClass(*_, class_name: []const u8, identifier: ([]const u8)?, allowed_props: ([]const []const u8)?): !void {
        const id = identifier orelse class_name;
        try _.class_registry.put(_.allocator, class_name, ClassRegistration {
            identifier: id,
            allowed_props: allowed_props,
        });
    }

    /// Register a custom value transformer by unique name.
    pub fn registerCustom(*_, transformer: CustomTransformer): !void {
        try _.custom_transformers.append(_.allocator, transformer);
    }

    /// Allow additional custom Error properties to be serialized and restored.
    pub fn allowErrorProps(*_, props: []const []const u8): !void {
        for (p of props) {
            try _.allowed_error_props.append(_.allocator, p);
        }
    }

    fn findCustomByName(name: []const u8): CustomTransformer? {
        for (t of _.custom_transformers.items) {
            if (std.mem.eql(u8, t.name, name)) return t;
        }
        return null;
    }

    fn findClassByIdentifier(id: []const u8): ([]const u8)? {
        let it = _.class_registry.iterator();
        while (kv := it.next()) {
            if (std.mem.eql(u8, kv.value_ptr.identifier, id)) {
                return kv.key_ptr.*;
            }
        }
        return null;
    }

    fn isErrorPropAllowed(prop: []const u8): bool {
        for (p of _.allowed_error_props.items) {
            if (std.mem.eql(u8, p, prop)) return true;
        }
        return false;
    }

    /// Walk a `SuperValue` tree, returning transformed JSON and optional `PendingNode` annotations.
    fn walkValue(
        arena: std.mem.Allocator,
        val: SuperValue,
        out_ann: *((*PendingNode)?),
    ): !std.json.Value {
        out_ann.* = null;
        switch (val) {
            .undefined_val => {
                try setSimpleLeaf(arena, out_ann, "undefined");
                return .null;
            },
            .null_val => return .null,
            .bool_val => |b| return .{ .bool = b },
            .int_val => |n| return .{ .integer = n },
            .float_val => |f| {
                if (std.math.isNan(f) or std.math.isInf(f) or (f == 0.0 and std.math.signbit(f))) {
                    try setSimpleLeaf(arena, out_ann, "number");
                    return try formatFloatForJson(arena, f);
                }
                return .{ .float = f };
            },
            .bigint_val => |s| {
                try setSimpleLeaf(arena, out_ann, "bigint");
                return .{ .string = try arena.dupe(u8, s) };
            },
            .string_val => |s| return .{ .string = try arena.dupe(u8, s) },
            .date_val => |ms| {
                try setSimpleLeaf(arena, out_ann, "Date");
                return .{ .string = try toISOString(arena, ms) };
            },
            .regexp_val => |re| {
                try setSimpleLeaf(arena, out_ann, "regexp");
                return .{ .string = try std.fmt.allocPrint(arena, "/{s}/{s}", .{ re.pattern, re.flags }) };
            },
            .url_val => |u| {
                try setSimpleLeaf(arena, out_ann, "URL");
                return .{ .string = try arena.dupe(u8, u) };
            },
            .symbol_val => |sym| {
                const id = _.symbol_registry.getByValue(sym) orelse sym;
                try setCompositeLeaf(arena, out_ann, "symbol", id);
                return .{ .string = try arena.dupe(u8, sym) };
            },
            .typed_array_val => |ta| {
                let arr = std.json.Array.init(arena);
                if (ta.kind.isBigInt()) {
                    for (bi of ta.bigints) try arr.append(.{ .string = try arena.dupe(u8, bi) });
                } else {
                    for (num of ta.numbers) try arr.append(try formatFloatForJson(arena, num));
                }
                try setCompositeLeaf(arena, out_ann, "typed-array", ta.kind.name());
                return .{ .array = arr };
            },
            .error_val => |ev| {
                let obj = std.json.ObjectMap.empty;
                try obj.put(arena, "name", .{ .string = try arena.dupe(u8, ev.name) });
                try obj.put(arena, "message", .{ .string = try arena.dupe(u8, ev.message) });
                let inner = PendingAnnotations {};
                let has_inner = false;
                if (st := ev.stack) {
                    if (_.isErrorPropAllowed("stack")) try obj.put(arena, "stack", .{ .string = try arena.dupe(u8, st) });
                }
                if (cause_ptr := ev.cause) {
                    let child_ann: (*PendingNode)? = null;
                    try obj.put(arena, "cause", try _.walkValue(arena, cause_ptr.*, &child_ann));
                    if (ca := child_ann) { has_inner = true; try _.appendPending(arena, &inner, "cause", ca); }
                }
                for (entry of ev.extra) {
                    if (_.isErrorPropAllowed(entry.key)) {
                        if (isForbiddenKey(entry.key)) return SuperJSONError.PrototypePollution;
                        let child_ann: (*PendingNode)? = null;
                        try obj.put(arena, try arena.dupe(u8, entry.key), try _.walkValue(arena, entry.val, &child_ann));
                        if (ca := child_ann) { has_inner = true; try _.appendPending(arena, &inner, entry.key, ca); }
                    }
                }
                try setContainerAnn(arena, out_ann, .{ .string = "Error" }, inner, has_inner);
                return .{ .object = obj };
            },
            .set_val => |items| {
                let arr = std.json.Array.init(arena);
                let inner = PendingAnnotations {};
                let has_inner = false;
                for (i of 0..items.len) {
                    let child_ann: (*PendingNode)? = null;
                    try arr.append(try _.walkValue(arena, items[i], &child_ann));
                    if (ca := child_ann) {
                        has_inner = true;
                        try _.appendPending(arena, &inner, try std.fmt.allocPrint(arena, "{d}", .{ i }), ca);
                    }
                }
                try setContainerAnn(arena, out_ann, .{ .string = "set" }, inner, has_inner);
                return .{ .array = arr };
            },
            .map_val => |entries| {
                let arr = std.json.Array.init(arena);
                let inner = PendingAnnotations {};
                let has_inner = false;
                for (i of 0..entries.len) {
                    let pair = std.json.Array.init(arena);
                    let key_ann: (*PendingNode)? = null;
                    let val_ann: (*PendingNode)? = null;
                    try pair.append(try _.walkValue(arena, entries[i].key, &key_ann));
                    try pair.append(try _.walkValue(arena, entries[i].val, &val_ann));
                    try arr.append(.{ .array = pair });
                    if (ka := key_ann) {
                        has_inner = true;
                        try _.appendPendingRaw(arena, &inner, try std.fmt.allocPrint(arena, "{d}.0", .{ i }), ka);
                    }
                    if (va := val_ann) {
                        has_inner = true;
                        try _.appendPendingRaw(arena, &inner, try std.fmt.allocPrint(arena, "{d}.1", .{ i }), va);
                    }
                }
                try setContainerAnn(arena, out_ann, .{ .string = "map" }, inner, has_inner);
                return .{ .array = arr };
            },
            .array_val => |items| {
                let arr = std.json.Array.init(arena);
                let inner = PendingAnnotations {};
                let has_inner = false;
                for (i of 0..items.len) {
                    let child_ann: (*PendingNode)? = null;
                    try arr.append(try _.walkValue(arena, items[i], &child_ann));
                    if (ca := child_ann) {
                        has_inner = true;
                        try _.appendPending(arena, &inner, try std.fmt.allocPrint(arena, "{d}", .{ i }), ca);
                    }
                }
                if (has_inner) {
                    let node = try arena.create(PendingNode);
                    node.* = .{ .pending = inner };
                    out_ann.* = node;
                }
                return .{ .array = arr };
            },
            .object_val => |entries| {
                let obj = std.json.ObjectMap.empty;
                let inner = PendingAnnotations {};
                let has_inner = false;
                for (entry of entries) {
                    if (isForbiddenKey(entry.key)) return SuperJSONError.PrototypePollution;
                    let child_ann: (*PendingNode)? = null;
                    try obj.put(arena, try arena.dupe(u8, entry.key), try _.walkValue(arena, entry.val, &child_ann));
                    if (ca := child_ann) { has_inner = true; try _.appendPending(arena, &inner, entry.key, ca); }
                }
                if (has_inner) {
                    let node = try arena.create(PendingNode);
                    node.* = .{ .pending = inner };
                    out_ann.* = node;
                }
                return .{ .object = obj };
            },
            .class_val => |cls| {
                const reg = _.class_registry.get(cls.class_name) orelse return SuperJSONError.UnknownClass;
                let obj = std.json.ObjectMap.empty;
                let inner = PendingAnnotations {};
                let has_inner = false;
                for (entry of cls.fields) {
                    if (isForbiddenKey(entry.key)) return SuperJSONError.PrototypePollution;
                    if (allowed := reg.allowed_props) {
                        let ok = false;
                        for (ap of allowed) { if (std.mem.eql(u8, ap, entry.key)) { ok = true; break; } }
                        if (!ok) continue;
                    }
                    let child_ann: (*PendingNode)? = null;
                    try obj.put(arena, try arena.dupe(u8, entry.key), try _.walkValue(arena, entry.val, &child_ann));
                    if (ca := child_ann) { has_inner = true; try _.appendPending(arena, &inner, entry.key, ca); }
                }
                try setContainerAnn(arena, out_ann, try makeCompositeTag(arena, "class", reg.identifier), inner, has_inner);
                return .{ .object = obj };
            },
            .custom_val => |cv| {
                const tr = _.findCustomByName(cv.type_name) orelse return SuperJSONError.UnknownCustomTransformer;
                const payload_json = try tr.serialize_fn(arena, cv.payload.*);
                try setCompositeLeaf(arena, out_ann, "custom", tr.name);
                return payload_json;
            },
        }
    }

    fn appendPendingRaw(
        arena: std.mem.Allocator,
        inner: *PendingAnnotations,
        key: []const u8,
        child: *PendingNode,
    ): !void {
        switch (child.*) {
            .pending => {
                const prefixed = try std.fmt.allocPrint(arena, "{s}.", .{ key });
                try inner.rest.append(arena, PendingEntry { key: prefixed, child: child });
            },
            .leaf => {
                try inner.rest.append(arena, PendingEntry { key: key, child: child });
            },
        }
    }

    fn appendPending(
        arena: std.mem.Allocator,
        inner: *PendingAnnotations,
        raw_key: []const u8,
        child: *PendingNode,
    ): !void {
        const escaped = try escapeKey(arena, raw_key);
        switch (child.*) {
            .pending => {
                const prefixed = try std.fmt.allocPrint(arena, "{s}.", .{ escaped });
                try inner.rest.append(arena, PendingEntry { key: prefixed, child: child });
            },
            .leaf => {
                if (isArrayIndex(escaped)) {
                    try inner.indices.append(arena, PendingEntry { key: escaped, child: child });
                } else {
                    try inner.rest.append(arena, PendingEntry { key: escaped, child: child });
                }
            },
        }
    }

    /// Serialize a `SuperValue` into `{ json, meta }` (`SerializedPayload`).
    pub fn serialize(val: SuperValue): !SerializedPayload {
        let arena = std.heap.ArenaAllocator.init(_.allocator);
        errdefer arena.deinit();
        const a = arena.allocator();

        let root_ann: (*PendingNode)? = null;
        const json_val = try _.walkValue(a, val, &root_ann);

        let meta_val: std.json.Value? = null;
        if (ann := root_ann) {
            let values_json: std.json.Value = switch (ann.*) {
                .leaf => |jv| jv,
                .pending => |p| blk: {
                    let mat = std.json.ObjectMap.empty;
                    try materializePending(a, p, "", &mat);
                    break :blk .{ .object = mat };
                },
            };
            let meta_obj = std.json.ObjectMap.empty;
            try meta_obj.put(a, "values", values_json);
            try meta_obj.put(a, "v", .{ .integer = 1 });
            meta_val = .{ .object = meta_obj };
        }

        return SerializedPayload {
            json: json_val,
            meta: meta_val,
            arena: arena,
        };
    }

    /// Serialize a `SuperValue` directly into a compact JSON string.
    pub fn stringify(val: SuperValue): ![]u8 {
        let payload = try _.serialize(val);
        defer payload.deinit();
        return try payload.toJsonString(_.allocator);
    }

    /// Untransform a single value according to a SuperJSON type annotation (`"Date"`, `["typed-array", "Uint8Array"]`, etc.).
    fn untransformValue(
        arena: std.mem.Allocator,
        val: SuperValue,
        ann_type: std.json.Value,
    ): !SuperValue {
        switch (ann_type) {
            .string => |tag| {
                if (std.mem.eql(u8, tag, "undefined")) return .undefined_val;
                if (std.mem.eql(u8, tag, "bigint")) return if (val == .string_val) .{ .bigint_val = try arena.dupe(u8, val.string_val) } else SuperJSONError.InvalidPayload;
                if (std.mem.eql(u8, tag, "Date")) return if (val == .string_val) .{ .date_val = try parseISOString(val.string_val) } else SuperJSONError.InvalidDate;
                if (std.mem.eql(u8, tag, "URL")) return if (val == .string_val) .{ .url_val = try arena.dupe(u8, val.string_val) } else SuperJSONError.InvalidPayload;
                if (std.mem.eql(u8, tag, "regexp")) {
                    const s = if (val == .string_val) val.string_val else return SuperJSONError.InvalidRegExp;
                    if (s.len < 2 or s[0] != '/') return SuperJSONError.InvalidRegExp;
                    const last_slash = std.mem.lastIndexOfScalar(u8, s, '/') orelse return SuperJSONError.InvalidRegExp;
                    if (last_slash == 0) return SuperJSONError.InvalidRegExp;
                    return .{ .regexp_val = RegExpValue { pattern: try arena.dupe(u8, s[1..last_slash]), flags: try arena.dupe(u8, s[(last_slash + 1)..]) } };
                }
                if (std.mem.eql(u8, tag, "number")) {
                    return switch (val) {
                        .string_val => |s| .{ .float_val = parseSpecialFloat(.{ .string = s }) },
                        .float_val => |f| .{ .float_val = f },
                        .int_val => |n| .{ .float_val = @floatFromInt(n) },
                        else => SuperJSONError.InvalidPayload,
                    };
                }
                if (std.mem.eql(u8, tag, "set")) return if (val == .array_val) .{ .set_val = val.array_val } else SuperJSONError.InvalidPayload;
                if (std.mem.eql(u8, tag, "map")) {
                    const pairs = if (val == .array_val) val.array_val else return SuperJSONError.InvalidPayload;
                    let entries = try arena.alloc(MapEntry, pairs.len);
                    for (i of 0..pairs.len) {
                        const pair = if (pairs[i] == .array_val) pairs[i].array_val else return SuperJSONError.InvalidPayload;
                        if (pair.len < 2) return SuperJSONError.InvalidPayload;
                        entries[i] = MapEntry { key: pair[0], val: pair[1] };
                    }
                    return .{ .map_val = entries };
                }
                if (std.mem.eql(u8, tag, "Error")) {
                    const fields = if (val == .object_val) val.object_val else return SuperJSONError.InvalidPayload;
                    let name: []const u8 = "Error";
                    let message: []const u8 = "";
                    let stack: ([]const u8)? = null;
                    let cause: (*SuperValue)? = null;
                    let extra: std.ArrayListUnmanaged(ObjectEntry) = .empty;
                    for (entry of fields) {
                        if (std.mem.eql(u8, entry.key, "name") and entry.val == .string_val) { name = entry.val.string_val; }
                        else if (std.mem.eql(u8, entry.key, "message") and entry.val == .string_val) { message = entry.val.string_val; }
                        else if (std.mem.eql(u8, entry.key, "stack") and entry.val == .string_val) { stack = entry.val.string_val; }
                        else if (std.mem.eql(u8, entry.key, "cause")) { let cptr = try arena.create(SuperValue); cptr.* = entry.val; cause = cptr; }
                        else { try extra.append(arena, entry); }
                    }
                    return .{ .error_val = ErrorValue { name: name, message: message, stack: stack, cause: cause, extra: try extra.toOwnedSlice(arena) } };
                }
                return SuperJSONError.UnknownTransformation;
            },
            .array => |arr| {
                if (arr.items.len < 2 or arr.items[0] != .string or arr.items[1] != .string) return SuperJSONError.UnknownTransformation;
                const kind = arr.items[0].string;
                const arg = arr.items[1].string;
                if (std.mem.eql(u8, kind, "symbol")) {
                    const desc = _.symbol_registry.getByKey(arg) orelse return SuperJSONError.UnknownSymbol;
                    return .{ .symbol_val = try arena.dupe(u8, desc) };
                }
                if (std.mem.eql(u8, kind, "typed-array")) {
                    const ta_kind = TypedArrayKind.parseName(arg) orelse return SuperJSONError.UnknownTypedArray;
                    const items = if (val == .array_val) val.array_val else return SuperJSONError.InvalidPayload;
                    if (ta_kind.isBigInt()) {
                        let bis = try arena.alloc([]const u8, items.len);
                        for (i of 0..items.len) {
                            bis[i] = switch (items[i]) {
                                .string_val => |s| try arena.dupe(u8, s),
                                .int_val => |n| try std.fmt.allocPrint(arena, "{d}", .{ n }),
                                else => return SuperJSONError.InvalidPayload,
                            };
                        }
                        return .{ .typed_array_val = TypedArrayValue { kind: ta_kind, bigints: bis } };
                    }
                    let nums = try arena.alloc(f64, items.len);
                    for (i of 0..items.len) {
                        nums[i] = switch (items[i]) {
                            .float_val => |f| f,
                            .int_val => |n| @floatFromInt(n),
                            .string_val => |s| parseSpecialFloat(.{ .string = s }),
                            else => return SuperJSONError.InvalidPayload,
                        };
                    }
                    return .{ .typed_array_val = TypedArrayValue { kind: ta_kind, numbers: nums } };
                }
                if (std.mem.eql(u8, kind, "class")) {
                    const cls_name = _.findClassByIdentifier(arg) orelse return SuperJSONError.UnknownClass;
                    const fields = if (val == .object_val) val.object_val else return SuperJSONError.InvalidPayload;
                    return .{ .class_val = ClassInstance { class_name: cls_name, fields: fields } };
                }
                if (std.mem.eql(u8, kind, "custom")) {
                    const tr = _.findCustomByName(arg) orelse return SuperJSONError.UnknownCustomTransformer;
                    return try tr.deserialize_fn(arena, try superToSimpleJson(arena, val));
                }
                return SuperJSONError.UnknownTransformation;
            },
            else => return SuperJSONError.UnknownTransformation,
        }
    }

    /// Recursively apply SuperJSON value annotations to `root` at `path`.
    fn applyAnnotationsAt(
        arena: std.mem.Allocator,
        root: *SuperValue,
        path: []const []const u8,
        tree: std.json.Value,
        legacy_paths: bool,
    ): !void {
        const children: std.json.ObjectMap? = switch (tree) {
            .object => |obj| obj,
            .array => |arr| if (arr.items.len >= 2 and arr.items[1] == .object) arr.items[1].object else null,
            else => null,
        };

        if (ch := children) {
            let it = ch.iterator();
            while (kv := it.next()) {
                const sub_segs = try parsePath(arena, kv.key_ptr.*, legacy_paths);
                try validatePath(sub_segs);
                let full_path = try arena.alloc([]const u8, path.len + sub_segs.len);
                for (i of 0..path.len) full_path[i] = path[i];
                for (i of 0..sub_segs.len) full_path[path.len + i] = sub_segs[i];
                try _.applyAnnotationsAt(arena, root, full_path, kv.value_ptr.*, legacy_paths);
            }
        }

        if (tree == .array and tree.array.items.len >= 1) {
            try _.transformAtPath(arena, root, path, tree.array.items[0]);
        }
    }

    fn transformAtPath(
        arena: std.mem.Allocator,
        node: *SuperValue,
        path: []const []const u8,
        ann_type: std.json.Value,
    ): !void {
        try validatePath(path);
        if (path.len == 0) {
            node.* = try _.untransformValue(arena, node.*, ann_type);
            return;
        }
        const seg = path[0];
        const rest = path[1..];
        switch (node.*) {
            .array_val => |items| {
                const idx = std.fmt.parseInt(usize, seg, 10) catch return SuperJSONError.IndexOutOfBounds;
                if (idx >= items.len) return SuperJSONError.IndexOutOfBounds;
                let mutable = try arena.dupe(SuperValue, items);
                try _.transformAtPath(arena, &mutable[idx], rest, ann_type);
                node.* = .{ .array_val = mutable };
            },
            .set_val => |items| {
                const idx = std.fmt.parseInt(usize, seg, 10) catch return SuperJSONError.IndexOutOfBounds;
                if (idx >= items.len) return SuperJSONError.IndexOutOfBounds;
                let mutable = try arena.dupe(SuperValue, items);
                try _.transformAtPath(arena, &mutable[idx], rest, ann_type);
                node.* = .{ .set_val = mutable };
            },
            .map_val => |entries| {
                if (rest.len == 0) return SuperJSONError.InvalidPath;
                const row = std.fmt.parseInt(usize, seg, 10) catch return SuperJSONError.IndexOutOfBounds;
                const col = std.fmt.parseInt(usize, rest[0], 10) catch return SuperJSONError.InvalidPath;
                if (row >= entries.len) return SuperJSONError.IndexOutOfBounds;
                let mutable = try arena.dupe(MapEntry, entries);
                if (col == 0) {
                    try _.transformAtPath(arena, &mutable[row].key, rest[1..], ann_type);
                } else {
                    try _.transformAtPath(arena, &mutable[row].val, rest[1..], ann_type);
                }
                node.* = .{ .map_val = mutable };
            },
            .object_val => |entries| {
                let mutable = try arena.dupe(ObjectEntry, entries);
                for (i of 0..mutable.len) {
                    if (std.mem.eql(u8, mutable[i].key, seg)) {
                        try _.transformAtPath(arena, &mutable[i].val, rest, ann_type);
                        node.* = .{ .object_val = mutable };
                        return;
                    }
                }
                return SuperJSONError.InvalidPath;
            },
            .class_val => |cls| {
                let mutable = try arena.dupe(ObjectEntry, cls.fields);
                for (i of 0..mutable.len) {
                    if (std.mem.eql(u8, mutable[i].key, seg)) {
                        try _.transformAtPath(arena, &mutable[i].val, rest, ann_type);
                        node.* = .{ .class_val = ClassInstance { class_name: cls.class_name, fields: mutable } };
                        return;
                    }
                }
                return SuperJSONError.InvalidPath;
            },
            else => return SuperJSONError.InvalidPath,
        }
    }

    /// Deserialize a `{ "json": ..., "meta": ... }` `std.json.Value` into a `ParsedSuperValue`.
    pub fn deserialize(payload: std.json.Value): !ParsedSuperValue {
        if (payload != .object) return SuperJSONError.InvalidPayload;
        const json_field = payload.object.get("json") orelse return SuperJSONError.InvalidPayload;

        let arena = std.heap.ArenaAllocator.init(_.allocator);
        errdefer arena.deinit();
        const a = arena.allocator();

        let result = try superFromJson(a, json_field);

        if (meta_field := payload.object.get("meta")) {
            if (meta_field == .object) {
                let version: i64 = 0;
                if (v := meta_field.object.get("v")) {
                    if (v == .integer) version = v.integer;
                }
                const legacy_paths = version < 1;
                if (values_ann := meta_field.object.get("values")) {
                    try _.applyAnnotationsAt(a, &result, &.{}, values_ann, legacy_paths);
                }
            }
        }

        return ParsedSuperValue {
            value: result,
            arena: arena,
        };
    }

    /// Parse a SuperJSON string (`{"json":...,"meta":...}`) into a `ParsedSuperValue`.
    pub fn parse(input: []const u8): !ParsedSuperValue {
        const parsed = std.json.parseFromSlice(std.json.Value, _.allocator, input, .{}) catch {
            return SuperJSONError.InvalidPayload;
        };
        defer parsed.deinit();
        return try _.deserialize(parsed.value);
    }
}

fn superToSimpleJson(arena: std.mem.Allocator, val: SuperValue): !std.json.Value {
    return switch (val) {
        .null_val, .undefined_val => .null,
        .bool_val => |b| .{ .bool = b },
        .int_val => |n| .{ .integer = n },
        .float_val => |f| .{ .float = f },
        .string_val, .bigint_val, .url_val, .symbol_val => |s| .{ .string = s },
        .array_val => |items| {
            let arr = std.json.Array.init(arena);
            for (it of items) try arr.append(try superToSimpleJson(arena, it));
            return .{ .array = arr };
        },
        .object_val => |entries| {
            let obj = std.json.ObjectMap.empty;
            for (e of entries) try obj.put(arena, e.key, try superToSimpleJson(arena, e.val));
            return .{ .object = obj };
        },
        else => .null,
    };
}

/// Top-level convenience: stringify a `SuperValue` with default `SuperJSON` settings.
pub fn stringify(allocator: std.mem.Allocator, val: SuperValue): ![]u8 {
    let sj = SuperJSON.init(allocator, SuperJSONOptions.default());
    defer sj.deinit();
    return try sj.stringify(val);
}

/// Top-level convenience: parse a SuperJSON string with default `SuperJSON` settings.
pub fn parse(allocator: std.mem.Allocator, input: []const u8): !ParsedSuperValue {
    let sj = SuperJSON.init(allocator, SuperJSONOptions.default());
    defer sj.deinit();
    return try sj.parse(input);
}
