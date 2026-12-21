// MongoDB BSON Index Key Encoder (KeyString-inspired order-preserving binary keys),
// multi-field BSON document sorting, deduplication, and grouping utilities.
const std = @import("std");
import { BSONDocument, BSONValue } from "./types.cp";
import { bsonTypeSortRank, compareBSONValues, getByPath } from "./bson_path.cp";

pub const SortDirection = enum(i8) {
    asc = 1,
    desc = -1,
};

pub struct SortKeySpec {
    pub field: []const u8,
    pub direction: SortDirection = .asc,
}

/// Compare two `BSONDocument`s according to a multi-field MongoDB `SortKeySpec` list.
pub fn compareBySortSpec(a: BSONDocument, b: BSONDocument, specs: []const SortKeySpec): i8 {
    for (spec of specs) {
        const va = getByPath(a, spec.field) orelse .null_val;
        const vb = getByPath(b, spec.field) orelse .null_val;
        const cmp = compareBSONValues(va, vb);
        if (cmp != 0) {
            return if (spec.direction == .asc) cmp else -cmp;
        }
    }
    return 0;
}

/// Sort a mutable slice of `BSONDocument`s in-place using canonical MongoDB BSON ordering
/// (stable insertion/merge sort for deterministic ordering of equal keys).
pub fn sortDocuments(docs: []BSONDocument, specs: []const SortKeySpec) {
    if (docs.len <= 1 or specs.len == 0) return;
    for (i of 1..docs.len) {
        const key_doc = docs[i];
        let j = i;
        while (j > 0 and compareBySortSpec(docs[j - 1], key_doc, specs) > 0) {
            docs[j] = docs[j - 1];
            j -= 1;
        }
        docs[j] = key_doc;
    }
}

/// Encode an IEEE-754 f64 into a big-endian 8-byte key whose unsigned byte order matches
/// numeric order (NaN < -Inf < negative < 0 < positive < +Inf).
pub fn encodeSortableFloat64(val: f64): [8]u8 {
    let bits: u64 = 0;
    if (std.math.isNan(val)) {
        bits = 0;
    } else if (val == 0.0) {
        bits = 0x8000000000000000;
    } else {
        const raw: u64 = @bitCast(val);
        if ((raw & 0x8000000000000000) != 0) {
            bits = ~raw;
        } else {
            bits = raw ^ 0x8000000000000000;
        }
    }
    let out: [8]u8 = undefined;
    std.mem.writeInt(u64, &out, bits, .big);
    return out;
}

/// Encode a signed 64-bit integer into a big-endian 8-byte order-preserving key.
pub fn encodeSortableInt64(val: i64): [8]u8 {
    const raw: u64 = @bitCast(val);
    const flipped = raw ^ 0x8000000000000000;
    let out: [8]u8 = undefined;
    std.mem.writeInt(u64, &out, flipped, .big);
    return out;
}

