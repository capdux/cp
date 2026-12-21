// Canonical MongoDB BSON value comparison, dot-notation path lookup, deep cloning,
// document merge/projection, and human-readable inspection.
const std = @import("std");
import { BSONError } from "./error.cp";
import { compareBSONDoubles, compareInt64AndDouble } from "./number_utils.cp";
import { bytesCompare } from "./byte_utils.cp";
import { ObjectId } from "./objectid.cp";
import { Long } from "./long.cp";
import { Decimal128 } from "./decimal128.cp";
import { Binary } from "./binary.cp";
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

/// MongoDB canonical BSON type sort rank:
/// MinKey(0) < Null/Undefined(1) < Numbers(2) < Symbol/String(3) < Object(4) < Array(5)
/// < BinData(6) < ObjectId(7) < Boolean(8) < Date(9) < Timestamp(10) < RegExp(11)
/// < DBPointer(12) < Code(13) < MaxKey(14).
pub fn bsonTypeSortRank(val: BSONValue): u8 {
    return switch (val) {
        .min_key => 0,
        .null_val, .undefined_val => 1,
        .int32, .long, .double, .decimal128 => 2,
        .string, .symbol => 3,
        .document => 4,
        .array => 5,
        .binary => 6,
        .object_id => 7,
        .boolean => 8,
        .datetime => 9,
        .timestamp => 10,
        .regexp => 11,
        .db_pointer => 12,
        .code => 13,
        .max_key => 14,
    };
}

fn valueToF64Approx(val: BSONValue): f64 {
    return switch (val) {
        .int32 => |i| @floatFromInt(i.value),
        .long => |l| l.toNumber(),
        .double => |d| d.value,
        else => 0.0,
    };
}

/// Compare two `BSONValue` instances according to MongoDB's canonical BSON ordering (-1, 0, 1).
pub fn compareBSONValues(a: BSONValue, b: BSONValue): i8 {
    const ra = bsonTypeSortRank(a);
    const rb = bsonTypeSortRank(b);
    if (ra != rb) return if (ra < rb) -1 else 1;

    switch (ra) {
        0, 1, 14 => return 0,
        2 => {
            // Numeric cross-type comparison
            if (a == .int32 and b == .int32) {
                if (a.int32.value < b.int32.value) return -1;
                if (a.int32.value > b.int32.value) return 1;
                return 0;
            }
            if (a == .long and b == .long) return a.long.compare(b.long);
            if (a == .int32 and b == .long) return Long.fromInt(a.int32.value, false).compare(b.long);
            if (a == .long and b == .int32) return a.long.compare(Long.fromInt(b.int32.value, false));
            if (a == .long and b == .double) return compareInt64AndDouble(a.long.toI64(), b.double.value);
            if (a == .double and b == .long) return -compareInt64AndDouble(b.long.toI64(), a.double.value);
            return compareBSONDoubles(valueToF64Approx(a), valueToF64Approx(b));
        },
        3 => {
            const sa = if (a == .string) a.string else a.symbol.value;
            const sb = if (b == .string) b.string else b.symbol.value;
            return bytesCompare(sa, sb);
        },
        4 => return compareBSONDocuments(a.document, b.document),
        5 => {
            const aa = a.array;
            const bb = b.array;
            const min_len = @min(aa.len, bb.len);
            for (i of 0..min_len) {
                const c = compareBSONValues(aa[i], bb[i]);
                if (c != 0) return c;
            }
            if (aa.len < bb.len) return -1;
            if (aa.len > bb.len) return 1;
            return 0;
        },
        6 => {
            const ba = a.binary;
            const bb = b.binary;
            if (ba.length() != bb.length()) return if (ba.length() < bb.length()) -1 else 1;
            if (ba.sub_type != bb.sub_type) return if (ba.sub_type < bb.sub_type) -1 else 1;
            return bytesCompare(ba.value(), bb.value());
        },
        7 => return a.object_id.compare(b.object_id),
        8 => {
            if (a.boolean == b.boolean) return 0;
            return if (!a.boolean and b.boolean) -1 else 1;
        },
        9 => {
            if (a.datetime < b.datetime) return -1;
            if (a.datetime > b.datetime) return 1;
            return 0;
        },
        10 => return a.timestamp.compare(b.timestamp),
        11 => {
            const pc = bytesCompare(a.regexp.pattern, b.regexp.pattern);
            if (pc != 0) return pc;
            return bytesCompare(a.regexp.options, b.regexp.options);
        },
        12 => {
            const nc = bytesCompare(a.db_pointer.namespace, b.db_pointer.namespace);
            if (nc != 0) return nc;
            return a.db_pointer.oid.compare(b.db_pointer.oid);
        },
        13 => return bytesCompare(a.code.code, b.code.code),
        else => return 0,
    }
}

