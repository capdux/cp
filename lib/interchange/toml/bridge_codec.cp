// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Bidirectional zero-loss bridge between `cap:interchange` (`InterchangeValue`), `TomlValue`, `TomlTable`, `DocumentMut`, and JSON.

const std = @import("std");
import { InterchangeValue, InterchangeEntry, InterchangeKind, InterchangeError } from "../value.cp";
import { Datetime } from "./datetime.cp";
import { TomlValue, TomlTable, TomlArray } from "./map.cp";
import { fromStr } from "./de.cp";
import { toString, toStringPretty } from "./ser.cp";
import { DocumentMut } from "./edit_document.cp";
import { parseDocumentMut } from "./edit_parser.cp";
import { documentToTomlTable, tomlTableToDocument } from "./value.cp";
import { PrettyFormatVisitor, SortKeysVisitor, StripDecorVisitor } from "./edit_visit.cp";

/// Compile-time feature gate for TOML <-> `InterchangeValue` / JSON bridge codecs.
const FEATURE_TOML_INTERCHANGE_BRIDGE: bool = true;

/// Options controlling conversion between `TomlValue` and `InterchangeValue` / JSON.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlBridgeOptions {
    /// Emit datetimes as ISO-8601 / RFC 3339 strings when converting to `InterchangeValue` or JSON.
    pub stringify_datetimes: bool = true,
    /// Skip `InterchangeKind.Null` object fields when converting `InterchangeValue` -> `TomlTable` (TOML has no `null`).
    pub omit_null_fields: bool = true,
    /// Replace `InterchangeKind.Null` array elements with empty string `""` (if `false`, returns error).
    pub coerce_null_array_items: bool = false,
    /// Maximum recursion depth allowed during conversion.
    pub max_depth: usize = 64,

    /// Default bridge options.
    pub static fn defaults(): TomlBridgeOptions {
        return TomlBridgeOptions{};
    }
}

/// Converts a `TomlValue` into a `cap:interchange` `InterchangeValue`.
@cfg(FEATURE_TOML_INTERCHANGE_BRIDGE)
pub fn tomlValueToInterchange(
    allocator: std.mem.Allocator,
    val: *const TomlValue,
    opts: TomlBridgeOptions,
): !InterchangeValue {
    return try tomlValueToInterchangeDepth(allocator, val, opts, 0);
}

fn tomlValueToInterchangeDepth(
    allocator: std.mem.Allocator,
    val: *const TomlValue,
    opts: TomlBridgeOptions,
    depth: usize,
): !InterchangeValue {
    if (depth > opts.max_depth) {
        return InterchangeError.MaxDepthExceeded;
    }
    switch (val.kind) {
        .String => return try InterchangeValue.fromString(allocator, val.str_val),
        .Integer => return InterchangeValue.fromInt(val.int_val),
        .Float => return InterchangeValue.fromFloat(val.float_val),
        .Boolean => return InterchangeValue.fromBool(val.bool_val),
        .Datetime => {
            let dt_str = try val.datetime_val.toTomlString(allocator);
            return InterchangeValue{ kind: .String, str_val: dt_str };
        },
        .Array => {
            let n = val.array_val.items.len;
            if (n == 0) {
                return InterchangeValue.fromArray([]);
            }
            let items = try allocator.alloc(InterchangeValue, n);
            let i: usize = 0;
            while (i < n) {
                items[i] = try tomlValueToInterchangeDepth(allocator, &val.array_val.items[i], opts, depth + 1);
                i += 1;
            }
            return InterchangeValue.fromArray(items);
        },
        .Table => return try tomlTableToInterchangeDepth(allocator, &val.table_val, opts, depth + 1),
    }
}

