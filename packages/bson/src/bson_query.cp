// MongoDB BSON Query Filter Matcher operating directly on BSONDocument trees.
// Supports $eq, $ne, $gt, $gte, $lt, $lte, $in, $nin, $exists, $type, $size,
// $and, $or, $nor, $not, $all, $elemMatch, dot-notation paths, and array matching.
const std = @import("std");
import { BSONType } from "./constants.cp";
import { BSONDocument, BSONElement, BSONValue } from "./types.cp";
import { compareBSONValues, getByPath } from "./bson_path.cp";

/// Map a `BSONValue` to its BSON type byte (`constants.cp`).
pub fn bsonValueTypeByte(val: BSONValue): u8 {
    return switch (val) {
        .double => 1,
        .string => 2,
        .document => 3,
        .array => 4,
        .binary => 5,
        .undefined_val => 6,
        .object_id => 7,
        .boolean => 8,
        .datetime => 9,
        .null_val => 10,
        .regexp => 11,
        .db_pointer => 12,
        .code => |c| if (c.scope != null) 15 else 13,
        .symbol => 14,
        .int32 => 16,
        .timestamp => 17,
        .long => 18,
        .decimal128 => 19,
        .min_key => 0xFF,
        .max_key => 0x7F,
    };
}

/// Map a `BSONValue` to its MongoDB `$type` alias string (`"string"`, `"int"`, `"double"`, etc.).
pub fn bsonValueTypeName(val: BSONValue): []const u8 {
    if (bt := BSONType.fromByte(bsonValueTypeByte(val))) {
        return bt.name();
    }
    return "unknown";
}

/// Return true if `doc` satisfies the MongoDB query `filter` document.
pub fn matchesFilter(doc: BSONDocument, filter: BSONDocument): bool {
    for (cond of filter.elements) {
        if (std.mem.eql(u8, cond.key, "$and")) {
            if (cond.val != .array) return false;
            for (sub of cond.val.array) {
                if (sub != .document or !matchesFilter(doc, sub.document)) return false;
            }
            continue;
        }
        if (std.mem.eql(u8, cond.key, "$or")) {
            if (cond.val != .array) return false;
            let matched_any = false;
            for (sub of cond.val.array) {
                if (sub == .document and matchesFilter(doc, sub.document)) {
                    matched_any = true;
                    break;
                }
            }
            if (!matched_any) return false;
            continue;
        }
        if (std.mem.eql(u8, cond.key, "$nor")) {
            if (cond.val != .array) return false;
            for (sub of cond.val.array) {
                if (sub == .document and matchesFilter(doc, sub.document)) return false;
            }
            continue;
        }

        const field_val = getByPath(doc, cond.key);
        if (!matchesFieldCondition(field_val, cond.val)) return false;
    }
    return true;
}

fn isOperatorDoc(doc: BSONDocument): bool {
    if (doc.elements.len == 0) return false;
    for (el of doc.elements) {
        if (el.key.len > 0 and el.key[0] == '$') return true;
    }
    return false;
}

fn matchesFieldCondition(field_val: BSONValue?, cond: BSONValue): bool {
    if (cond == .document and isOperatorDoc(cond.document)) {
        for (op of cond.document.elements) {
            if (!evalFieldOperator(field_val, op.key, op.val)) return false;
        }
        return true;
    }
    // Direct equality (including MongoDB array-contains semantics)
    if (fv := field_val) {
        if (compareBSONValues(fv, cond) == 0) return true;
        if (fv == .array) {
            for (elem of fv.array) {
                if (compareBSONValues(elem, cond) == 0) return true;
            }
        }
        return false;
    }
    return cond == .null_val;
}

