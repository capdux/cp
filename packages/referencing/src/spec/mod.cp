// packages/referencing/src/spec/mod.cp
// Common schema traversal types (`Children`, `ObjectAnalysis`, `ChildEntry`) and helpers.

const std = @import("std");
import { JsonValue, JsonField } from "cap:json";
import { Segments, Segment } from "../segments.cp";
import { LocationSegment } from "../path.cp";

/// How a keyword's value holds subschemas.
pub enum Children {
    None,
    /// The value itself is a subschema.
    Single,
    /// Every item of an array value is a subschema.
    Array,
    /// Every member of an object value is a subschema.
    Object,
    /// Every object-valued member of an object value is a subschema (e.g. `dependencies`).
    ObjectOfObjects,
}

/// What the registry crawl reads from a single schema object.
pub struct ObjectAnalysis {
    id: ([]const u8)? = null,
    has_anchor: bool = false,
    dollar_ref: ([]const u8)? = null,
    meta_schema: ([]const u8)? = null,
}

/// A discovered child subschema of a schema object, along with its keyword and optional child segment.
pub struct ChildEntry {
    keyword: []const u8 = "",
    has_segment: bool = false,
    segment: LocationSegment = .{},
    value: JsonValue = .{},
}

/// A conditional branch (`then` / `else`) is ignored unless its schema also has an `if` keyword.
pub fn isIgnoredConditionalBranch(contents: JsonValue, key: []const u8): bool {
    if (!std.mem.eql(u8, key, "then") && !std.mem.eql(u8, key, "else")) {
        return false;
    }
    return contents.get("if") == null;
}

/// Analyze a schema object for Draft 2019-09 and Draft 2020-12.
pub fn analyzeObjectModern(contents: JsonValue, dynamic_anchor: bool): ObjectAnalysis {
    let analysis = ObjectAnalysis{};
    const fields = contents.asObject() ?? return analysis;
    for (field of fields) {
        if (std.mem.eql(u8, field.key, "$id")) {
            analysis.id = field.value.asString();
        } else if (std.mem.eql(u8, field.key, "$anchor")) {
            if (field.value.isString()) analysis.has_anchor = true;
        } else if (dynamic_anchor && std.mem.eql(u8, field.key, "$dynamicAnchor")) {
            if (field.value.isString()) analysis.has_anchor = true;
        } else if (std.mem.eql(u8, field.key, "$ref")) {
            analysis.dollar_ref = field.value.asString();
        } else if (std.mem.eql(u8, field.key, "$schema")) {
            analysis.meta_schema = field.value.asString();
        }
    }
    return analysis;
}

/// Analyze a schema object for Draft 4, 6, and 7.
/// In these drafts anchors are encoded as `#name` in `id` / `$id`, and `$ref` suppresses the ID.
pub fn analyzeObjectClassic(contents: JsonValue, id_key: []const u8): ObjectAnalysis {
    let raw_id: ([]const u8)? = null;
    let dollar_ref: ([]const u8)? = null;
    let meta_schema: ([]const u8)? = null;

    const fields = contents.asObject() ?? return ObjectAnalysis{};
    for (field of fields) {
        if (std.mem.eql(u8, field.key, id_key)) {
            raw_id = field.value.asString();
        } else if (std.mem.eql(u8, field.key, "$ref")) {
            dollar_ref = field.value.asString();
        } else if (std.mem.eql(u8, field.key, "$schema")) {
            meta_schema = field.value.asString();
        }
    }

    let has_anchor = false;
    let id: ([]const u8)? = null;
    if (rid := raw_id) {
        if (rid.len > 0 && rid[0] == '#') {
            has_anchor = true;
        } else if (dollar_ref == null) {
            id = rid;
        }
    }

    return ObjectAnalysis{
        id: id,
        has_anchor: has_anchor,
        dollar_ref: dollar_ref,
        meta_schema: meta_schema,
    };
}