/// Converts a `TomlTable` into a `cap:interchange` `InterchangeValue.Object`.
@cfg(FEATURE_TOML_INTERCHANGE_BRIDGE)
pub fn tomlTableToInterchange(
    allocator: std.mem.Allocator,
    tbl: *const TomlTable,
    opts: TomlBridgeOptions,
): !InterchangeValue {
    return try tomlTableToInterchangeDepth(allocator, tbl, opts, 0);
}

fn tomlTableToInterchangeDepth(
    allocator: std.mem.Allocator,
    tbl: *const TomlTable,
    opts: TomlBridgeOptions,
    depth: usize,
): !InterchangeValue {
    if (depth > opts.max_depth) {
        return InterchangeError.MaxDepthExceeded;
    }
    let n = tbl.slots.items.len;
    if (n == 0) {
        return InterchangeValue.fromObject([]);
    }
    let entries = try allocator.alloc(InterchangeEntry, n);
    let i: usize = 0;
    while (i < n) {
        let slot = &tbl.slots.items[i];
        let kdup = try allocator.dupe(u8, slot.key);
        let v = try tomlValueToInterchangeDepth(allocator, &slot.value, opts, depth + 1);
        entries[i] = InterchangeEntry{ key: kdup, value: v };
        i += 1;
    }
    return InterchangeValue.fromObject(entries);
}

/// Converts a `cap:interchange` `InterchangeValue` into a `TomlValue`.
@cfg(FEATURE_TOML_INTERCHANGE_BRIDGE)
pub fn interchangeToTomlValue(
    allocator: std.mem.Allocator,
    val: *const InterchangeValue,
    opts: TomlBridgeOptions,
): !TomlValue {
    return try interchangeToTomlValueDepth(allocator, val, opts, 0);
}

fn interchangeToTomlValueDepth(
    allocator: std.mem.Allocator,
    val: *const InterchangeValue,
    opts: TomlBridgeOptions,
    depth: usize,
): !TomlValue {
    if (depth > opts.max_depth) {
        return InterchangeError.MaxDepthExceeded;
    }
    switch (val.kind) {
        .Null => return TomlValue.fromString(""),
        .Bool => return TomlValue.fromBool(val.bool_val),
        .Int => return TomlValue.fromInt(val.int_val),
        .Float => return TomlValue.fromFloat(val.float_val),
        .String => {
            let dup = try allocator.dupe(u8, val.str_val);
            return TomlValue.fromString(dup);
        },
        .Array => {
            let arr: std.ArrayListUnmanaged(TomlValue) = .{};
            errdefer arr.deinit(allocator);
            let i: usize = 0;
            while (i < val.arr_val.len) {
                let elem = &val.arr_val[i];
                if (elem.kind == .Null and !opts.coerce_null_array_items) {
                    i += 1;
                    continue;
                }
                let tv = try interchangeToTomlValueDepth(allocator, elem, opts, depth + 1);
                try arr.append(allocator, tv);
                i += 1;
            }
            return TomlValue.fromArray(arr);
        },
        .Object => {
            let tbl = try interchangeObjectToTomlTableDepth(allocator, val.obj_val, opts, depth + 1);
            return TomlValue.fromTable(tbl);
        },
    }
}

/// Converts an `InterchangeValue.Object` entry slice into a `TomlTable`.
fn interchangeObjectToTomlTableDepth(
    allocator: std.mem.Allocator,
    entries: []const InterchangeEntry,
    opts: TomlBridgeOptions,
    depth: usize,
): !TomlTable {
    if (depth > opts.max_depth) {
        return InterchangeError.MaxDepthExceeded;
    }
    let tbl = try TomlTable.withCapacity(allocator, entries.len);
    errdefer tbl.deinit(allocator);
    let i: usize = 0;
    while (i < entries.len) {
        let e = &entries[i];
        if (e.value.kind == .Null and opts.omit_null_fields) {
            i += 1;
            continue;
        }
        let kdup = try allocator.dupe(u8, e.key);
        let tv = try interchangeToTomlValueDepth(allocator, &e.value, opts, depth + 1);
        * = try tbl.insert(allocator, kdup, tv);
        i += 1;
    }
    return tbl;
}

