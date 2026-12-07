// packages/referencing/src/pointer.cp
// RFC 6901 JSON Pointer parsing, unescaping, escaping, and document resolution.

const std = @import("std");
import { JsonValue, JsonTag, parseArrayIndex } from "cap:json";
import { Location, LocationSegment, writeEscapedStr, writeIndex } from "./path.cp";

/// Parse an RFC 6901 JSON Pointer array index: `"0"` or `[1-9][0-9]*`.
/// Rejects leading `+`, leading `0` (except `"0"`), and non-digits.
pub fn parseIndex(s: []const u8): usize? {
    return parseArrayIndex(s);
}

/// Unescape a JSON Pointer segment by converting `~1` to `/` and `~0` to `~`.
/// Mirrors upstream `referencing::unescape_segment`:
/// any `~` not followed by `0` or `1` is preserved verbatim.
pub fn unescapeSegment(allocator: std.mem.Allocator, segment: []const u8): ([]u8)! {
    const first_tilde = std.mem.indexOfScalar(u8, segment, '~');
    if (first_tilde == null) {
        return allocator.dupe(u8, segment);
    }

    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(allocator);
    try buf.ensureTotalCapacity(allocator, segment.len);

    let i: usize = 0;
    while (i < segment.len) {
        if (segment[i] == '~') {
            if (i + 1 < segment.len) {
                const next = segment[i + 1];
                if (next == '1') {
                    try buf.append(allocator, '/');
                    i += 2;
                    continue;
                } else if (next == '0') {
                    try buf.append(allocator, '~');
                    i += 2;
                    continue;
                }
            }
            try buf.append(allocator, '~');
            i += 1;
        } else {
            try buf.append(allocator, segment[i]);
            i += 1;
        }
    }

    return buf.toOwnedSlice(allocator);
}

/// Escape a JSON Pointer segment by converting `~` to `~0` and `/` to `~1`.
pub fn escapeSegment(allocator: std.mem.Allocator, segment: []const u8): ([]u8)! {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(allocator);
    try writeEscapedStr(allocator, *buf, segment);
    return buf.toOwnedSlice(allocator);
}

/// Compare an unescaped object key against an escaped JSON Pointer token without allocation.
pub fn keyEqualsEscapedToken(key: []const u8, token: []const u8): bool {
    if (std.mem.indexOfScalar(u8, token, '~') == null) {
        return std.mem.eql(u8, key, token);
    }
    let ki: usize = 0;
    let ti: usize = 0;
    while (ti < token.len) {
        if (ki >= key.len) return false;
        let expected = token[ti];
        if (expected == '~' && ti + 1 < token.len) {
            const next = token[ti + 1];
            if (next == '0') {
                expected = '~';
                ti += 2;
            } else if (next == '1') {
                expected = '/';
                ti += 2;
            } else {
                ti += 1;
            }
        } else {
            ti += 1;
        }
        if (key[ki] != expected) return false;
        ki += 1;
    }
    return ki == key.len;
}

/// Kind of a parsed JSON Pointer segment.
pub enum ParsedPointerSegmentKind {
    Key,
    Index,
}

/// A single pre-parsed segment in a `JsonPointer` (`ParsedPointer`).
pub struct ParsedPointerSegment {
    kind: ParsedPointerSegmentKind = .Key,
    key: []const u8 = "",
    index: usize = 0,
    owned_key: bool = false,

    pub static fn fromKey(k: []const u8): ParsedPointerSegment {
        return ParsedPointerSegment{
            kind: .Key,
            key: k,
            index: 0,
            owned_key: false,
        };
    }

    pub static fn fromOwnedKey(k: []const u8): ParsedPointerSegment {
        return ParsedPointerSegment{
            kind: .Key,
            key: k,
            index: 0,
            owned_key: true,
        };
    }

    pub static fn fromIndex(idx: usize): ParsedPointerSegment {
        return ParsedPointerSegment{
            kind: .Index,
            key: "",
            index: idx,
            owned_key: false,
        };
    }

    pub fn isKey(): bool {
        return _.kind == .Key;
    }

    pub fn isIndex(): bool {
        return _.kind == .Index;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned_key && _.key.len > 0) {
            allocator.free(_.key);
            _.key = "";
            _.owned_key = false;
        }
    }

    /// Resolve one step from `target` according to this segment.
    /// A numeric index also matches an object key (e.g. `/responses/200`),
    /// matching upstream `ParsedPointerSegment::step`.
    pub fn step(target: JsonValue): JsonValue? {
        if (_.kind == .Key) {
            if (target.tag == .Object) {
                return target.get(_.key);
            }
            return null;
        }
        if (target.tag == .Array) {
            return target.getIndex(_.index);
        }
        if (target.tag == .Object) {
            let tmp: [32]u8 = undefined;
            const num_str = std.fmt.bufPrint(&tmp, "{d}", .{_.index}) catch return null;
            return target.get(num_str);
        }
        return null;
    }

    pub fn equals(other: ParsedPointerSegment): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .Key => std.mem.eql(u8, _.key, other.key),
            .Index => _.index == other.index,
        };
    }
}

/// Pre-parsed RFC 6901 JSON Pointer for fast repeated lookups against JSON documents.
pub struct JsonPointer {
    allocator: std.mem.Allocator,
    segments: std.ArrayList(ParsedPointerSegment),

