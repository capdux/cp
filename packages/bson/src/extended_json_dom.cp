// Extended JSON v2 pretty-printer, DOM converter (std.json.Value <-> BSONDocument),
// and Legacy Extended JSON v1 compatibility parser ($binary/$type, $regex/$options, $ref/$id/$db).
const std = @import("std");
import { BSONError } from "./error.cp";
import { BSON_BINARY_SUBTYPE_UUID } from "./constants.cp";
import { toBase64, fromBase64, hexNibble } from "./byte_utils.cp";
import { formatDoubleCanonical } from "./number_utils.cp";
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
    DBRef,
    DBPointer,
    MinKey,
    MaxKey,
    BSONElement,
    BSONDocument,
    BSONValue,
} from "./types.cp";
import { EJSON, EJSONOptions } from "./extended_json.cp";

/// Pretty-print an Extended JSON v2 string with configurable space indentation.
pub fn stringifyEjsonPretty(alloc: std.mem.Allocator, doc: BSONDocument, opts: EJSONOptions, indent: usize): ![]u8 {
    const compact = try EJSON.stringify(alloc, doc, opts);
    if (indent == 0) return compact;
    defer { unsafe { alloc.free(compact); } }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let depth: usize = 0;
    let in_str = false;
    let escaped = false;

    for (c of compact) {
        if (in_str) {
            try out.append(alloc, c);
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                in_str = false;
            }
            continue;
        }
        switch (c) {
            '"' => {
                in_str = true;
                try out.append(alloc, c);
            },
            '{', '[' => {
                try out.append(alloc, c);
                depth += 1;
                try out.append(alloc, '\n');
                try appendIndent(alloc, &out, depth * indent);
            },
            '}', ']' => {
                if (depth > 0) depth -= 1;
                try out.append(alloc, '\n');
                try appendIndent(alloc, &out, depth * indent);
                try out.append(alloc, c);
            },
            ',' => {
                try out.append(alloc, ',');
                try out.append(alloc, '\n');
                try appendIndent(alloc, &out, depth * indent);
            },
            ':' => try out.appendSlice(alloc, ": "),
            else => try out.append(alloc, c),
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn appendIndent(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), count: usize): !void {
    for (i of 0..count) {
        * = i;
        try out.append(alloc, ' ');
    }
}

/// Arena-owned `std.json.Value` tree produced by `serializeToJsonValue`.
pub struct EJSONDomResult {
    pub value: std.json.Value,
    arena: std.heap.ArenaAllocator,

    pub fn deinit(*_) {
        _.arena.deinit();
    }
}

/// Convert a `BSONDocument` directly into a `std.json.Value` Extended JSON v2 tree
/// without intermediate string formatting/parsing.
pub fn serializeToJsonValue(alloc: std.mem.Allocator, doc: BSONDocument, opts: EJSONOptions): !EJSONDomResult {
    let arena = std.heap.ArenaAllocator.init(alloc);
    errdefer arena.deinit();
    const val = try bsonDocToJsonVal(arena.allocator(), doc, opts);
    return EJSONDomResult { value: val, arena: arena };
}

fn bsonDocToJsonVal(arena: std.mem.Allocator, doc: BSONDocument, opts: EJSONOptions): !std.json.Value {
    let map = std.json.ObjectMap.init(arena);
    for (el of doc.elements) {
        try map.put(try arena.dupe(u8, el.key), try bsonValToJsonVal(arena, el.val, opts));
    }
    return .{ .object = map };
}

fn makeSingleKeyObj(arena: std.mem.Allocator, key: []const u8, val: std.json.Value): !std.json.Value {
    let map = std.json.ObjectMap.init(arena);
    try map.put(key, val);
    return .{ .object = map };
}

fn bsonValToJsonVal(arena: std.mem.Allocator, val: BSONValue, opts: EJSONOptions): !std.json.Value {
    return switch (val) {
        .null_val => .null,
        .undefined_val => try makeSingleKeyObj(arena, "$undefined", .{ .bool = true }),
        .boolean => |b| .{ .bool = b },
        .string => |s| .{ .string = try arena.dupe(u8, s) },
        .document => |d| try bsonDocToJsonVal(arena, d, opts),
        .array => |items| blk: {
            let arr = std.json.Array.init(arena);
            for (it of items) try arr.append(try bsonValToJsonVal(arena, it, opts));
            break :blk .{ .array = arr };
        },
        .int32 => |iv| if (opts.relaxed)
            .{ .integer = iv.value }
        else
            try makeSingleKeyObj(arena, "$numberInt", .{ .string = try std.fmt.allocPrint(arena, "{d}", .{ iv.value }) }),
        .long => |lv| if (opts.relaxed)
            .{ .integer = lv.toI64() }
        else
            try makeSingleKeyObj(arena, "$numberLong", .{ .string = try lv.toString(arena, 10) }),
        .double => |dv| if (opts.relaxed and std.math.isFinite(dv.value))
            .{ .float = dv.value }
        else
            try makeSingleKeyObj(arena, "$numberDouble", .{ .string = try formatDoubleCanonical(arena, dv.value) }),
        .decimal128 => |d128| try makeSingleKeyObj(arena, "$numberDecimal", .{ .string = try d128.toString(arena) }),
        .object_id => |oid| blk: {
            const hex = try oid.toHexString(arena);
            break :blk try makeSingleKeyObj(arena, "$oid", .{ .string = hex });
        },
        .binary => |bin| blk: {
            let inner = std.json.ObjectMap.init(arena);
            try inner.put("base64", .{ .string = try toBase64(arena, bin.value()) });
            try inner.put("subType", .{ .string = try std.fmt.allocPrint(arena, "{x:0>2}", .{ bin.sub_type }) });
            break :blk try makeSingleKeyObj(arena, "$binary", .{ .object = inner });
        },
        .datetime => |ms| try makeSingleKeyObj(
            arena,
            "$date",
            try makeSingleKeyObj(arena, "$numberLong", .{ .string = try std.fmt.allocPrint(arena, "{d}", .{ ms }) }),
        ),
        .timestamp => |ts| blk: {
            let inner = std.json.ObjectMap.init(arena);
            try inner.put("t", .{ .integer = @intCast(ts.t) });
            try inner.put("i", .{ .integer = @intCast(ts.i) });
            break :blk try makeSingleKeyObj(arena, "$timestamp", .{ .object = inner });
        },
        .regexp => |re| blk: {
            let inner = std.json.ObjectMap.init(arena);
            try inner.put("pattern", .{ .string = try arena.dupe(u8, re.pattern) });
            try inner.put("options", .{ .string = try arena.dupe(u8, re.options) });
            break :blk try makeSingleKeyObj(arena, "$regularExpression", .{ .object = inner });
        },
        .symbol => |sym| try makeSingleKeyObj(arena, "$symbol", .{ .string = try arena.dupe(u8, sym.value) }),
        .code => |c| blk: {
            let map = std.json.ObjectMap.init(arena);
            try map.put("$code", .{ .string = try arena.dupe(u8, c.code) });
            if (sc := c.scope) {
                try map.put("$scope", try bsonDocToJsonVal(arena, sc.*, opts));
            }
            break :blk .{ .object = map };
        },
        .db_pointer => |dp| blk: {
            let inner = std.json.ObjectMap.init(arena);
            try inner.put("$ref", .{ .string = try arena.dupe(u8, dp.namespace) });
            try inner.put("$id", try makeSingleKeyObj(arena, "$oid", .{ .string = try dp.oid.toHexString(arena) }));
            break :blk try makeSingleKeyObj(arena, "$dbPointer", .{ .object = inner });
        },
        .min_key => try makeSingleKeyObj(arena, "$minKey", .{ .integer = 1 }),
        .max_key => try makeSingleKeyObj(arena, "$maxKey", .{ .integer = 1 }),
    };
}

/// Parse a `DBRef` from an Extended JSON object `{ "$ref": "...", "$id": { "$oid": "..." }, "$db": "..." }`.
pub fn parseDBRefFromJson(obj: std.json.ObjectMap): !DBRef? {
    const ref_v = obj.get("$ref") orelse return null;
    const id_v = obj.get("$id") orelse return null;
    if (ref_v != .string or id_v != .object) return null;
    const oid_v = id_v.object.get("$oid") orelse return null;
    if (oid_v != .string) return null;
    const oid = try ObjectId.createFromHexString(oid_v.string);
    let db_name: ([]const u8)? = null;
    if (db_v := obj.get("$db")) {
        if (db_v == .string) db_name = db_v.string;
    }
    return DBRef.init(ref_v.string, oid, db_name);
}

/// Format a `DBRef` as Extended JSON `{ "$ref": "...", "$id": { "$oid": "..." } }`.
pub fn stringifyDBRef(alloc: std.mem.Allocator, dbref: DBRef): ![]u8 {
    const hex = dbref.oid.toHexFixed();
    if (db := dbref.db) {
        return try std.fmt.allocPrint(
            alloc,
            "{{\"$ref\":\"{s}\",\"$id\":{{\"$oid\":\"{s}\"}},\"$db\":\"{s}\"}}",
            .{ dbref.collection, &hex, db },
        );
    }
    return try std.fmt.allocPrint(
        alloc,
        "{{\"$ref\":\"{s}\",\"$id\":{{\"$oid\":\"{s}\"}}}}",
        .{ dbref.collection, &hex },
    );
}