/// Encode a single `BSONValue` into an order-preserving index key byte sequence.
/// If `descending` is true, all encoded bytes are bitwise inverted (`~b`).
pub fn encodeIndexValue(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: BSONValue, descending: bool): !void {
    const start_len = out.items.len;
    const rank = bsonTypeSortRank(val);
    try out.append(alloc, rank);

    switch (val) {
        .min_key, .max_key, .null_val, .undefined_val => {},
        .boolean => |b| try out.append(alloc, if (b) 1 else 0),
        .int32 => |i| {
            const k = encodeSortableFloat64(@floatFromInt(i.value));
            try out.appendSlice(alloc, &k);
        },
        .long => |l| {
            const k = encodeSortableFloat64(l.toNumber());
            try out.appendSlice(alloc, &k);
        },
        .double => |d| {
            const k = encodeSortableFloat64(d.value);
            try out.appendSlice(alloc, &k);
        },
        .decimal128 => |d128| {
            try out.appendSlice(alloc, &d128.bytes);
        },
        .string => |s| {
            for (c of s) {
                if (c == 0) {
                    try out.append(alloc, 0x00);
                    try out.append(alloc, 0xFF);
                } else {
                    try out.append(alloc, c);
                }
            }
            try out.append(alloc, 0x00);
            try out.append(alloc, 0x00);
        },
        .symbol => |sym| {
            try out.appendSlice(alloc, sym.value);
            try out.append(alloc, 0x00);
        },
        .object_id => |oid| try out.appendSlice(alloc, &oid.id),
        .datetime => |ms| {
            const k = encodeSortableInt64(ms);
            try out.appendSlice(alloc, &k);
        },
        .timestamp => |ts| {
            let k: [8]u8 = undefined;
            std.mem.writeInt(u32, k[0..4], ts.t, .big);
            std.mem.writeInt(u32, k[4..8], ts.i, .big);
            try out.appendSlice(alloc, &k);
        },
        .binary => |bin| {
            let len_b: [4]u8 = undefined;
            std.mem.writeInt(u32, &len_b, @intCast(bin.length()), .big);
            try out.appendSlice(alloc, &len_b);
            try out.append(alloc, bin.sub_type);
            try out.appendSlice(alloc, bin.value());
        },
        .regexp => |re| {
            try out.appendSlice(alloc, re.pattern);
            try out.append(alloc, 0);
            try out.appendSlice(alloc, re.options);
            try out.append(alloc, 0);
        },
        .db_pointer => |dp| {
            try out.appendSlice(alloc, dp.namespace);
            try out.append(alloc, 0);
            try out.appendSlice(alloc, &dp.oid.id);
        },
        .code => |c| {
            try out.appendSlice(alloc, c.code);
            try out.append(alloc, 0);
        },
        .document => |doc| {
            for (el of doc.elements) {
                try out.appendSlice(alloc, el.key);
                try out.append(alloc, 0);
                try encodeIndexValue(alloc, out, el.val, false);
            }
            try out.append(alloc, 0);
        },
        .array => |arr| {
            for (item of arr) {
                try encodeIndexValue(alloc, out, item, false);
            }
            try out.append(alloc, 0);
        },
    }

    if (descending) {
        for (i of start_len..out.items.len) {
            out.items[i] = ~out.items[i];
        }
    }
}

/// Encode a compound MongoDB index key for `doc` according to `specs`.
/// Unsigned lexicographical comparison of returned byte keys matches `compareBySortSpec`.
pub fn encodeCompoundIndexKey(alloc: std.mem.Allocator, doc: BSONDocument, specs: []const SortKeySpec): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (spec of specs) {
        const val = getByPath(doc, spec.field) orelse .null_val;
        try encodeIndexValue(alloc, &out, val, spec.direction == .desc);
    }
    return try out.toOwnedSlice(alloc);
}

/// Deduplicate a slice of `BSONDocument`s by a single dot-path field (preserving first occurrence).
pub fn dedupeDocumentsByField(alloc: std.mem.Allocator, docs: []const BSONDocument, field: []const u8): ![]BSONDocument {
    let out: std.ArrayListUnmanaged(BSONDocument) = .empty;
    errdefer out.deinit(alloc);
    for (d of docs) {
        const key_v = getByPath(d, field) orelse .null_val;
        let seen = false;
        for (prev of out.items) {
            const pv = getByPath(prev, field) orelse .null_val;
            if (compareBSONValues(pv, key_v) == 0) {
                seen = true;
                break;
            }
        }
        if (!seen) try out.append(alloc, d);
    }
    return try out.toOwnedSlice(alloc);
}

/// Compute a 64-bit FNV-1a hash of a `BSONDocument` via its canonical compound index encoding.
pub fn hashDocumentByFields(alloc: std.mem.Allocator, doc: BSONDocument, fields: []const []const u8): !u64 {
    let specs = try unsafe { alloc.alloc(SortKeySpec, fields.len) };
    defer { unsafe { alloc.free(specs); } }
    for (i of 0..fields.len) specs[i] = SortKeySpec { field: fields[i], direction: .asc };
    const key_bytes = try encodeCompoundIndexKey(alloc, doc, specs);
    defer { unsafe { alloc.free(key_bytes); } }
    let h: u64 = 0xcbf29ce484222325;
    for (b of key_bytes) {
        h ^= @as(u64, b);
        h *%= 0x100000001b3;
    }
    return h;
}
