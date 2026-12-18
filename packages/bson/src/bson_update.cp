// MongoDB BSON Update Operator Engine ($set, $unset, $inc, $mul, $min, $max,
// $rename, $push, $pop, $pull, $addToSet) and structural document diffing.
const std = @import("std");
import { BSONError } from "./error.cp";
import { Long } from "./long.cp";
import { Int32, Double, BSONElement, BSONDocument, BSONValue } from "./types.cp";
import { compareBSONValues, cloneDocument, cloneValue } from "./bson_path.cp";

/// Field-level difference between two `BSONDocument` instances.
pub const DiffKind = enum {
    added,
    removed,
    changed,
};

pub struct FieldDiff {
    pub key: []const u8,
    pub kind: DiffKind,
    pub old_val: BSONValue? = null,
    pub new_val: BSONValue? = null,
}

/// Compute top-level structural differences between `before` and `after`.
pub fn diffDocuments(alloc: std.mem.Allocator, before: BSONDocument, after: BSONDocument): ![]FieldDiff {
    let diffs: std.ArrayListUnmanaged(FieldDiff) = .empty;
    errdefer diffs.deinit(alloc);

    for (el of before.elements) {
        if (after_val := after.get(el.key)) {
            if (!el.val.equals(after_val)) {
                try diffs.append(alloc, FieldDiff {
                    key: el.key,
                    kind: .changed,
                    old_val: el.val,
                    new_val: after_val,
                });
            }
        } else {
            try diffs.append(alloc, FieldDiff {
                key: el.key,
                kind: .removed,
                old_val: el.val,
                new_val: null,
            });
        }
    }
    for (el of after.elements) {
        if (!before.has(el.key)) {
            try diffs.append(alloc, FieldDiff {
                key: el.key,
                kind: .added,
                old_val: null,
                new_val: el.val,
            });
        }
    }
    return try diffs.toOwnedSlice(alloc);
}

fn findIndex(items: []const BSONElement, key: []const u8): usize? {
    for (i of 0..items.len) {
        if (std.mem.eql(u8, items[i].key, key)) return i;
    }
    return null;
}

fn addNumeric(cur: BSONValue, delta: BSONValue): BSONValue {
    if (cur == .int32 and delta == .int32) return .{ .int32 = Int32.init(cur.int32.value +% delta.int32.value) };
    if (cur == .long and delta == .long) return .{ .long = cur.long.add(delta.long) };
    if (cur == .long and delta == .int32) return .{ .long = cur.long.add(Long.fromInt(delta.int32.value, false)) };
    if (cur == .int32 and delta == .long) return .{ .long = Long.fromInt(cur.int32.value, false).add(delta.long) };
    const a: f64 = switch (cur) {
        .int32 => |i| @floatFromInt(i.value),
        .long => |l| l.toNumber(),
        .double => |d| d.value,
        else => 0.0,
    };
    const b: f64 = switch (delta) {
        .int32 => |i| @floatFromInt(i.value),
        .long => |l| l.toNumber(),
        .double => |d| d.value,
        else => 0.0,
    };
    return .{ .double = Double.init(a + b) };
}

fn mulNumeric(cur: BSONValue, factor: BSONValue): BSONValue {
    if (cur == .int32 and factor == .int32) return .{ .int32 = Int32.init(cur.int32.value *% factor.int32.value) };
    if (cur == .long and factor == .long) return .{ .long = cur.long.multiply(factor.long) };
    const a: f64 = switch (cur) {
        .int32 => |i| @floatFromInt(i.value),
        .long => |l| l.toNumber(),
        .double => |d| d.value,
        else => 0.0,
    };
    const b: f64 = switch (factor) {
        .int32 => |i| @floatFromInt(i.value),
        .long => |l| l.toNumber(),
        .double => |d| d.value,
        else => 0.0,
    };
    return .{ .double = Double.init(a * b) };
}

