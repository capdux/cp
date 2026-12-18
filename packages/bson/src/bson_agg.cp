// MongoDB BSON Aggregation Pipeline Executor operating on BSONDocument collections.
// Supports $match, $project, $sort, $skip, $limit, $count, $unwind, and $addFields stages.
const std = @import("std");
import { Int32, BSONElement, BSONDocument, BSONValue } from "./types.cp";
import { cloneDocument, cloneValue, projectFields, mergeDocuments, getByPath } from "./bson_path.cp";
import { matchesFilter } from "./bson_query.cp";
import { SortKeySpec, sortDocuments } from "./bson_index.cp";

/// A single stage in a MongoDB BSON aggregation pipeline.
pub const AggStage = union(enum) {
    /// Filter documents matching `BSONDocument` predicate (`$match`).
    match_stage: BSONDocument,
    /// Project only the listed top-level field names (`$project`).
    project_stage: []const []const u8,
    /// Sort documents by multi-field `SortKeySpec` (`$sort`).
    sort_stage: []const SortKeySpec,
    /// Skip the first `N` documents (`$skip`).
    skip_stage: usize,
    /// Keep at most `N` documents (`$limit`).
    limit_stage: usize,
    /// Replace pipeline output with a single `{ <field_name>: Int32(count) }` document (`$count`).
    count_stage: []const u8,
    /// Deconstruct an array field from input documents to output one document per element (`$unwind`).
    unwind_stage: UnwindSpec,
    /// Add or overwrite top-level fields on every document (`$addFields`).
    add_fields_stage: BSONDocument,
};

pub struct UnwindSpec {
    pub path: []const u8,
    pub preserve_null_and_empty: bool = false,
}

/// Arena-owned result of `runAggregationPipeline`.
pub struct AggregationResult {
    pub docs: []const BSONDocument,
    arena: std.heap.ArenaAllocator,

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn len(): usize {
        return _.docs.len;
    }
}

fn stripLeadingDollar(path: []const u8): []const u8 {
    if (path.len > 0 and path[0] == '$') return path[1..];
    return path;
}

fn applyUnwind(
    arena: std.mem.Allocator,
    docs: []const BSONDocument,
    spec: UnwindSpec,
): ![]BSONDocument {
    const field = stripLeadingDollar(spec.path);
    let out: std.ArrayListUnmanaged(BSONDocument) = .empty;

    for (doc of docs) {
        const val_opt = doc.get(field);
        if (val_opt == null) {
            if (spec.preserve_null_and_empty) try out.append(arena, try cloneDocument(arena, doc));
            continue;
        }
        const val = val_opt.?;
        if (val != .array) {
            try out.append(arena, try cloneDocument(arena, doc));
            continue;
        }
        if (val.array.len == 0) {
            if (spec.preserve_null_and_empty) {
                let elems: std.ArrayListUnmanaged(BSONElement) = .empty;
                for (el of doc.elements) {
                    if (!std.mem.eql(u8, el.key, field)) {
                        try elems.append(arena, BSONElement {
                            key: try arena.dupe(u8, el.key),
                            val: try cloneValue(arena, el.val),
                        });
                    }
                }
                try out.append(arena, BSONDocument { elements: try elems.toOwnedSlice(arena) });
            }
            continue;
        }
        for (item of val.array) {
            let elems = try arena.alloc(BSONElement, doc.elements.len);
            for (i of 0..doc.elements.len) {
                if (std.mem.eql(u8, doc.elements[i].key, field)) {
                    elems[i] = BSONElement {
                        key: try arena.dupe(u8, field),
                        val: try cloneValue(arena, item),
                    };
                } else {
                    elems[i] = BSONElement {
                        key: try arena.dupe(u8, doc.elements[i].key),
                        val: try cloneValue(arena, doc.elements[i].val),
                    };
                }
            }
            try out.append(arena, BSONDocument { elements: elems });
        }
    }
    return try out.toOwnedSlice(arena);
}

/// Execute a sequence of `AggStage` pipeline stages against `input_docs`.
pub fn runAggregationPipeline(
    alloc: std.mem.Allocator,
    input_docs: []const BSONDocument,
    stages: []const AggStage,
): !AggregationResult {
    let arena = std.heap.ArenaAllocator.init(alloc);
    errdefer arena.deinit();
    const a = arena.allocator();

    let current = try a.alloc(BSONDocument, input_docs.len);
    for (i of 0..input_docs.len) {
        current[i] = try cloneDocument(a, input_docs[i]);
    }

    for (stage of stages) {
        switch (stage) {
            .match_stage => |filter| {
                let next: std.ArrayListUnmanaged(BSONDocument) = .empty;
                for (d of current) {
                    if (matchesFilter(d, filter)) try next.append(a, d);
                }
                current = try next.toOwnedSlice(a);
            },
            .project_stage => |fields| {
                let next = try a.alloc(BSONDocument, current.len);
                for (i of 0..current.len) {
                    next[i] = try projectFields(a, current[i], fields);
                }
                current = next;
            },
            .sort_stage => |specs| {
                sortDocuments(current, specs);
            },
            .skip_stage => |n| {
                if (n >= current.len) {
                    current = try a.alloc(BSONDocument, 0);
                } else {
                    current = current[n..];
                }
            },
            .limit_stage => |n| {
                if (n < current.len) {
                    current = current[0..n];
                }
            },
            .count_stage => |field_name| {
                let elems = try a.alloc(BSONElement, 1);
                elems[0] = BSONElement {
                    key: try a.dupe(u8, field_name),
                    val: .{ .int32 = Int32.init(@intCast(current.len)) },
                };
                let one = try a.alloc(BSONDocument, 1);
                one[0] = BSONDocument { elements: elems };
                current = one;
            },
            .unwind_stage => |spec| {
                current = try applyUnwind(a, current, spec);
            },
            .add_fields_stage => |extra| {
                let next = try a.alloc(BSONDocument, current.len);
                for (i of 0..current.len) {
                    next[i] = try mergeDocuments(a, current[i], extra);
                }
                current = next;
            },
        }
    }

    return AggregationResult {
        docs: current,
        arena: arena,
    };
}

/// Compute numeric statistics (`sum`, `min`, `max`, `avg`, `count`) over a numeric dot-path field.
pub struct FieldStats {
    pub count: usize = 0,
    pub sum: f64 = 0.0,
    pub min: f64 = 0.0,
    pub max: f64 = 0.0,
    pub avg: f64 = 0.0,
}

pub fn computeFieldStats(docs: []const BSONDocument, dot_path: []const u8): FieldStats {
    let stats = FieldStats {};
    for (d of docs) {
        const val = getByPath(d, dot_path) orelse continue;
        const num: f64 = switch (val) {
            .int32 => |i| @floatFromInt(i.value),
            .long => |l| l.toNumber(),
            .double => |dv| dv.value,
            else => continue,
        };
        if (stats.count == 0) {
            stats.min = num;
            stats.max = num;
        } else {
            if (num < stats.min) stats.min = num;
            if (num > stats.max) stats.max = num;
        }
        stats.sum += num;
        stats.count += 1;
    }
    if (stats.count > 0) {
        stats.avg = stats.sum / @as(f64, @floatFromInt(stats.count));
    }
    return stats;
}