/// Compare two `BSONDocument` instances field-by-field in key/value order.
pub fn compareBSONDocuments(a: BSONDocument, b: BSONDocument): i8 {
    const min_len = @min(a.elements.len, b.elements.len);
    for (i of 0..min_len) {
        const kc = bytesCompare(a.elements[i].key, b.elements[i].key);
        if (kc != 0) return kc;
        const vc = compareBSONValues(a.elements[i].val, b.elements[i].val);
        if (vc != 0) return vc;
    }
    if (a.elements.len < b.elements.len) return -1;
    if (a.elements.len > b.elements.len) return 1;
    return 0;
}

/// Traverse a `BSONDocument` using MongoDB dot-notation (`"user.addresses.0.city"`).
pub fn getByPath(doc: BSONDocument, dot_path: []const u8): BSONValue? {
    if (dot_path.len == 0) return .{ .document = doc };
    let cur: BSONValue = .{ .document = doc };
    let it = std.mem.splitScalar(u8, dot_path, '.');
    while (seg := it.next()) {
        switch (cur) {
            .document => |d| {
                cur = d.get(seg) orelse return null;
            },
            .array => |arr| {
                const idx = std.fmt.parseInt(usize, seg, 10) catch return null;
                if (idx >= arr.len) return null;
                cur = arr[idx];
            },
            else => return null,
        }
    }
    return cur;
}

/// Return true if `dot_path` resolves to an existing field in `doc`.
pub fn hasPath(doc: BSONDocument, dot_path: []const u8): bool {
    return getByPath(doc, dot_path) != null;
}

/// Deep-clone a `BSONDocument` into `arena`.
pub fn cloneDocument(arena: std.mem.Allocator, doc: BSONDocument): !BSONDocument {
    let elems = try arena.alloc(BSONElement, doc.elements.len);
    for (i of 0..doc.elements.len) {
        elems[i] = BSONElement {
            key: try arena.dupe(u8, doc.elements[i].key),
            val: try cloneValue(arena, doc.elements[i].val),
        };
    }
    return BSONDocument { elements: elems };
}

/// Deep-clone a `BSONValue` into `arena`.
pub fn cloneValue(arena: std.mem.Allocator, val: BSONValue): !BSONValue {
    return switch (val) {
        .double, .undefined_val, .object_id, .boolean, .datetime, .null_val, .int32, .timestamp, .long, .decimal128, .min_key, .max_key => val,
        .string => |s| .{ .string = try arena.dupe(u8, s) },
        .document => |d| .{ .document = try cloneDocument(arena, d) },
        .array => |arr| blk: {
            let items = try arena.alloc(BSONValue, arr.len);
            for (i of 0..arr.len) items[i] = try cloneValue(arena, arr[i]);
            break :blk .{ .array = items };
        },
        .binary => |bin| .{ .binary = Binary.init(try arena.dupe(u8, bin.value()), bin.sub_type) },
        .regexp => |re| .{ .regexp = BSONRegExp { pattern: try arena.dupe(u8, re.pattern), options: try arena.dupe(u8, re.options) } },
        .db_pointer => |dp| .{ .db_pointer = DBPointer { namespace: try arena.dupe(u8, dp.namespace), oid: dp.oid } },
        .symbol => |sym| .{ .symbol = BSONSymbol.init(try arena.dupe(u8, sym.value)) },
        .code => |c| blk: {
            let sc_ptr: (*const BSONDocument)? = null;
            if (sc := c.scope) {
                let p = try arena.create(BSONDocument);
                p.* = try cloneDocument(arena, sc.*);
                sc_ptr = p;
            }
            break :blk .{ .code = Code.init(try arena.dupe(u8, c.code), sc_ptr) };
        },
    };
}

/// Project only the listed top-level `field_names` from `doc` into a new `BSONDocument` in `arena`.
pub fn projectFields(arena: std.mem.Allocator, doc: BSONDocument, field_names: []const []const u8): !BSONDocument {
    let out: std.ArrayListUnmanaged(BSONElement) = .empty;
    for (el of doc.elements) {
        let keep = false;
        for (f of field_names) {
            if (std.mem.eql(u8, el.key, f)) { keep = true; break; }
        }
        if (keep) {
            try out.append(arena, BSONElement {
                key: try arena.dupe(u8, el.key),
                val: try cloneValue(arena, el.val),
            });
        }
    }
    return BSONDocument { elements: try out.toOwnedSlice(arena) };
}