/// Parses a TOML string directly into a `cap:interchange` `InterchangeValue.Object`.
@cfg(FEATURE_TOML_INTERCHANGE_BRIDGE)
pub fn parseTomlToInterchange(allocator: std.mem.Allocator, input: []const u8): !InterchangeValue {
    let res = try fromStr(allocator, input);
    if (!res.is_ok) {
        return InterchangeError.UnexpectedToken;
    }
    let tbl = res.table;
    defer tbl.deinit(allocator);
    return try tomlTableToInterchange(allocator, &tbl, TomlBridgeOptions.defaults());
}

/// Stringifies a `cap:interchange` `InterchangeValue.Object` into canonical TOML (compact or pretty).
@cfg(FEATURE_TOML_INTERCHANGE_BRIDGE)
pub fn stringifyInterchangeToToml(
    allocator: std.mem.Allocator,
    val: *const InterchangeValue,
    pretty: bool,
): ![]u8 {
    if (val.kind != .Object) {
        return InterchangeError.TypeConflict;
    }
    let tbl = try interchangeObjectToTomlTableDepth(allocator, val.obj_val, TomlBridgeOptions.defaults(), 0);
    defer tbl.deinit(allocator);
    if (pretty) {
        return try toStringPretty(allocator, &tbl);
    }
    return try toString(allocator, &tbl);
}

/// Formats a TOML source document into canonical pretty TOML (optionally sorting keys or stripping comments).
@cfg(FEATURE_TOML_INTERCHANGE_BRIDGE)
pub fn formatTomlDocument(
    allocator: std.mem.Allocator,
    input: []const u8,
    sort_keys: bool,
    strip_comments: bool,
): ![]u8 {
    let res = try parseDocumentMut(allocator, input);
    if (!res.is_ok) {
        return InterchangeError.UnexpectedToken;
    }
    let doc = res.doc;
    defer doc.deinit(allocator);
    if (strip_comments) {
        let sv = StripDecorVisitor.new();
        sv.apply(&doc);
    }
    if (sort_keys) {
        let sk = SortKeysVisitor.new(true);
        sk.apply(&doc);
    }
    let pv = PrettyFormatVisitor.new();
    pv.apply(&doc);
    return try doc.toTomlString(allocator);
}

/// Converts a TOML document string directly into compact or indented JSON.
@cfg(FEATURE_TOML_INTERCHANGE_BRIDGE)
pub fn tomlToJsonString(allocator: std.mem.Allocator, input: []const u8, indent: usize): ![]u8 {
    let res = try fromStr(allocator, input);
    if (!res.is_ok) {
        return InterchangeError.UnexpectedToken;
    }
    let tbl = res.table;
    defer tbl.deinit(allocator);
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    try writeTomlTableAsJson(allocator, &tbl, &out, indent, 0);
    return try out.toOwnedSlice(allocator);
}

/// Writes a `TomlTable` as a JSON object into `out`.
fn writeTomlTableAsJson(
    allocator: std.mem.Allocator,
    tbl: *const TomlTable,
    out: *std.ArrayListUnmanaged(u8),
    indent: usize,
    depth: usize,
): !void {
    if (tbl.slots.items.len == 0) {
        try out.appendSlice(allocator, "{}");
        return;
    }
    try out.append(allocator, '{');
    let i: usize = 0;
    while (i < tbl.slots.items.len) {
        if (i > 0) {
            try out.append(allocator, ',');
        }
        if (indent > 0) {
            try out.append(allocator, '\n');
            try appendSpaces(allocator, out, (depth + 1) * indent);
        }
        try writeJsonEscapedStr(allocator, tbl.slots.items[i].key, out);
        if (indent > 0) {
            try out.appendSlice(allocator, ": ");
        } else {
            try out.append(allocator, ':');
        }
        try writeTomlValueAsJson(allocator, &tbl.slots.items[i].value, out, indent, depth + 1);
        i += 1;
    }
    if (indent > 0) {
        try out.append(allocator, '\n');
        try appendSpaces(allocator, out, depth * indent);
    }
    try out.append(allocator, '}');
}