/// Helper: check if `needle` is in a slice of string literals.
pub fn strSliceContains(haystack: []const []const u8, needle: []const u8): bool {
    for (item of haystack) {
        if (std.mem.eql(u8, item, needle)) return true;
    }
    return false;
}

/// Shared subschema check for Draft 4, 6, 7, and 2019-09 (handling `items` and `dependencies`).
pub fn isSubschemaWithItemsAndDependencies(
    segments: Segments,
    contents: JsonValue,
    in_value: []const []const u8,
    in_child: []const []const u8,
): bool {
    let iter = segments.iter();
    while (seg := iter.next()) {
        if (seg.isKey()) {
            const key = seg.key;
            if ((std.mem.eql(u8, key, "items") || std.mem.eql(u8, key, "dependencies")) && contents.isObject()) {
                return true;
            }
            if (!strSliceContains(in_value, key)) {
                if (!strSliceContains(in_child, key) || iter.next() == null) {
                    return false;
                }
            }
        }
    }
    return true;
}

/// Collect direct subschema values for a schema object using a draft-specific `childrenFn`.
pub fn collectSubresources(
    allocator: std.mem.Allocator,
    contents: JsonValue,
    childrenFn: fn([]const u8, JsonValue) Children,
): ([]JsonValue)! {
    let out = std.ArrayList(JsonValue).empty;
    errdefer out.deinit(allocator);
    const fields = contents.asObject() ?? return out.toOwnedSlice(allocator);
    for (field of fields) {
        const kind = childrenFn(field.key, field.value);
        switch (kind) {
            .None => {},
            .Single => try out.append(allocator, field.value),
            .Array => {
                if (arr := field.value.asArray()) {
                    for (item of arr) {
                        try out.append(allocator, item);
                    }
                }
            },
            .Object => {
                if (obj := field.value.asObject()) {
                    for (member of obj) {
                        try out.append(allocator, member.value);
                    }
                }
            },
            .ObjectOfObjects => {
                if (obj := field.value.asObject()) {
                    for (member of obj) {
                        if (member.value.isObject()) {
                            try out.append(allocator, member.value);
                        }
                    }
                }
            },
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Collect child subschemas with their keyword & pointer segment metadata.
pub fn collectChildEntries(
    allocator: std.mem.Allocator,
    contents: JsonValue,
    childrenFn: fn([]const u8, JsonValue) Children,
): ([]ChildEntry)! {
    let out = std.ArrayList(ChildEntry).empty;
    errdefer out.deinit(allocator);
    const fields = contents.asObject() ?? return out.toOwnedSlice(allocator);
    for (field of fields) {
        const kind = childrenFn(field.key, field.value);
        switch (kind) {
            .None => {},
            .Single => {
                try out.append(allocator, ChildEntry{
                    keyword: field.key,
                    has_segment: false,
                    segment: .{},
                    value: field.value,
                });
            },
            .Array => {
                if (arr := field.value.asArray()) {
                    for (i of 0..arr.len) {
                        try out.append(allocator, ChildEntry{
                            keyword: field.key,
                            has_segment: true,
                            segment: LocationSegment.fromIndex(i),
                            value: arr[i],
                        });
                    }
                }
            },
            .Object => {
                if (obj := field.value.asObject()) {
                    for (member of obj) {
                        try out.append(allocator, ChildEntry{
                            keyword: field.key,
                            has_segment: true,
                            segment: LocationSegment.fromKey(member.key),
                            value: member.value,
                        });
                    }
                }
            },
            .ObjectOfObjects => {
                if (obj := field.value.asObject()) {
                    for (member of obj) {
                        if (member.value.isObject()) {
                            try out.append(allocator, ChildEntry{
                                keyword: field.key,
                                has_segment: true,
                                segment: LocationSegment.fromKey(member.key),
                                value: member.value,
                            });
                        }
                    }
                }
            },
        }
    }
    return out.toOwnedSlice(allocator);
}