fn evalFieldOperator(field_val: BSONValue?, op: []const u8, arg: BSONValue): bool {
    if (std.mem.eql(u8, op, "$exists")) {
        const want = switch (arg) {
            .boolean => |b| b,
            .int32 => |i| i.value != 0,
            else => true,
        };
        return (field_val != null) == want;
    }
    if (std.mem.eql(u8, op, "$not")) {
        return !matchesFieldCondition(field_val, arg);
    }
    if (std.mem.eql(u8, op, "$eq")) {
        return matchesFieldCondition(field_val, arg);
    }
    if (std.mem.eql(u8, op, "$ne")) {
        return !matchesFieldCondition(field_val, arg);
    }
    if (std.mem.eql(u8, op, "$gt")) {
        const fv = field_val orelse return false;
        return compareWithArraySupport(fv, arg, 1, false);
    }
    if (std.mem.eql(u8, op, "$gte")) {
        const fv = field_val orelse return false;
        return compareWithArraySupport(fv, arg, 1, true);
    }
    if (std.mem.eql(u8, op, "$lt")) {
        const fv = field_val orelse return false;
        return compareWithArraySupport(fv, arg, -1, false);
    }
    if (std.mem.eql(u8, op, "$lte")) {
        const fv = field_val orelse return false;
        return compareWithArraySupport(fv, arg, -1, true);
    }
    if (std.mem.eql(u8, op, "$in")) {
        if (arg != .array) return false;
        for (item of arg.array) {
            if (matchesFieldCondition(field_val, item)) return true;
        }
        return false;
    }
    if (std.mem.eql(u8, op, "$nin")) {
        if (arg != .array) return false;
        for (item of arg.array) {
            if (matchesFieldCondition(field_val, item)) return false;
        }
        return true;
    }
    if (std.mem.eql(u8, op, "$type")) {
        const fv = field_val orelse return false;
        return matchesTypeArg(fv, arg);
    }
    if (std.mem.eql(u8, op, "$size")) {
        const fv = field_val orelse return false;
        if (fv != .array) return false;
        const want_len: usize = switch (arg) {
            .int32 => |i| if (i.value >= 0) @intCast(i.value) else return false,
            .long => |l| if (!l.isNegative()) @intCast(l.toI64()) else return false,
            else => return false,
        };
        return fv.array.len == want_len;
    }
    if (std.mem.eql(u8, op, "$all")) {
        const fv = field_val orelse return false;
        if (fv != .array or arg != .array) return false;
        for (req of arg.array) {
            let found = false;
            for (elem of fv.array) {
                if (compareBSONValues(elem, req) == 0) { found = true; break; }
            }
            if (!found) return false;
        }
        return true;
    }
    if (std.mem.eql(u8, op, "$elemMatch")) {
        const fv = field_val orelse return false;
        if (fv != .array or arg != .document) return false;
        for (elem of fv.array) {
            if (elem == .document and matchesFilter(elem.document, arg.document)) return true;
            if (matchesFieldCondition(elem, arg)) return true;
        }
        return false;
    }
    return false;
}

fn compareWithArraySupport(fv: BSONValue, arg: BSONValue, want_dir: i8, allow_eq: bool): bool {
    if (fv == .array) {
        for (elem of fv.array) {
            const c = compareBSONValues(elem, arg);
            if (c == want_dir or (allow_eq and c == 0)) return true;
        }
        return false;
    }
    const c = compareBSONValues(fv, arg);
    return c == want_dir or (allow_eq and c == 0);
}

fn matchesTypeArg(fv: BSONValue, arg: BSONValue): bool {
    const tb = bsonValueTypeByte(fv);
    const tname = bsonValueTypeName(fv);
    return switch (arg) {
        .string => |s| std.mem.eql(u8, tname, s) or (std.mem.eql(u8, s, "number") and (tb == 1 or tb == 16 or tb == 18 or tb == 19)),
        .int32 => |i| i.value >= 0 and @as(u8, @intCast(i.value)) == tb,
        .array => |arr| blk: {
            for (item of arr) {
                if (matchesTypeArg(fv, item)) break :blk true;
            }
            break :blk false;
        },
        else => false,
    };
}

/// Filter a slice of `BSONDocument`s returning those matching `filter`.
pub fn filterDocuments(alloc: std.mem.Allocator, docs: []const BSONDocument, filter: BSONDocument): ![]BSONDocument {
    let out: std.ArrayListUnmanaged(BSONDocument) = .empty;
    errdefer out.deinit(alloc);
    for (d of docs) {
        if (matchesFilter(d, filter)) try out.append(alloc, d);
    }
    return try out.toOwnedSlice(alloc);
}

/// Count how many documents in `docs` satisfy `filter`.
pub fn countMatching(docs: []const BSONDocument, filter: BSONDocument): usize {
    let n: usize = 0;
    for (d of docs) {
        if (matchesFilter(d, filter)) n += 1;
    }
    return n;
}
