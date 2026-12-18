// MongoDB BSON `$jsonSchema` Document Validator.
// Validates BSONDocument trees against schema constraints (bsonType, required, numeric bounds,
// string length, array length/uniqueness, enum values, nested properties, and additionalProperties).
const std = @import("std");
import { BSONDocument, BSONValue } from "./types.cp";
import { compareBSONValues } from "./bson_path.cp";
import { bsonValueTypeName } from "./bson_query.cp";

pub struct PropertySchema {
    pub name: []const u8,
    pub schema: *const BSONSchema,
}

/// Declarative MongoDB `$jsonSchema` definition for validating `BSONValue` / `BSONDocument`.
pub struct BSONSchema {
    pub bson_type: ([]const u8)? = null,
    pub bson_types: []const []const u8 = &.{},
    pub required: []const []const u8 = &.{},
    pub properties: []const PropertySchema = &.{},
    pub additional_properties: bool = true,
    pub items: (*const BSONSchema)? = null,
    pub minimum: f64? = null,
    pub maximum: f64? = null,
    pub exclusive_minimum: bool = false,
    pub exclusive_maximum: bool = false,
    pub min_length: usize? = null,
    pub max_length: usize? = null,
    pub min_items: usize? = null,
    pub max_items: usize? = null,
    pub unique_items: bool = false,
    pub enum_values: []const BSONValue = &.{},
    pub min_properties: usize? = null,
    pub max_properties: usize? = null,
}

/// Structured validation failure reporting the dot-path and reason.
pub struct SchemaViolation {
    pub path: []const u8,
    pub message: []const u8,
}

/// Arena-owned result of `validateBSONSchema`.
pub struct ValidationReport {
    pub valid: bool,
    pub violations: []const SchemaViolation,
    arena: std.heap.ArenaAllocator,

    pub fn deinit(*_) {
        _.arena.deinit();
    }
}

fn valueToF64Opt(val: BSONValue): f64? {
    return switch (val) {
        .int32 => |i| @floatFromInt(i.value),
        .long => |l| l.toNumber(),
        .double => |d| d.value,
        else => null,
    };
}

fn matchesSchemaType(val: BSONValue, want: []const u8): bool {
    const actual = bsonValueTypeName(val);
    if (std.mem.eql(u8, actual, want)) return true;
    if (std.mem.eql(u8, want, "number")) {
        return val == .int32 or val == .long or val == .double or val == .decimal128;
    }
    return false;
}

fn joinPath(arena: std.mem.Allocator, base: []const u8, seg: []const u8): ![]const u8 {
    if (base.len == 0) return try arena.dupe(u8, seg);
    return try std.fmt.allocPrint(arena, "{s}.{s}", .{ base, seg });
}

