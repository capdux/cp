// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of the `toml-test` tagged JSON compliance protocol (`crates/toml/tests/decoder_compliance.rs` & `encoder_compliance.rs`).

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { Datetime, DatetimeKind } from "./datetime.cp";
import { TomlValue, TomlValueKind, TomlTable } from "./map.cp";
import { fromStr } from "./de.cp";

/// Compile-time feature gate for `toml-test` tagged JSON protocol codec.
const FEATURE_TOML_TEST_CODEC: bool = true;

/// Official `toml-test` scalar type tag discriminant.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlTestTag: u8 {
    /// `{"type": "string", "value": "..."}`.
    String = 0,
    /// `{"type": "integer", "value": "..."}`.
    Integer = 1,
    /// `{"type": "float", "value": "..."}`.
    Float = 2,
    /// `{"type": "bool", "value": "true"|"false"}`.
    Bool = 3,
    /// `{"type": "datetime", "value": "..."}` (Offset Date-Time).
    Datetime = 4,
    /// `{"type": "datetime-local", "value": "..."}` (Local Date-Time).
    DatetimeLocal = 5,
    /// `{"type": "date-local", "value": "..."}` (Local Date).
    DateLocal = 6,
    /// `{"type": "time-local", "value": "..."}` (Local Time).
    TimeLocal = 7,

    /// Returns the official `toml-test` type tag string.
    pub fn tagName(): []const u8 {
        switch (_) {
            .String => return "string",
            .Integer => return "integer",
            .Float => return "float",
            .Bool => return "bool",
            .Datetime => return "datetime",
            .DatetimeLocal => return "datetime-local",
            .DateLocal => return "date-local",
            .TimeLocal => return "time-local",
        }
    }

    /// Parses a `toml-test` type tag string into `TomlTestTag`.
    pub static fn fromTagName(tag_str: []const u8): TomlTestTag? {
        if (std.mem.eql(u8, tag_str, "string")) { return .String; }
        if (std.mem.eql(u8, tag_str, "integer")) { return .Integer; }
        if (std.mem.eql(u8, tag_str, "float")) { return .Float; }
        if (std.mem.eql(u8, tag_str, "bool")) { return .Bool; }
        if (std.mem.eql(u8, tag_str, "datetime")) { return .Datetime; }
        if (std.mem.eql(u8, tag_str, "datetime-local")) { return .DatetimeLocal; }
        if (std.mem.eql(u8, tag_str, "date-local")) { return .DateLocal; }
        if (std.mem.eql(u8, tag_str, "time-local")) { return .TimeLocal; }
        return null;
    }
}

/// Classifies a `Datetime` into its exact `toml-test` tag (`datetime`, `datetime-local`, `date-local`, `time-local`).
pub fn datetimeToTestTag(dt: Datetime): TomlTestTag {
    switch (dt.kind()) {
        .OffsetDateTime => return .Datetime,
        .LocalDateTime => return .DatetimeLocal,
        .LocalDate => return .DateLocal,
        .LocalTime => return .TimeLocal,
        .Invalid => return .Datetime,
    }
}

/// Encodes a `TomlTable` into the official `toml-test` tagged JSON representation.
@cfg(FEATURE_TOML_TEST_CODEC)
pub fn encodeTomlTestJson(allocator: std.mem.Allocator, table: *const TomlTable): ![]u8 {
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();
    try writeTestTableJson(allocator, table, &out);
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

/// Parses a TOML document string and encodes it directly into `toml-test` tagged JSON.
@cfg(FEATURE_TOML_TEST_CODEC)
pub fn tomlStrToTestJson(allocator: std.mem.Allocator, input: []const u8): !([]u8)? {
    let res = try fromStr(allocator, input);
    if (!res.is_ok) {
        return null;
    }
    let tbl = res.table;
    defer tbl.deinit(allocator);
    return try encodeTomlTestJson(allocator, &tbl);
}

fn writeTestTableJson(
    allocator: std.mem.Allocator,
    table: *const TomlTable,
    out: *OwnedBytes,
): !void {
    out.appendByte('{') catch return error.OutOfMemory;
    let i: usize = 0;
    while (i < table.slots.items.len) {
        if (i > 0) {
            out.appendByte(',') catch return error.OutOfMemory;
        }
        let slot = &table.slots.items[i];
        try writeTaggedJsonStr(allocator, slot.key, out);
        out.appendByte(':') catch return error.OutOfMemory;
        try writeTestValueJson(allocator, &slot.value, out);
        i += 1;
    }
    out.appendByte('}') catch return error.OutOfMemory;
}

fn writeTestValueJson(
    allocator: std.mem.Allocator,
    val: *const TomlValue,
    out: *OwnedBytes,
): !void {
    switch (val.kind) {
        .String => try writeTaggedPair(allocator, TomlTestTag.String.tagName(), val.str_val, out),
        .Boolean => {
            let s: []const u8 = if (val.bool_val) { "true" } else { "false" };
            try writeTaggedPair(allocator, TomlTestTag.Bool.tagName(), s, out);
        },
        .Integer => {
            let tmp: [32]u8 = undefined;
            let s = std.fmt.bufPrint(&tmp, "{d}", .{val.int_val}) catch return error.OutOfMemory;
            try writeTaggedPair(allocator, TomlTestTag.Integer.tagName(), s, out);
        },
        .Float => {
            if (std.math.isNan(val.float_val)) {
                try writeTaggedPair(allocator, TomlTestTag.Float.tagName(), "nan", out);
            } else if (std.math.isInf(val.float_val)) {
                let s: []const u8 = if (std.math.signbit(val.float_val)) { "-inf" } else { "inf" };
                try writeTaggedPair(allocator, TomlTestTag.Float.tagName(), s, out);
            } else {
                let tmp: [64]u8 = undefined;
                let s = std.fmt.bufPrint(&tmp, "{d}", .{val.float_val}) catch return error.OutOfMemory;
                try writeTaggedPair(allocator, TomlTestTag.Float.tagName(), s, out);
            }
        },
        .Datetime => {
            let tag = datetimeToTestTag(val.datetime_val);
            let s = try val.datetime_val.toTomlString(allocator);
            defer {
                unsafe {
                    allocator.free(s);
                }
            }
            try writeTaggedPair(allocator, tag.tagName(), s, out);
        },
        .Array => {
            out.appendByte('[') catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < val.array_val.items.len) {
                if (i > 0) {
                    out.appendByte(',') catch return error.OutOfMemory;
                }
                try writeTestValueJson(allocator, &val.array_val.items[i], out);
                i += 1;
            }
            out.appendByte(']') catch return error.OutOfMemory;
        },
        .Table => try writeTestTableJson(allocator, &val.table_val, out),
    }
}