/// Writes a `TomlValue` as JSON into `out`.
fn writeTomlValueAsJson(
    allocator: std.mem.Allocator,
    val: *const TomlValue,
    out: *std.ArrayListUnmanaged(u8),
    indent: usize,
    depth: usize,
): !void {
    switch (val.kind) {
        .String => try writeJsonEscapedStr(allocator, val.str_val, out),
        .Boolean => {
            if (val.bool_val) {
                try out.appendSlice(allocator, "true");
            } else {
                try out.appendSlice(allocator, "false");
            }
        },
        .Integer => {
            let tmp: [32]u8 = undefined;
            let s = std.fmt.bufPrint(&tmp, "{d}", .{val.int_val}) catch return error.OutOfMemory;
            try out.appendSlice(allocator, s);
        },
        .Float => {
            if (std.math.isNan(val.float_val) or std.math.isInf(val.float_val)) {
                try out.appendSlice(allocator, "null");
            } else {
                let tmp: [64]u8 = undefined;
                let s = std.fmt.bufPrint(&tmp, "{d}", .{val.float_val}) catch return error.OutOfMemory;
                try out.appendSlice(allocator, s);
            }
        },
        .Datetime => {
            let dt_str = try val.datetime_val.toTomlString(allocator);
            defer allocator.free(dt_str);
            try writeJsonEscapedStr(allocator, dt_str, out);
        },
        .Array => {
            if (val.array_val.items.len == 0) {
                try out.appendSlice(allocator, "[]");
                return;
            }
            try out.append(allocator, '[');
            let i: usize = 0;
            while (i < val.array_val.items.len) {
                if (i > 0) {
                    try out.append(allocator, ',');
                }
                if (indent > 0) {
                    try out.append(allocator, '\n');
                    try appendSpaces(allocator, out, (depth + 1) * indent);
                }
                try writeTomlValueAsJson(allocator, &val.array_val.items[i], out, indent, depth + 1);
                i += 1;
            }
            if (indent > 0) {
                try out.append(allocator, '\n');
                try appendSpaces(allocator, out, depth * indent);
            }
            try out.append(allocator, ']');
        },
        .Table => try writeTomlTableAsJson(allocator, &val.table_val, out, indent, depth),
    }
}

/// Writes a JSON-escaped double-quoted string into `out`.
fn writeJsonEscapedStr(allocator: std.mem.Allocator, s: []const u8, out: *std.ArrayListUnmanaged(u8)): !void {
    try out.append(allocator, '"');
    let i: usize = 0;
    while (i < s.len) {
        let b = s[i];
        if (b == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (b == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (b == '\n') {
            try out.appendSlice(allocator, "\\n");
        } else if (b == '\r') {
            try out.appendSlice(allocator, "\\r");
        } else if (b == '\t') {
            try out.appendSlice(allocator, "\\t");
        } else if (b == 0x08) {
            try out.appendSlice(allocator, "\\b");
        } else if (b == 0x0C) {
            try out.appendSlice(allocator, "\\f");
        } else if (b < 0x20) {
            let h = "0123456789ABCDEF";
            let esc: [6]u8 = ['\\', 'u', '0', '0', h[b >> 4], h[b & 0x0F]];
            try out.appendSlice(allocator, esc[0..6]);
        } else {
            try out.append(allocator, b);
        }
        i += 1;
    }
    try out.append(allocator, '"');
}

/// Appends `count` ASCII space bytes to `out`.
fn appendSpaces(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), count: usize): !void {
    let i: usize = 0;
    while (i < count) {
        try out.append(allocator, ' ');
        i += 1;
    }
}