fn validateValueAt(
    arena: std.mem.Allocator,
    val: BSONValue,
    schema: *const BSONSchema,
    path: []const u8,
    violations: *std.ArrayListUnmanaged(SchemaViolation),
): !void {
    // 1. bsonType check
    if (bt := schema.bson_type) {
        if (!matchesSchemaType(val, bt)) {
            try violations.append(arena, SchemaViolation {
                path: try arena.dupe(u8, path),
                message: try std.fmt.allocPrint(arena, "expected bsonType '{s}', got '{s}'", .{ bt, bsonValueTypeName(val) }),
            });
            return;
        }
    }
    if (schema.bson_types.len > 0) {
        let matched = false;
        for (bt of schema.bson_types) {
            if (matchesSchemaType(val, bt)) { matched = true; break; }
        }
        if (!matched) {
            try violations.append(arena, SchemaViolation {
                path: try arena.dupe(u8, path),
                message: try std.fmt.allocPrint(arena, "unexpected bsonType '{s}'", .{ bsonValueTypeName(val) }),
            });
            return;
        }
    }

    // 2. enum check
    if (schema.enum_values.len > 0) {
        let matched = false;
        for (ev of schema.enum_values) {
            if (compareBSONValues(val, ev) == 0) { matched = true; break; }
        }
        if (!matched) {
            try violations.append(arena, SchemaViolation {
                path: try arena.dupe(u8, path),
                message: "value is not in allowed enum set",
            });
        }
    }

    // 3. Numeric bounds
    if (num := valueToF64Opt(val)) {
        if (min_v := schema.minimum) {
            const fail = if (schema.exclusive_minimum) num <= min_v else num < min_v;
            if (fail) {
                try violations.append(arena, SchemaViolation {
                    path: try arena.dupe(u8, path),
                    message: "number is below minimum",
                });
            }
        }
        if (max_v := schema.maximum) {
            const fail = if (schema.exclusive_maximum) num >= max_v else num > max_v;
            if (fail) {
                try violations.append(arena, SchemaViolation {
                    path: try arena.dupe(u8, path),
                    message: "number exceeds maximum",
                });
            }
        }
    }

    // 4. String length bounds
    if (val == .string) {
        if (min_l := schema.min_length) {
            if (val.string.len < min_l) {
                try violations.append(arena, SchemaViolation {
                    path: try arena.dupe(u8, path),
                    message: "string is shorter than minLength",
                });
            }
        }
        if (max_l := schema.max_length) {
            if (val.string.len > max_l) {
                try violations.append(arena, SchemaViolation {
                    path: try arena.dupe(u8, path),
                    message: "string exceeds maxLength",
                });
            }
        }
    }

    // 5. Array bounds, uniqueness, and item schema
    if (val == .array) {
        const arr = val.array;
        if (min_i := schema.min_items) {
            if (arr.len < min_i) {
                try violations.append(arena, SchemaViolation {
                    path: try arena.dupe(u8, path),
                    message: "array has fewer elements than minItems",
                });
            }
        }
        if (max_i := schema.max_items) {
            if (arr.len > max_i) {
                try violations.append(arena, SchemaViolation {
                    path: try arena.dupe(u8, path),
                    message: "array exceeds maxItems",
                });
            }
        }
        if (schema.unique_items and arr.len > 1) {
            let dup_found = false;
            for (i of 0..arr.len) {
                for (j of (i + 1)..arr.len) {
                    if (compareBSONValues(arr[i], arr[j]) == 0) {
                        dup_found = true;
                        break;
                    }
                }
                if (dup_found) break;
            }
            if (dup_found) {
                try violations.append(arena, SchemaViolation {
                    path: try arena.dupe(u8, path),
                    message: "array contains duplicate items",
                });
            }
        }
        if (item_schema := schema.items) {
            for (i of 0..arr.len) {
                const idx_s = try std.fmt.allocPrint(arena, "{d}", .{ i });
                const sub_path = try joinPath(arena, path, idx_s);
                try validateValueAt(arena, arr[i], item_schema, sub_path, violations);
            }
        }
    }

    // 6. Document required, property count, nested properties, additionalProperties
    if (val == .document) {
        const doc = val.document;
        if (min_p := schema.min_properties) {
            if (doc.elements.len < min_p) {
                try violations.append(arena, SchemaViolation {
                    path: try arena.dupe(u8, path),
                    message: "document has fewer fields than minProperties",
                });
            }
        }
        if (max_p := schema.max_properties) {
            if (doc.elements.len > max_p) {
                try violations.append(arena, SchemaViolation {
                    path: try arena.dupe(u8, path),
                    message: "document exceeds maxProperties",
                });
            }
        }
        for (req_key of schema.required) {
            if (!doc.has(req_key)) {
                const sub_path = try joinPath(arena, path, req_key);
                try violations.append(arena, SchemaViolation {
                    path: sub_path,
                    message: "missing required property",
                });
            }
        }
        for (prop of schema.properties) {
            if (fv := doc.get(prop.name)) {
                const sub_path = try joinPath(arena, path, prop.name);
                try validateValueAt(arena, fv, prop.schema, sub_path, violations);
            }
        }
        if (!schema.additional_properties) {
            for (el of doc.elements) {
                let declared = false;
                for (prop of schema.properties) {
                    if (std.mem.eql(u8, el.key, prop.name)) { declared = true; break; }
                }
                if (!declared) {
                    const sub_path = try joinPath(arena, path, el.key);
                    try violations.append(arena, SchemaViolation {
                        path: sub_path,
                        message: "additional property not allowed",
                    });
                }
            }
        }
    }
}

/// Validate a `BSONDocument` against a `BSONSchema`, returning an arena-owned `ValidationReport`.
pub fn validateBSONSchema(alloc: std.mem.Allocator, doc: BSONDocument, schema: *const BSONSchema): !ValidationReport {
    let arena = std.heap.ArenaAllocator.init(alloc);
    errdefer arena.deinit();
    const a = arena.allocator();
    let violations: std.ArrayListUnmanaged(SchemaViolation) = .empty;
    try validateValueAt(a, .{ .document = doc }, schema, "", &violations);
    const slice = try violations.toOwnedSlice(a);
    return ValidationReport {
        valid: slice.len == 0,
        violations: slice,
        arena: arena,
    };
}
