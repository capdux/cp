// MongoDB Extended JSON v2 (Canonical & Relaxed) serializer and parser.
// Mirrors upstream `src/extended_json.ts`.
const std = @import("std");
import { BSONError } from "./error.cp";
import { BSON_BINARY_SUBTYPE_UUID } from "./constants.cp";
import { toBase64, fromBase64, hexNibble } from "./byte_utils.cp";
import { ObjectId } from "./objectid.cp";
import { Long } from "./long.cp";
import { Decimal128 } from "./decimal128.cp";
import { Binary, UUID } from "./binary.cp";
import {
    Int32,
    Double,
    Timestamp,
    BSONRegExp,
    BSONSymbol,
    Code,
    DBPointer,
    MinKey,
    MaxKey,
    BSONElement,
    BSONDocument,
    BSONValue,
} from "./types.cp";
import { ParsedBSON } from "./deserializer.cp";

/// Configuration options for MongoDB Extended JSON v2 (`EJSON`).
pub struct EJSONOptions {
    /// Use Relaxed Extended JSON when `true` (default), or Canonical Extended JSON when `false`.
    pub relaxed: bool = true,
    /// Emit legacy Extended JSON v1 keys when `true` (default: `false`).
    pub legacy: bool = false,

    pub static fn default(): EJSONOptions {
        return .{};
    }

    pub static fn canonical(): EJSONOptions {
        return EJSONOptions { relaxed: false, legacy: false };
    }
}

fn writeJsonStr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    try out.append(alloc, '"');
    for (c of s) {
        switch (c) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            0x08 => try out.appendSlice(alloc, "\\b"),
            0x0c => try out.appendSlice(alloc, "\\f"),
            else => {
                if (c < 0x20) {
                    const hex = try std.fmt.allocPrint(alloc, "\\u{x:0>4}", .{ c });
                    defer { unsafe { alloc.free(hex); } }
                    try out.appendSlice(alloc, hex);
                } else {
                    try out.append(alloc, c);
                }
            },
        }
    }
    try out.append(alloc, '"');
}

fn formatIsoDateUtc(alloc: std.mem.Allocator, epoch_ms: i64): ![]u8 {
    const ms_per_day: i64 = 86_400_000;
    const day_num = @divFloor(epoch_ms, ms_per_day);
    let rem = @mod(epoch_ms, ms_per_day);
    if (rem < 0) rem += ms_per_day;
    const hours: u64 = @intCast(@divTrunc(rem, 3_600_000));
    rem = @mod(rem, 3_600_000);
    const mins: u64 = @intCast(@divTrunc(rem, 60_000));
    rem = @mod(rem, 60_000);
    const secs: u64 = @intCast(@divTrunc(rem, 1000));
    const ms: u64 = @intCast(@mod(rem, 1000));

    const z = day_num + 719468;
    const era = if (z >= 0) @divTrunc(z, 146097) else @divTrunc(z - 146096, 146097);
    const doe: u64 = @intCast(z - era * 146097);
    const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const y_signed: i64 = @as(i64, @intCast(yoe)) + era * 400;
    const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const mp: u64 = (5 * doy + 2) / 153;
    const day: u64 = doy - (153 * mp + 2) / 5 + 1;
    const month: u64 = if (mp < 10) mp + 3 else mp - 9;
    const year: u64 = @intCast(y_signed + (if (month <= 2) @as(i64, 1) else @as(i64, 0)));

    return try std.fmt.allocPrint(
        alloc,
        "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}Z",
        .{ year, month, day, hours, mins, secs, ms },
    );
}

fn parseIsoDateUtc(s: []const u8): !i64 {
    if (s.len != 24 and s.len != 20) return BSONError.InvalidEJSON;
    if (s[4] != '-' or s[7] != '-' or s[10] != 'T' or s[13] != ':' or s[16] != ':') return BSONError.InvalidEJSON;
    const year = std.fmt.parseInt(i64, s[0..4], 10) catch return BSONError.InvalidEJSON;
    const month = std.fmt.parseInt(i64, s[5..7], 10) catch return BSONError.InvalidEJSON;
    const day = std.fmt.parseInt(i64, s[8..10], 10) catch return BSONError.InvalidEJSON;
    const hour = std.fmt.parseInt(i64, s[11..13], 10) catch return BSONError.InvalidEJSON;
    const min = std.fmt.parseInt(i64, s[14..16], 10) catch return BSONError.InvalidEJSON;
    const sec = std.fmt.parseInt(i64, s[17..19], 10) catch return BSONError.InvalidEJSON;
    const ms: i64 = if (s.len == 24) (std.fmt.parseInt(i64, s[20..23], 10) catch return BSONError.InvalidEJSON) else 0;
    const y = if (month <= 2) year - 1 else year;
    const era = if (y >= 0) @divTrunc(y, 400) else @divTrunc(y - 399, 400);
    const yoe = y - era * 400;
    const m_adj = if (month > 2) month - 3 else month + 9;
    const doy = @divTrunc(153 * m_adj + 2, 5) + day - 1;
    const doe = yoe * 365 + @divTrunc(yoe, 4) - @divTrunc(yoe, 100) + doy;
    const days = era * 146097 + doe - 719468;
    return days * 86_400_000 + hour * 3_600_000 + min * 60_000 + sec * 1000 + ms;
}

