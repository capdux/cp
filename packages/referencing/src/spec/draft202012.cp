// packages/referencing/src/spec/draft202012.cp
// JSON Schema Draft 2020-12 subresource traversal and identification rules.

const std = @import("std");
import { JsonValue } from "cap:json";
import { Segments } from "../segments.cp";
import { Children, strSliceContains, collectSubresources } from "./mod.cp";
import { dollarId } from "./ids.cp";

pub const IN_VALUE: [11][]const u8 = [
    "additionalProperties",
    "contains",
    "contentSchema",
    "else",
    "if",
    "items",
    "not",
    "propertyNames",
    "then",
    "unevaluatedItems",
    "unevaluatedProperties",
];

pub const IN_CHILD: [9][]const u8 = [
    "allOf",
    "anyOf",
    "oneOf",
    "prefixItems",
    "$defs",
    "definitions",
    "dependentSchemas",
    "patternProperties",
    "properties",
];

/// Extract the Draft 2020-12 schema identifier (`$id`).
pub fn idOf(contents: JsonValue): ([]const u8)? {
    return dollarId(contents);
}

/// Determine how `key`'s value holds subschemas in Draft 2020-12.
pub fn children(key: []const u8, _value: JsonValue): Children {
    * = _value;
    if (std.mem.eql(u8, key, "additionalProperties") ||
        std.mem.eql(u8, key, "contains") ||
        std.mem.eql(u8, key, "contentSchema") ||
        std.mem.eql(u8, key, "else") ||
        std.mem.eql(u8, key, "if") ||
        std.mem.eql(u8, key, "items") ||
        std.mem.eql(u8, key, "not") ||
        std.mem.eql(u8, key, "propertyNames") ||
        std.mem.eql(u8, key, "then") ||
        std.mem.eql(u8, key, "unevaluatedItems") ||
        std.mem.eql(u8, key, "unevaluatedProperties"))
    {
        return .Single;
    }
    if (std.mem.eql(u8, key, "allOf") ||
        std.mem.eql(u8, key, "anyOf") ||
        std.mem.eql(u8, key, "oneOf") ||
        std.mem.eql(u8, key, "prefixItems"))
    {
        return .Array;
    }
    if (std.mem.eql(u8, key, "$defs") ||
        std.mem.eql(u8, key, "definitions") ||
        std.mem.eql(u8, key, "dependentSchemas") ||
        std.mem.eql(u8, key, "patternProperties") ||
        std.mem.eql(u8, key, "properties"))
    {
        return .Object;
    }
    return .None;
}

/// Collect direct subresources of a Draft 2020-12 schema object.
pub fn subresourcesOf(allocator: std.mem.Allocator, contents: JsonValue): ([]JsonValue)! {
    return collectSubresources(allocator, contents, children);
}

/// Check whether a location reached via `segments` is a subschema in Draft 2020-12.
pub fn isSubschema(segments: Segments): bool {
    let iter = segments.iter();
    while (seg := iter.next()) {
        if (seg.isKey()) {
            const key = seg.key;
            if (!strSliceContains(&IN_VALUE, key)) {
                if (!strSliceContains(&IN_CHILD, key) || iter.next() == null) {
                    return false;
                }
            }
        }
    }
    return true;
}

/// Alias for `isSubschema` matching `maybe_in_subresource` naming.
pub fn maybeInSubresource(segments: Segments, _contents: JsonValue): bool {
    * = _contents;
    return isSubschema(segments);
}
