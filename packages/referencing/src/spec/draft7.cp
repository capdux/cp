// packages/referencing/src/spec/draft7.cp
// JSON Schema Draft 7 subresource traversal and identification rules.

const std = @import("std");
import { JsonValue } from "cap:json";
import { Segments } from "../segments.cp";
import { Children, isSubschemaWithItemsAndDependencies, collectSubresources } from "./mod.cp";
import { legacyDollarId } from "./ids.cp";

pub const IN_VALUE: [8][]const u8 = [
    "additionalItems",
    "additionalProperties",
    "contains",
    "else",
    "if",
    "not",
    "propertyNames",
    "then",
];

pub const IN_CHILD: [6][]const u8 = [
    "allOf",
    "anyOf",
    "oneOf",
    "definitions",
    "patternProperties",
    "properties",
];

/// Extract the Draft 7 schema identifier (`$id`).
pub fn idOf(contents: JsonValue): ([]const u8)? {
    return legacyDollarId(contents);
}

/// Determine how `key`'s value holds subschemas in Draft 7.
pub fn children(key: []const u8, value: JsonValue): Children {
    if (std.mem.eql(u8, key, "items")) {
        if (value.isArray()) return .Array;
        return .Single;
    }
    if (std.mem.eql(u8, key, "additionalItems") ||
        std.mem.eql(u8, key, "additionalProperties") ||
        std.mem.eql(u8, key, "contains") ||
        std.mem.eql(u8, key, "else") ||
        std.mem.eql(u8, key, "if") ||
        std.mem.eql(u8, key, "not") ||
        std.mem.eql(u8, key, "propertyNames") ||
        std.mem.eql(u8, key, "then"))
    {
        return .Single;
    }
    if (std.mem.eql(u8, key, "allOf") ||
        std.mem.eql(u8, key, "anyOf") ||
        std.mem.eql(u8, key, "oneOf"))
    {
        return .Array;
    }
    if (std.mem.eql(u8, key, "definitions") ||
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

/// Collect direct subresources of a Draft 7 schema object.
pub fn subresourcesOf(allocator: std.mem.Allocator, contents: JsonValue): ([]JsonValue)! {
    return collectSubresources(allocator, contents, children);
}

/// Check whether `contents` reached via `segments` is a subschema in Draft 7.
pub fn isSubschema(segments: Segments, contents: JsonValue): bool {
    return isSubschemaWithItemsAndDependencies(segments, contents, &IN_VALUE, &IN_CHILD);
}

/// Alias for `isSubschema` matching `maybe_in_subresource` naming.
pub fn maybeInSubresource(segments: Segments, contents: JsonValue): bool {
    return isSubschema(segments, contents);
}