fn writeDocEjson(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), doc: BSONDocument, opts: EJSONOptions): !void {
    try out.append(alloc, '{');
    for (i of 0..doc.elements.len) {
        if (i > 0) try out.append(alloc, ',');
        try writeJsonStr(alloc, out, doc.elements[i].key);
        try out.append(alloc, ':');
        try writeValEjson(alloc, out, doc.elements[i].val, opts);
    }
    try out.append(alloc, '}');
}

fn writeValEjson(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: BSONValue, opts: EJSONOptions): !void {
    switch (val) {
        .null_val => try out.appendSlice(alloc, "null"),
        .undefined_val => try out.appendSlice(alloc, "{\"$undefined\":true}"),
        .boolean => |b| try out.appendSlice(alloc, if (b) "true" else "false"),
        .string => |s| try writeJsonStr(alloc, out, s),
        .document => |d| try writeDocEjson(alloc, out, d, opts),
        .array => |items| {
            try out.append(alloc, '[');
            for (i of 0..items.len) {
                if (i > 0) try out.append(alloc, ',');
                try writeValEjson(alloc, out, items[i], opts);
            }
            try out.append(alloc, ']');
        },
        .int32 => |iv| {
            if (opts.relaxed) {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{ iv.value });
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            } else {
                const s = try std.fmt.allocPrint(alloc, "{{\"$numberInt\":\"{d}\"}}", .{ iv.value });
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            }
        },
        .long => |lv| {
            const dec_str = try lv.toString(alloc, 10);
            defer { unsafe { alloc.free(dec_str); } }
            if (opts.relaxed) {
                try out.appendSlice(alloc, dec_str);
            } else {
                try out.appendSlice(alloc, "{\"$numberLong\":\"");
                try out.appendSlice(alloc, dec_str);
                try out.appendSlice(alloc, "\"}");
            }
        },
        .double => |dv| {
            if (std.math.isNan(dv.value)) {
                try out.appendSlice(alloc, "{\"$numberDouble\":\"NaN\"}");
            } else if (std.math.isInf(dv.value)) {
                try out.appendSlice(alloc, if (dv.value > 0.0) "{\"$numberDouble\":\"Infinity\"}" else "{\"$numberDouble\":\"-Infinity\"}");
            } else if (opts.relaxed) {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{ dv.value });
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            } else {
                const s = try std.fmt.allocPrint(alloc, "{{\"$numberDouble\":\"{d}\"}}", .{ dv.value });
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            }
        },
        .decimal128 => |d128| {
            const s = try d128.toString(alloc);
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, "{\"$numberDecimal\":\"");
            try out.appendSlice(alloc, s);
            try out.appendSlice(alloc, "\"}");
        },
        .object_id => |oid| {
            const hex = oid.toHexFixed();
            try out.appendSlice(alloc, "{\"$oid\":\"");
            try out.appendSlice(alloc, &hex);
            try out.appendSlice(alloc, "\"}");
        },
        .binary => |bin| {
            const b64 = try toBase64(alloc, bin.value());
            defer { unsafe { alloc.free(b64); } }
            const st = try std.fmt.allocPrint(alloc, "{x:0>2}", .{ bin.sub_type });
            defer { unsafe { alloc.free(st); } }
            try out.appendSlice(alloc, "{\"$binary\":{\"base64\":\"");
            try out.appendSlice(alloc, b64);
            try out.appendSlice(alloc, "\",\"subType\":\"");
            try out.appendSlice(alloc, st);
            try out.appendSlice(alloc, "\"}}");
        },
        .datetime => |ms| {
            // Relaxed uses ISO-8601 for years 1970..9999 (0 <= ms <= 253402300799999)
            if (opts.relaxed and ms >= 0 and ms <= 253402300799999) {
                const iso = try formatIsoDateUtc(alloc, ms);
                defer { unsafe { alloc.free(iso); } }
                try out.appendSlice(alloc, "{\"$date\":\"");
                try out.appendSlice(alloc, iso);
                try out.appendSlice(alloc, "\"}");
            } else {
                const s = try std.fmt.allocPrint(alloc, "{{\"$date\":{{\"$numberLong\":\"{d}\"}}}}", .{ ms });
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            }
        },
        .timestamp => |ts| {
            const s = try std.fmt.allocPrint(alloc, "{{\"$timestamp\":{{\"t\":{d},\"i\":{d}}}}}", .{ ts.t, ts.i });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .regexp => |re| {
            try out.appendSlice(alloc, "{\"$regularExpression\":{\"pattern\":");
            try writeJsonStr(alloc, out, re.pattern);
            try out.appendSlice(alloc, ",\"options\":");
            try writeJsonStr(alloc, out, re.options);
            try out.appendSlice(alloc, "}}");
        },
        .symbol => |sym| {
            try out.appendSlice(alloc, "{\"$symbol\":");
            try writeJsonStr(alloc, out, sym.value);
            try out.append(alloc, '}');
        },
        .code => |c| {
            try out.appendSlice(alloc, "{\"$code\":");
            try writeJsonStr(alloc, out, c.code);
            if (sc := c.scope) {
                try out.appendSlice(alloc, ",\"$scope\":");
                try writeDocEjson(alloc, out, sc.*, opts);
            }
            try out.append(alloc, '}');
        },
        .db_pointer => |dp| {
            const hex = dp.oid.toHexFixed();
            try out.appendSlice(alloc, "{\"$dbPointer\":{\"$ref\":");
            try writeJsonStr(alloc, out, dp.namespace);
            try out.appendSlice(alloc, ",\"$id\":{\"$oid\":\"");
            try out.appendSlice(alloc, &hex);
            try out.appendSlice(alloc, "\"}}}");
        },
        .min_key => try out.appendSlice(alloc, "{\"$minKey\":1}"),
        .max_key => try out.appendSlice(alloc, "{\"$maxKey\":1}"),
    }
}