    pub static fn init(allocator: std.mem.Allocator): JsonPointer {
        return JsonPointer{
            allocator: allocator,
            segments: std.ArrayList(ParsedPointerSegment).empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.segments.items.len) {
            _.segments.items[i].deinit(_.allocator);
        }
        _.segments.deinit(_.allocator);
    }

    /// Parse an RFC 6901 JSON Pointer string (e.g. `""`, `"/a/0/b~1c"`).
    /// Returns `null` if non-empty and does not start with `/`.
    pub static fn fromJsonPointer(allocator: std.mem.Allocator, ptr: []const u8): JsonPointer? {
        let out = JsonPointer.init(allocator);
        if (ptr.len == 0) {
            return out;
        }
        if (ptr[0] != '/') {
            out.deinit();
            return null;
        }

        let pos: usize = 1;
        while (true) {
            let next_slash = pos;
            while (next_slash < ptr.len && ptr[next_slash] != '/') {
                next_slash += 1;
            }
            const raw_tok = ptr[pos..next_slash];
            const unescaped = unescapeSegment(allocator, raw_tok) catch {
                out.deinit();
                return null;
            };
            if (idx := parseIndex(unescaped)) {
                allocator.free(unescaped);
                out.segments.append(allocator, ParsedPointerSegment.fromIndex(idx)) catch {
                    out.deinit();
                    return null;
                };
            } else {
                out.segments.append(allocator, ParsedPointerSegment.fromOwnedKey(unescaped)) catch {
                    allocator.free(unescaped);
                    out.deinit();
                    return null;
                };
            }

            if (next_slash >= ptr.len) break;
            pos = next_slash + 1;
        }
        return out;
    }

    /// Build a `JsonPointer` from a `Location` (`JsonPointerNode`).
    pub static fn fromLocation(allocator: std.mem.Allocator, loc: Location): JsonPointer! {
        let out = JsonPointer.init(allocator);
        errdefer out.deinit();
        for (seg of loc.asSlice()) {
            if (seg.isKey()) {
                const dup = try allocator.dupe(u8, seg.key);
                try out.segments.append(allocator, ParsedPointerSegment.fromOwnedKey(dup));
            } else {
                try out.segments.append(allocator, ParsedPointerSegment.fromIndex(seg.index));
            }
        }
        return out;
    }

    pub fn len(): usize {
        return _.segments.items.len;
    }

    pub fn isEmpty(): bool {
        return _.segments.items.len == 0;
    }

    pub fn get(idx: usize): ParsedPointerSegment? {
        if (idx >= _.segments.items.len) return null;
        return _.segments.items[idx];
    }

    pub fn lookup(document: JsonValue): JsonValue? {
        let cur = document;
        for (seg of _.segments.items) {
            cur = seg.step(cur) ?? return null;
        }
        return cur;
    }

    pub fn toString(allocator: std.mem.Allocator): ([]u8)! {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(allocator);
        for (seg of _.segments.items) {
            try buf.append(allocator, '/');
            if (seg.isKey()) {
                try writeEscapedStr(allocator, *buf, seg.key);
            } else {
                try writeIndex(allocator, *buf, seg.index);
            }
        }
        return buf.toOwnedSlice(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): JsonPointer! {
        let out = JsonPointer.init(allocator);
        errdefer out.deinit();
        for (seg of _.segments.items) {
            if (seg.isKey()) {
                const dup = try allocator.dupe(u8, seg.key);
                try out.segments.append(allocator, ParsedPointerSegment.fromOwnedKey(dup));
            } else {
                try out.segments.append(allocator, ParsedPointerSegment.fromIndex(seg.index));
            }
        }
        return out;
    }

    pub fn equals(other: JsonPointer): bool {
        if (_.segments.items.len != other.segments.items.len) return false;
        for (i of 0.._.segments.items.len) {
            if (!_.segments.items[i].equals(other.segments.items[i])) return false;
        }
        return true;
    }
}

/// Alias matching upstream internal name `ParsedPointer`.
pub type ParsedPointer = JsonPointer;

/// Look up a value in `document` by an RFC 6901 JSON Pointer string.
/// Zero-allocation fast path matching upstream `referencing::pointer`.
pub fn pointerResolve(document: JsonValue, ptr: []const u8): JsonValue? {
    if (ptr.len == 0) return document;
    if (ptr[0] != '/') return null;

    let cur = document;
    let pos: usize = 1;
    while (true) {
        let next_slash = pos;
        while (next_slash < ptr.len && ptr[next_slash] != '/') {
            next_slash += 1;
        }
        const raw_tok = ptr[pos..next_slash];

        if (cur.tag == .Object) {
            let found: JsonValue? = null;
            for (field of cur.obj_val) {
                if (keyEqualsEscapedToken(field.key, raw_tok)) {
                    found = field.value;
                    break;
                }
            }
            cur = found ?? return null;
        } else if (cur.tag == .Array) {
            const idx = parseIndex(raw_tok) ?? return null;
            cur = cur.getIndex(idx) ?? return null;
        } else {
            return null;
        }

        if (next_slash >= ptr.len) break;
        pos = next_slash + 1;
    }
    return cur;
}

/// Alias for `pointerResolve` for explicit JSON value pointer resolution.
pub fn resolvePointerOnValue(document: JsonValue, ptr: []const u8): JsonValue? {
    return pointerResolve(document, ptr);
}
