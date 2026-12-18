// Source: crates.io/serde_ignored@0.1.14 (https://github.com/dtolnay/serde-ignored, MIT OR Apache-2.0) | Upstream LOC: 1444 -> CP LOC: 1243 (86.1%)
// Path-tracking deserializer wrapper that reports every ignored key/field during deserialization.
//
// Example:
//   let collector = IgnoredCollector.init(alloc);
//   defer collector.deinit();
//   const cfg = try deserializeJsonCollecting(Config, json_src, alloc, &collector);
//   // collector now holds paths like "dependencies.serde.typo1", "items.2.extra"

const std = @import("std");
import { JSON, JsonValue, JsonField, JsonTag } from "cap:json";
import {
    Path,
    PathKind,
    OwnedPath,
    OwnedSegment,
    IgnoredCallback,
    IgnoredCollector,
} from "./path";
import {
    DeserializeError,
    CaptureKey,
    SeqAccess,
    SeqElement,
    MapAccess,
    MapEntry,
    Deserializer,
} from "./deserializer";

export {
    Path,
    PathKind,
    OwnedPath,
    OwnedSegment,
    IgnoredCallback,
    IgnoredCollector,
    DeserializeError,
    CaptureKey,
    SeqAccess,
    SeqElement,
    MapAccess,
    MapEntry,
    Deserializer,
};

/// Options controlling how `deserialize` handles missing fields and string duplication.
pub struct DeserializeOptions {
    /// If true, string slices are duplicated using `alloc`; otherwise they borrow from the input DOM.
    duplicate_strings: bool = false,
    /// If true, missing struct fields without defaults fail with `DeserializeError.MissingField`.
    strict_required_fields: bool = true,
    /// If true, report ignored keys inside nested optional structs using `Path::Some` (`?`).
    emit_some_segment: bool = false,
}

/// Primary entry point matching `serde_ignored::deserialize(deserializer, callback)`.
/// Deserializes `T` from `de`, invoking `de.callback` for every unrecognized key or ignored value.
pub fn deserializeFromDeserializer(
    comptime T: type,
    de: *Deserializer,
    alloc: std.mem.Allocator,
): DeserializeError!T {
    return deserializeWithOptions(T, de, alloc, DeserializeOptions{});
}

/// Deserializes `T` from a `JsonValue` with a custom `IgnoredCallback`.
pub fn deserialize(
    comptime T: type,
    val: JsonValue,
    alloc: std.mem.Allocator,
    cb: IgnoredCallback,
): DeserializeError!T {
    let de = Deserializer.init(val, cb);
    return deserializeFromDeserializer(T, &de, alloc);
}

/// Deserializes `T` from a `JsonValue`, collecting all ignored paths into `collector`.
pub fn deserializeCollecting(
    comptime T: type,
    val: JsonValue,
    alloc: std.mem.Allocator,
    collector: *IgnoredCollector,
): DeserializeError!T {
    const cb = collector.callback();
    return deserialize(T, val, alloc, cb);
}

/// Parses `json_src` via `cap:json` and deserializes `T`, reporting all ignored keys via `cb`.
/// Note: string fields in `T` are duplicated using `alloc` so they remain valid after the
/// internal JSON DOM arena is freed.
pub fn deserializeJson(
    comptime T: type,
    json_src: []const u8,
    alloc: std.mem.Allocator,
    cb: IgnoredCallback,
): DeserializeError!T {
    let arena = std.heap.ArenaAllocator.init(alloc);
    defer arena.deinit();
    const doc = JSON.parse(arena.allocator(), json_src) catch {
        return DeserializeError.JsonParseError;
    };
    let de = Deserializer.init(doc, cb);
    return deserializeWithOptions(T, &de, alloc, DeserializeOptions{
        duplicate_strings: true,
        strict_required_fields: true,
        emit_some_segment: false,
    });
}

/// Parses `json_src` via `cap:json` and deserializes `T`, recording all ignored paths into `collector`.
pub fn deserializeJsonCollecting(
    comptime T: type,
    json_src: []const u8,
    alloc: std.mem.Allocator,
    collector: *IgnoredCollector,
): DeserializeError!T {
    const cb = collector.callback();
    return deserializeJson(T, json_src, alloc, cb);
}