fn parseHexByte(s: []const u8): !u8 {
    if (s.len == 1) return hexNibble(s[0]) orelse BSONError.InvalidEJSON;
    if (s.len == 2) {
        const hi = hexNibble(s[0]) orelse return BSONError.InvalidEJSON;
        const lo = hexNibble(s[1]) orelse return BSONError.InvalidEJSON;
        return (hi << 4) | lo;
    }
    return BSONError.InvalidEJSON;
}

fn fromJsonValue(arena: std.mem.Allocator, jv: std.json.Value): !BSONValue {
    return switch (jv) {
        .null => .null_val,
        .bool => |b| .{ .boolean = b },
        .integer => |n| {
            if (n >= -2147483648 and n <= 2147483647) return .{ .int32 = Int32.init(@intCast(n)) };
            return .{ .long = Long.fromBigInt(n, false) };
        },
        .float => |f| .{ .double = Double.init(f) },
        .number_string => |s| .{ .double = Double.init(std.fmt.parseFloat(f64, s) catch 0.0) },
        .string => |s| .{ .string = try arena.dupe(u8, s) },
        .array => |arr| blk: {
            let items = try arena.alloc(BSONValue, arr.items.len);
            for (i of 0..arr.items.len) items[i] = try fromJsonValue(arena, arr.items[i]);
            break :blk .{ .array = items };
        },
        .object => |obj| try fromJsonObject(arena, obj),
    };
}