/// Apply a MongoDB update specification document (`$set`, `$unset`, `$inc`, `$mul`,
/// `$min`, `$max`, `$rename`, `$push`, `$pop`, `$pull`, `$addToSet`) to `doc`,
/// returning a newly constructed `BSONDocument` allocated in `arena`.
pub fn applyUpdate(arena: std.mem.Allocator, doc: BSONDocument, update: BSONDocument): !BSONDocument {
    let elems: std.ArrayListUnmanaged(BSONElement) = .empty;
    for (el of doc.elements) {
        try elems.append(arena, BSONElement {
            key: try arena.dupe(u8, el.key),
            val: try cloneValue(arena, el.val),
        });
    }

    for (op of update.elements) {
        if (op.val != .document) continue;
        const spec = op.val.document;

        if (std.mem.eql(u8, op.key, "$set")) {
            for (f of spec.elements) {
                const cloned = try cloneValue(arena, f.val);
                if (idx := findIndex(elems.items, f.key)) {
                    elems.items[idx].val = cloned;
                } else {
                    try elems.append(arena, BSONElement { key: try arena.dupe(u8, f.key), val: cloned });
                }
            }
        } else if (std.mem.eql(u8, op.key, "$unset")) {
            for (f of spec.elements) {
                if (idx := findIndex(elems.items, f.key)) {
                    * = elems.orderedRemove(idx);
                }
            }
        } else if (std.mem.eql(u8, op.key, "$inc")) {
            for (f of spec.elements) {
                if (idx := findIndex(elems.items, f.key)) {
                    elems.items[idx].val = addNumeric(elems.items[idx].val, f.val);
                } else {
                    try elems.append(arena, BSONElement { key: try arena.dupe(u8, f.key), val: try cloneValue(arena, f.val) });
                }
            }
        } else if (std.mem.eql(u8, op.key, "$mul")) {
            for (f of spec.elements) {
                if (idx := findIndex(elems.items, f.key)) {
                    elems.items[idx].val = mulNumeric(elems.items[idx].val, f.val);
                } else {
                    try elems.append(arena, BSONElement { key: try arena.dupe(u8, f.key), val: .{ .int32 = Int32.init(0) } });
                }
            }
        } else if (std.mem.eql(u8, op.key, "$min")) {
            for (f of spec.elements) {
                if (idx := findIndex(elems.items, f.key)) {
                    if (compareBSONValues(f.val, elems.items[idx].val) < 0) {
                        elems.items[idx].val = try cloneValue(arena, f.val);
                    }
                } else {
                    try elems.append(arena, BSONElement { key: try arena.dupe(u8, f.key), val: try cloneValue(arena, f.val) });
                }
            }
        } else if (std.mem.eql(u8, op.key, "$max")) {
            for (f of spec.elements) {
                if (idx := findIndex(elems.items, f.key)) {
                    if (compareBSONValues(f.val, elems.items[idx].val) > 0) {
                        elems.items[idx].val = try cloneValue(arena, f.val);
                    }
                } else {
                    try elems.append(arena, BSONElement { key: try arena.dupe(u8, f.key), val: try cloneValue(arena, f.val) });
                }
            }
        } else if (std.mem.eql(u8, op.key, "$rename")) {
            for (f of spec.elements) {
                if (f.val != .string) continue;
                if (idx := findIndex(elems.items, f.key)) {
                    elems.items[idx].key = try arena.dupe(u8, f.val.string);
                }
            }
        } else if (std.mem.eql(u8, op.key, "$push")) {
            for (f of spec.elements) {
                if (idx := findIndex(elems.items, f.key)) {
                    if (elems.items[idx].val == .array) {
                        const old = elems.items[idx].val.array;
                        let next_arr = try arena.alloc(BSONValue, old.len + 1);
                        for (i of 0..old.len) next_arr[i] = old[i];
                        next_arr[old.len] = try cloneValue(arena, f.val);
                        elems.items[idx].val = .{ .array = next_arr };
                    }
                } else {
                    let single = try arena.alloc(BSONValue, 1);
                    single[0] = try cloneValue(arena, f.val);
                    try elems.append(arena, BSONElement { key: try arena.dupe(u8, f.key), val: .{ .array = single } });
                }
            }
        } else if (std.mem.eql(u8, op.key, "$addToSet")) {
            for (f of spec.elements) {
                if (idx := findIndex(elems.items, f.key)) {
                    if (elems.items[idx].val == .array) {
                        const old = elems.items[idx].val.array;
                        let exists = false;
                        for (it of old) {
                            if (compareBSONValues(it, f.val) == 0) { exists = true; break; }
                        }
                        if (!exists) {
                            let next_arr = try arena.alloc(BSONValue, old.len + 1);
                            for (i of 0..old.len) next_arr[i] = old[i];
                            next_arr[old.len] = try cloneValue(arena, f.val);
                            elems.items[idx].val = .{ .array = next_arr };
                        }
                    }
                } else {
                    let single = try arena.alloc(BSONValue, 1);
                    single[0] = try cloneValue(arena, f.val);
                    try elems.append(arena, BSONElement { key: try arena.dupe(u8, f.key), val: .{ .array = single } });
                }
            }
        } else if (std.mem.eql(u8, op.key, "$pop")) {
            for (f of spec.elements) {
                if (idx := findIndex(elems.items, f.key)) {
                    if (elems.items[idx].val == .array and elems.items[idx].val.array.len > 0) {
                        const old = elems.items[idx].val.array;
                        const pop_first = (f.val == .int32 and f.val.int32.value < 0);
                        elems.items[idx].val = .{ .array = if (pop_first) old[1..] else old[0..(old.len - 1)] };
                    }
                }
            }
        } else if (std.mem.eql(u8, op.key, "$pull")) {
            for (f of spec.elements) {
                if (idx := findIndex(elems.items, f.key)) {
                    if (elems.items[idx].val == .array) {
                        let kept: std.ArrayListUnmanaged(BSONValue) = .empty;
                        for (it of elems.items[idx].val.array) {
                            if (compareBSONValues(it, f.val) != 0) try kept.append(arena, it);
                        }
                        elems.items[idx].val = .{ .array = try kept.toOwnedSlice(arena) };
                    }
                }
            }
        }
    }

    return BSONDocument { elements: try elems.toOwnedSlice(arena) };
}