fn writeTaggedPair(
    allocator: std.mem.Allocator,
    tag: []const u8,
    value_str: []const u8,
    out: *OwnedBytes,
): !void {
    out.appendSlice("{\"type\":") catch return error.OutOfMemory;
    try writeTaggedJsonStr(allocator, tag, out);
    out.appendSlice(",\"value\":") catch return error.OutOfMemory;
    try writeTaggedJsonStr(allocator, value_str, out);
    out.appendByte('}') catch return error.OutOfMemory;
}

fn writeTaggedJsonStr(allocator: std.mem.Allocator, s: []const u8, out: *OwnedBytes): !void {
    out.appendByte('"') catch return error.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        let b = s[i];
        if (b == '"') {
            out.appendSlice("\\\"") catch return error.OutOfMemory;
        } else if (b == '\\') {
            out.appendSlice("\\\\") catch return error.OutOfMemory;
        } else if (b == '\n') {
            out.appendSlice("\\n") catch return error.OutOfMemory;
        } else if (b == '\r') {
            out.appendSlice("\\r") catch return error.OutOfMemory;
        } else if (b == '\t') {
            out.appendSlice("\\t") catch return error.OutOfMemory;
        } else if (b == 0x08) {
            out.appendSlice("\\b") catch return error.OutOfMemory;
        } else if (b == 0x0C) {
            out.appendSlice("\\f") catch return error.OutOfMemory;
        } else if (b < 0x20) {
            let hex = "0123456789abcdef";
            let esc: [6]u8 = ['\\', 'u', '0', '0', hex[b >> 4], hex[b & 0x0F]];
            out.appendSlice(esc[0..6]) catch return error.OutOfMemory;
        } else {
            out.appendByte(b) catch return error.OutOfMemory;
        }
        i += 1;
    }
    out.appendByte('"') catch return error.OutOfMemory;
}

/// Decodes a `toml-test` scalar pair `(tag, value_str)` back into a `TomlValue`.
@cfg(FEATURE_TOML_TEST_CODEC)
pub fn decodeTomlTestScalar(
    allocator: std.mem.Allocator,
    tag: TomlTestTag,
    value_str: []const u8,
): !TomlValue? {
    switch (tag) {
        .String => {
            let dup = try unsafe { allocator.dupe(u8, value_str) };
            return TomlValue.fromString(dup);
        },
        .Bool => {
            if (std.mem.eql(u8, value_str, "true")) { return TomlValue.fromBool(true); }
            if (std.mem.eql(u8, value_str, "false")) { return TomlValue.fromBool(false); }
            return null;
        },
        .Integer => {
            let v: i64? = std.fmt.parseInt(i64, value_str, 10) catch null;
            if (n := v) { return TomlValue.fromInt(n); }
            return null;
        },
        .Float => {
            if (std.mem.eql(u8, value_str, "nan") or std.mem.eql(u8, value_str, "+nan")) {
                return TomlValue.fromFloat(std.math.nan(f64));
            }
            if (std.mem.eql(u8, value_str, "-nan")) {
                return TomlValue.fromFloat(-std.math.nan(f64));
            }
            if (std.mem.eql(u8, value_str, "inf") or std.mem.eql(u8, value_str, "+inf")) {
                return TomlValue.fromFloat(std.math.inf(f64));
            }
            if (std.mem.eql(u8, value_str, "-inf")) {
                return TomlValue.fromFloat(-std.math.inf(f64));
            }
            let fv: f64? = std.fmt.parseFloat(f64, value_str) catch null;
            if (f := fv) { return TomlValue.fromFloat(f); }
            return null;
        },
        .Datetime, .DatetimeLocal, .DateLocal, .TimeLocal => {
            let res = Datetime.fromStr(value_str);
            if (!res.is_ok) {
                return null;
            }
            return TomlValue.fromDatetime(res.value);
        },
    }
}