fn fromJsonObject(arena: std.mem.Allocator, obj: std.json.ObjectMap): !BSONValue {
    const count = obj.count();
    if (count == 1) {
        if (v := obj.get("$oid")) {
            if (v != .string) return BSONError.InvalidEJSON;
            return .{ .object_id = try ObjectId.createFromHexString(v.string) };
        }
        if (v := obj.get("$numberInt")) {
            if (v != .string) return BSONError.InvalidEJSON;
            return .{ .int32 = try Int32.fromString(v.string) };
        }
        if (v := obj.get("$numberLong")) {
            if (v != .string) return BSONError.InvalidEJSON;
            return .{ .long = try Long.fromString(v.string, false, 10) };
        }
        if (v := obj.get("$numberDouble")) {
            if (v != .string) return BSONError.InvalidEJSON;
            return .{ .double = try Double.fromString(v.string) };
        }
        if (v := obj.get("$numberDecimal")) {
            if (v != .string) return BSONError.InvalidEJSON;
            return .{ .decimal128 = try Decimal128.fromString(v.string) };
        }
        if (v := obj.get("$symbol")) {
            if (v != .string) return BSONError.InvalidEJSON;
            return .{ .symbol = BSONSymbol.init(try arena.dupe(u8, v.string)) };
        }
        if (v := obj.get("$undefined")) {
            if (v == .bool and v.bool) return .undefined_val;
            return BSONError.InvalidEJSON;
        }
        if (v := obj.get("$minKey")) {
            if (v == .integer and v.integer == 1) return .{ .min_key = MinKey {} };
            return BSONError.InvalidEJSON;
        }
        if (v := obj.get("$maxKey")) {
            if (v == .integer and v.integer == 1) return .{ .max_key = MaxKey {} };
            return BSONError.InvalidEJSON;
        }
        if (v := obj.get("$uuid")) {
            if (v != .string) return BSONError.InvalidEJSON;
            const u = try UUID.fromHexString(v.string);
            const raw = try arena.dupe(u8, &u.bytes);
            return .{ .binary = Binary.init(raw, BSON_BINARY_SUBTYPE_UUID) };
        }
        if (v := obj.get("$binary")) {
            if (v != .object) return BSONError.InvalidEJSON;
            const b64_v = v.object.get("base64") orelse return BSONError.InvalidEJSON;
            const st_v = v.object.get("subType") orelse return BSONError.InvalidEJSON;
            if (b64_v != .string or st_v != .string) return BSONError.InvalidEJSON;
            const st = try parseHexByte(st_v.string);
            const bytes = try fromBase64(arena, b64_v.string);
            return .{ .binary = Binary.init(bytes, st) };
        }
        if (v := obj.get("$date")) {
            if (v == .string) {
                return .{ .datetime = try parseIsoDateUtc(v.string) };
            }
            if (v == .object) {
                if (nl := v.object.get("$numberLong")) {
                    if (nl == .string) {
                        const lv = try Long.fromString(nl.string, false, 10);
                        return .{ .datetime = lv.toI64() };
                    }
                }
            }
            return BSONError.InvalidEJSON;
        }
        if (v := obj.get("$timestamp")) {
            if (v != .object) return BSONError.InvalidEJSON;
            const tv = v.object.get("t") orelse return BSONError.InvalidEJSON;
            const iv = v.object.get("i") orelse return BSONError.InvalidEJSON;
            if (tv != .integer or iv != .integer) return BSONError.InvalidEJSON;
            return .{ .timestamp = Timestamp.init(@intCast(tv.integer), @intCast(iv.integer)) };
        }
        if (v := obj.get("$regularExpression")) {
            if (v != .object) return BSONError.InvalidEJSON;
            const pat = v.object.get("pattern") orelse return BSONError.InvalidEJSON;
            const opts_v = v.object.get("options") orelse return BSONError.InvalidEJSON;
            if (pat != .string or opts_v != .string) return BSONError.InvalidEJSON;
            return .{ .regexp = try BSONRegExp.init(arena, pat.string, opts_v.string) };
        }
        if (v := obj.get("$code")) {
            if (v != .string) return BSONError.InvalidEJSON;
            return .{ .code = Code.init(try arena.dupe(u8, v.string), null) };
        }
    } else if (count == 2) {
        if (cv := obj.get("$code")) {
            if (sv := obj.get("$scope")) {
                if (cv != .string or sv != .object) return BSONError.InvalidEJSON;
                const scope_val = try fromJsonObjectAsDoc(arena, sv.object);
                let scope_ptr = try arena.create(BSONDocument);
                scope_ptr.* = scope_val;
                return .{ .code = Code.init(try arena.dupe(u8, cv.string), scope_ptr) };
            }
        }
    }

    const doc = try fromJsonObjectAsDoc(arena, obj);
    return .{ .document = doc };
}

fn fromJsonObjectAsDoc(arena: std.mem.Allocator, obj: std.json.ObjectMap): !BSONDocument {
    let elems = try arena.alloc(BSONElement, obj.count());
    let it = obj.iterator();
    let idx: usize = 0;
    while (kv := it.next()) {
        elems[idx] = BSONElement {
            key: try arena.dupe(u8, kv.key_ptr.*),
            val: try fromJsonValue(arena, kv.value_ptr.*),
        };
        idx += 1;
    }
    return BSONDocument { elements: elems };
}

/// MongoDB Extended JSON v2 namespace (`EJSON.stringify`, `EJSON.parse`).
pub struct EJSON {
    /// Stringify a `BSONDocument` into Extended JSON v2 (Canonical or Relaxed).
    pub static fn stringify(alloc: std.mem.Allocator, doc: BSONDocument, options: EJSONOptions): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try writeDocEjson(alloc, &out, doc, options);
        return try out.toOwnedSlice(alloc);
    }

    /// Parse an Extended JSON v2 string into an arena-owned `ParsedBSON` document.
    pub static fn parse(alloc: std.mem.Allocator, json_str: []const u8): !ParsedBSON {
        const parsed = std.json.parseFromSlice(std.json.Value, alloc, json_str, .{}) catch {
            return BSONError.InvalidEJSON;
        };
        defer parsed.deinit();
        if (parsed.value != .object) return BSONError.InvalidEJSON;

        let arena = std.heap.ArenaAllocator.init(alloc);
        errdefer arena.deinit();
        const doc = try fromJsonObjectAsDoc(arena.allocator(), parsed.value.object);
        return ParsedBSON { doc: doc, arena: arena };
    }
}
