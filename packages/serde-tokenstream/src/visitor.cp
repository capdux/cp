// serde_tokenstream::visitor — Typed MapAccess, SeqAccess, EnumAccess & struct field extractors
const std = @import("std");
import { SerdeTokenStreamError } from "./error.cp";
import { MapEntry, OrderedMap, Value } from "./value.cp";

/// Sequential iterator over a `Value.seq` mirroring `serde::de::SeqAccess`.
pub struct SeqAccess {
    pub items: []const Value,
    pub index: usize = 0,

    pub static fn init(items: []const Value): SeqAccess {
        return .{ .items = items, .index = 0 };
    }

    pub fn nextElement(*_): (*const Value)? {
        if (_.index >= _.items.len) return null;
        const ptr = &_.items[_.index];
        _.index += 1;
        return ptr;
    }

    pub fn sizeHint(): usize {
        return if (_.index <= _.items.len) _.items.len - _.index else 0;
    }

    pub fn isEmpty(): bool {
        return _.index >= _.items.len;
    }
}

/// Key-value iterator over an `OrderedMap` mirroring `serde::de::MapAccess`.
pub struct MapAccess {
    pub entries: []const MapEntry,
    pub index: usize = 0,

    pub static fn init(map: *const OrderedMap): MapAccess {
        return .{ .entries = map.entries.items, .index = 0 };
    }

    pub fn nextEntry(*_): (*const MapEntry)? {
        if (_.index >= _.entries.len) return null;
        const ptr = &_.entries[_.index];
        _.index += 1;
        return ptr;
    }

    pub fn sizeHint(): usize {
        return if (_.index <= _.entries.len) _.entries.len - _.index else 0;
    }

    pub fn isEmpty(): bool {
        return _.index >= _.entries.len;
    }
}

/// Extracted enum variant representation (`Unit`, `Newtype`, `Tuple`, `Struct`) mirroring `serde::de::EnumAccess`.
pub struct VariantView {
    pub tag: []const u8,
    pub payload: (*const Value)?,

    pub fn isUnit(): bool {
        return _.payload == null;
    }

    pub fn payloadAsStr(): ([]const u8)? {
        if (p := _.payload) return p.asStr();
        return null;
    }

    pub fn payloadAsInt(): i64? {
        if (p := _.payload) return p.asInt();
        return null;
    }
}

/// Extract a `VariantView` from a deserialized `Value` (either bare ident string or single-entry map).
pub fn extractVariant(val: *const Value): !VariantView {
    switch (val.*) {
        .string_val => |s| {
            return .{ .tag = s, .payload = null };
        },
        .map => |*m| {
            if (m.entries.items.len != 1) return SerdeTokenStreamError.TypeMismatch;
            return .{
                .tag = m.entries.items[0].key,
                .payload = &m.entries.items[0].value,
            };
        },
        else => return SerdeTokenStreamError.TypeMismatch,
    }
}

/// Typed struct field extractor over a deserialized `OrderedMap`.
pub struct StructReader {
    pub map: *const OrderedMap,

    pub static fn init(map: *const OrderedMap): StructReader {
        return .{ .map = map };
    }

    fn findRaw(key: []const u8): (*const Value)? {
        const entries = _.map.entries.items;
        let i: usize = 0;
        while (i < entries.len) : (i += 1) {
            if (std.mem.eql(u8, entries[i].key, key)) {
                return &entries[i].value;
            }
        }
        return null;
    }

    pub fn getRequiredStr(key: []const u8): ![]const u8 {
        const val = _.findRaw(key) orelse return SerdeTokenStreamError.MissingField;
        return val.asStr() orelse SerdeTokenStreamError.TypeMismatch;
    }

    pub fn getOptionalStr(key: []const u8): !(([]const u8)?) {
        const val = _.findRaw(key) orelse return null;
        if (val.isUnit()) return null;
        return val.asStr() orelse SerdeTokenStreamError.TypeMismatch;
    }

    pub fn getStrOrDefault(key: []const u8, fallback: []const u8): ![]const u8 {
        const opt = try _.getOptionalStr(key);
        return opt orelse fallback;
    }

    pub fn getRequiredInt(key: []const u8): !i64 {
        const val = _.findRaw(key) orelse return SerdeTokenStreamError.MissingField;
        return val.asInt() orelse SerdeTokenStreamError.TypeMismatch;
    }

    pub fn getOptionalInt(key: []const u8): !(i64?) {
        const val = _.findRaw(key) orelse return null;
        if (val.isUnit()) return null;
        return val.asInt() orelse SerdeTokenStreamError.TypeMismatch;
    }

    pub fn getIntOrDefault(key: []const u8, fallback: i64): !i64 {
        const opt = try _.getOptionalInt(key);
        return opt orelse fallback;
    }

    pub fn getRequiredFloat(key: []const u8): !f64 {
        const val = _.findRaw(key) orelse return SerdeTokenStreamError.MissingField;
        return val.asFloat() orelse SerdeTokenStreamError.TypeMismatch;
    }

    pub fn getBoolOrDefault(key: []const u8, fallback: bool): !bool {
        const val = _.findRaw(key) orelse return fallback;
        if (val.isUnit()) return fallback;
        return val.asBool() orelse SerdeTokenStreamError.TypeMismatch;
    }

    pub fn getStringList(allocator: std.mem.Allocator, key: []const u8): ![][]const u8 {
        const val = _.findRaw(key) orelse return SerdeTokenStreamError.MissingField;
        switch (val.*) {
            .seq => |s| {
                let out = try unsafe { allocator.alloc([]const u8, s.items.len) };
                errdefer { unsafe { allocator.free(out); } }
                let i: usize = 0;
                while (i < s.items.len) : (i += 1) {
                    out[i] = s.items[i].asStr() orelse return SerdeTokenStreamError.TypeMismatch;
                }
                return out;
            },
            else => return SerdeTokenStreamError.TypeMismatch,
        }
    }

    pub fn getIntList(allocator: std.mem.Allocator, key: []const u8): ![]i64 {
        const val = _.findRaw(key) orelse return SerdeTokenStreamError.MissingField;
        switch (val.*) {
            .seq => |s| {
                let out = try unsafe { allocator.alloc(i64, s.items.len) };
                errdefer { unsafe { allocator.free(out); } }
                let i: usize = 0;
                while (i < s.items.len) : (i += 1) {
                    out[i] = s.items[i].asInt() orelse return SerdeTokenStreamError.TypeMismatch;
                }
                return out;
            },
            else => return SerdeTokenStreamError.TypeMismatch,
        }
    }

    pub fn getSubMap(key: []const u8): !*const OrderedMap {
        const val = _.findRaw(key) orelse return SerdeTokenStreamError.MissingField;
        switch (val.*) {
            .map => |*m| return m,
            else => return SerdeTokenStreamError.TypeMismatch,
        }
    }

    pub fn hasField(key: []const u8): bool {
        return _.findRaw(key) != null;
    }

    pub fn fieldCount(): usize {
        return _.map.len();
    }
}
