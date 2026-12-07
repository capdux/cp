// packages/referencing/src/spec/draft4.cp
// JSON Schema Draft 4 subresource traversal and identification rules.

const std = @import("std");
import { JsonValue } from "cap:json";
import { Segments } from "../segments.cp";
import { Children, isSubschemaWithItemsAndDependencies, collectSubresources } from "./mod.cp";
import { legacyId } from "./ids.cp";

pub const IN_VALUE: [3][]const u8 = [
    "additionalItems",
    "additionalProperties",
    "not",
];

pub const IN_CHILD: [6][]const u8 = [
    "allOf",
    "anyOf",
    "oneOf",
    "definitions",
    "patternProperties",
    "properties",
];

/// Extract the Draft 4 schema identifier (`id`).
pub fn idOf(contents: JsonValue): ([]const u8)? {
    return legacyId(contents);
}

/// Determine how `key`'s value holds subschemas in Draft 4.
pub fn children(key: []const u8, value: JsonValue): Children {
    if (std.mem.eql(u8, key, "items")) {
        if (value.isArray()) return .Array;
        return .Single;
    }
    if (std.mem.eql(u8, key, "additionalItems") || std.mem.eql(u8, key, "additionalProperties")) {
        if (value.isObject()) return .Single;
        return .None;
    }
    if (std.mem.eql(u8, key, "contains") ||
        std.mem.eql(u8, key, "contentSchema") ||
        std.mem.eql(u8, key, "else") ||
        std.mem.eql(u8, key, "if") ||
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
    if (std.mem.eql(u8, key, "dependencies")) {
        return .ObjectOfObjects;
    }
    return .None;
}

/// Collect direct subresources of a Draft 4 schema object.
pub fn subresourcesOf(allocator: std.mem.Allocator, contents: JsonValue): ([]JsonValue)! {
    return collectSubresources(allocator, contents, children);
}

/// Check whether `contents` reached via `segments` is a subschema in Draft 4.
pub fn isSubschema(segments: Segments, contents: JsonValue): bool {
    return isSubschemaWithItemsAndDependencies(segments, contents, &IN_VALUE, &IN_CHILD);
}

/// Alias for `isSubschema` matching `maybe_in_subresource` naming.
pub fn maybeInSubresource(segments: Segments, contents: JsonValue): bool {
    return isSubschema(segments, contents);
}