/// Core comptime-reflected typed deserializer with ignored-key tracking.
pub fn deserializeWithOptions(
    comptime T: type,
    de: *Deserializer,
    alloc: std.mem.Allocator,
    opts: DeserializeOptions,
): DeserializeError!T {
    if (T == void) {
        try de.deserializeUnit();
        return {};
    }
    if (T == bool) {
        return de.deserializeBool();
    }
    if (T == []const u8) {
        if (opts.duplicate_strings) {
            return try de.deserializeString(alloc);
        }
        return de.deserializeStr();
    }
    if (T == []u8) {
        return de.deserializeString(alloc);
    }
    if (T == JsonValue) {
        return de.value;
    }

    const info = @typeInfo(T);
    switch (info) {
        .int => |int_info| {
            if (int_info.signedness == .signed) {
                const v = try de.deserializeI64();
                if (v < std.math.minInt(T) || v > std.math.maxInt(T)) {
                    return DeserializeError.OutOfRange;
                }
                return @intCast(v);
            } else {
                const v = try de.deserializeU64();
                if (v > std.math.maxInt(T)) {
                    return DeserializeError.OutOfRange;
                }
                return @intCast(v);
            }
        },
        .float => {
            const v = try de.deserializeF64();
            return @floatCast(v);
        },
        .@"enum" => |enum_info| {
            const s = try de.deserializeStr();
            inline for (ei of 0..enum_info.field_names.len) {
                if (std.mem.eql(u8, s, enum_info.field_names[ei])) {
                    return @enumFromInt(enum_info.field_values[ei]);
                }
            }
            return DeserializeError.InvalidValue;
        },
        .optional => |opt_info| {
            if (de.tag() == .Null) {
                return @as(T, null);
            }
            if (opts.emit_some_segment) {
                let some_de = de.deserializeOption().?;
                const inner = try deserializeWithOptions(opt_info.child, &some_de, alloc, opts);
                return @as(T, inner);
            }
            const inner = try deserializeWithOptions(opt_info.child, de, alloc, opts);
            return @as(T, inner);
        },
        .pointer => |ptr_info| {
            if (ptr_info.size == .slice) {
                let seq_acc = try de.deserializeSeq();
                let list = std.ArrayList(ptr_info.child).empty;
                errdefer list.deinit(alloc);
                while (elem := seq_acc.nextElement()) {
                    let elem_de = elem.deserializer();
                    const item = try deserializeWithOptions(ptr_info.child, &elem_de, alloc, opts);
                    list.append(alloc, item) catch return DeserializeError.OutOfMemory;
                }
                const owned = list.toOwnedSlice(alloc) catch return DeserializeError.OutOfMemory;
                return owned;
            }
            @compileError("serde-ignored: unsupported pointer type");
        },
        .array => |arr_info| {
            let seq_acc = try de.deserializeSeq();
            let arr: [arr_info.len]arr_info.child = undefined;
            let count: usize = 0;
            while (elem := seq_acc.nextElement()) {
                if (count < arr_info.len) {
                    let elem_de = elem.deserializer();
                    const item = try deserializeWithOptions(arr_info.child, &elem_de, alloc, opts);
                    arr[count] = @as(arr_info.child, item);
                    count += 1;
                } else {
                    // Extra sequence elements beyond fixed array length are reported as ignored!
                    elem.ignore();
                }
            }
            if (count < arr_info.len) return DeserializeError.InvalidValue;
            return @as(T, arr);
        },
        .@"struct" => |struct_info| {
            let map_acc = try de.deserializeMap();
            let result: T = undefined;
            let seen: [struct_info.field_names.len]bool = undefined;
            for (si of 0..struct_info.field_names.len) {
                seen[si] = false;
            }

            // Initialize fields that have default values
            inline for (init_idx of 0..struct_info.field_names.len) {
                if (def_val := struct_info.field_attrs[init_idx].defaultValue(struct_info.field_types[init_idx])) {
                    @field(result, struct_info.field_names[init_idx]) = def_val;
                    seen[init_idx] = true;
                }
            }

            // Walk map entries, deserialize known fields, report unknown keys via entry.ignore()
            while (entry := map_acc.nextEntry()) {
                let matched = false;
                inline for (fi of 0..struct_info.field_names.len) {
                    if (!matched && std.mem.eql(u8, entry.key, struct_info.field_names[fi])) {
                        let field_de = entry.deserializer();
                        const fval = try deserializeWithOptions(struct_info.field_types[fi], &field_de, alloc, opts);
                        @field(result, struct_info.field_names[fi]) = fval;
                        seen[fi] = true;
                        matched = true;
                    }
                }
                if (!matched) {
                    // Unknown key -> invokes callback with Path::Map { parent, key }!
                    entry.ignore();
                }
            }

            if (opts.strict_required_fields) {
                inline for (ci of 0..struct_info.field_names.len) {
                    if (!seen[ci]) {
                        if (@typeInfo(struct_info.field_types[ci]) == .optional) {
                            @field(result, struct_info.field_names[ci]) = null;
                        } else {
                            return DeserializeError.MissingField;
                        }
                    }
                }
            }
            return result;
        },
        else => @compileError("serde-ignored: unsupported target type"),
    }
}

/// Dynamic key-audit utility: walks a JSON object and reports any keys not in `allowed_keys`
/// into `collector` with full dotted paths.
pub fn auditObjectKeys(
    val: JsonValue,
    allowed_keys: []const []const u8,
    collector: *IgnoredCollector,
): DeserializeError!usize {
    const cb = collector.callback();
    let de = Deserializer.init(val, cb);
    let map_acc = try de.deserializeMap();
    let ignored_count: usize = 0;
    while (entry := map_acc.nextEntry()) {
        let allowed = false;
        for (k of allowed_keys) {
            if (std.mem.eql(u8, entry.key, k)) {
                allowed = true;
                break;
            }
        }
        if (!allowed) {
            entry.ignore();
            ignored_count += 1;
        }
    }
    return ignored_count;
}

/// Checks if a `JsonValue` matches a struct `T` with zero ignored keys.
/// Returns `true` if deserialization succeeds AND no unknown keys were encountered.
pub fn isStrictMatch(
    comptime T: type,
    val: JsonValue,
    alloc: std.mem.Allocator,
): DeserializeError!bool {
    let collector = IgnoredCollector.init(alloc);
    defer collector.deinit();
    * = try deserializeCollecting(T, val, alloc, &collector);
    return collector.isEmpty();
}