/// Merge `overlay` onto `base` (overlay keys replace matching base keys, new keys are appended).
pub fn mergeDocuments(arena: std.mem.Allocator, base: BSONDocument, overlay: BSONDocument): !BSONDocument {
    let out: std.ArrayListUnmanaged(BSONElement) = .empty;
    for (el of base.elements) {
        if (ov := overlay.get(el.key)) {
            try out.append(arena, BSONElement {
                key: try arena.dupe(u8, el.key),
                val: try cloneValue(arena, ov),
            });
        } else {
            try out.append(arena, BSONElement {
                key: try arena.dupe(u8, el.key),
                val: try cloneValue(arena, el.val),
            });
        }
    }
    for (el of overlay.elements) {
        if (!base.has(el.key)) {
            try out.append(arena, BSONElement {
                key: try arena.dupe(u8, el.key),
                val: try cloneValue(arena, el.val),
            });
        }
    }
    return BSONDocument { elements: try out.toOwnedSlice(arena) };
}

/// Pretty-print a `BSONDocument` into a JavaScript/mongosh-style inspect string.
pub fn inspectDocument(alloc: std.mem.Allocator, doc: BSONDocument): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try writeInspectDoc(alloc, &out, doc);
    return try out.toOwnedSlice(alloc);
}

fn writeInspectDoc(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), doc: BSONDocument): !void {
    try out.appendSlice(alloc, "{ ");
    for (i of 0..doc.elements.len) {
        if (i > 0) try out.appendSlice(alloc, ", ");
        try out.appendSlice(alloc, doc.elements[i].key);
        try out.appendSlice(alloc, ": ");
        try writeInspectVal(alloc, out, doc.elements[i].val);
    }
    try out.appendSlice(alloc, " }");
}

fn writeInspectVal(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: BSONValue): !void {
    switch (val) {
        .null_val => try out.appendSlice(alloc, "null"),
        .undefined_val => try out.appendSlice(alloc, "undefined"),
        .boolean => |b| try out.appendSlice(alloc, if (b) "true" else "false"),
        .int32 => |v| {
            const s = try std.fmt.allocPrint(alloc, "Int32({d})", .{ v.value });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .long => |v| {
            const dec_str = try v.toString(alloc, 10);
            defer { unsafe { alloc.free(dec_str); } }
            const s = try std.fmt.allocPrint(alloc, "Long('{s}')", .{ dec_str });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .double => |v| {
            const s = try std.fmt.allocPrint(alloc, "Double({d})", .{ v.value });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .decimal128 => |v| {
            const ds = try v.toString(alloc);
            defer { unsafe { alloc.free(ds); } }
            const s = try std.fmt.allocPrint(alloc, "Decimal128('{s}')", .{ ds });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .string => |s| {
            try out.append(alloc, '\'');
            try out.appendSlice(alloc, s);
            try out.append(alloc, '\'');
        },
        .object_id => |oid| {
            const hex = oid.toHexFixed();
            const s = try std.fmt.allocPrint(alloc, "ObjectId('{s}')", .{ &hex });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .datetime => |ms| {
            const s = try std.fmt.allocPrint(alloc, "Date({d})", .{ ms });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .timestamp => |ts| {
            const s = try std.fmt.allocPrint(alloc, "Timestamp({{ t: {d}, i: {d} }})", .{ ts.t, ts.i });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .binary => |bin| {
            const s = try std.fmt.allocPrint(alloc, "Binary(subType={d}, len={d})", .{ bin.sub_type, bin.length() });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .regexp => |re| {
            const s = try std.fmt.allocPrint(alloc, "/{s}/{s}", .{ re.pattern, re.options });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .symbol => |sym| {
            const s = try std.fmt.allocPrint(alloc, "BSONSymbol('{s}')", .{ sym.value });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .code => |c| {
            const s = try std.fmt.allocPrint(alloc, "Code('{s}')", .{ c.code });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .db_pointer => |dp| {
            const hex = dp.oid.toHexFixed();
            const s = try std.fmt.allocPrint(alloc, "DBPointer('{s}', '{s}')", .{ dp.namespace, &hex });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .document => |d| try writeInspectDoc(alloc, out, d),
        .array => |arr| {
            try out.appendSlice(alloc, "[ ");
            for (i of 0..arr.len) {
                if (i > 0) try out.appendSlice(alloc, ", ");
                try writeInspectVal(alloc, out, arr[i]);
            }
            try out.appendSlice(alloc, " ]");
        },
        .min_key => try out.appendSlice(alloc, "MinKey()"),
        .max_key => try out.appendSlice(alloc, "MaxKey()"),
    }
}
