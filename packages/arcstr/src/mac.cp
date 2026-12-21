// Comptime and runtime constructor helpers mirroring `arcstr/src/mac.rs`:
// `literal`, `literalSubstr`, `format`, `join`, and `concatAll`.

const std = @import("std");
import { ArcStrError, Range, isCharBoundary } from "./packed.cp";
import { ArcStr, Substr } from "./arc_str.cp";

/// Creates a zero-cost static `ArcStr` from a compile-time or static string literal.
///
/// Mirrors Rust's `arcstr::literal!("...")` macro.
pub fn literal(s: []const u8): ArcStr {
    return ArcStr.literal(s);
}

/// Creates a zero-cost static `Substr` from a string literal.
///
/// Mirrors Rust's `arcstr::literal_substr!("...")` macro.
pub fn literalSubstr(s: []const u8): Substr {
    return Substr.literal(s);
}

/// Creates a zero-cost static `Substr` covering byte range `[start, end)` of `s`.
///
/// Mirrors `arcstr::literal_substr!("...", start..end)`.
pub fn literalSubstrRange(s: []const u8, start: usize, end: usize): ArcStrError!Substr {
    if (start > end) {
        return ArcStrError.InvalidRange;
    }
    if (end > s.len || end > std.math.maxInt(u32)) {
        return ArcStrError.IndexOutOfBounds;
    }
    if (!isCharBoundary(s, start) || !isCharBoundary(s, end)) {
        return ArcStrError.NotCharBoundary;
    }
    return Substr.fromPartsUnchecked(ArcStr.literal(s), start, end);
}

/// Formats arguments into a newly allocated `ArcStr`.
///
/// Mirrors Rust's `arcstr::format!(...)` macro.
pub fn format(alloc: std.mem.Allocator, comptime fmt_str: []const u8, args: anytype): ArcStrError!ArcStr {
    const rendered = std.fmt.allocPrint(alloc, fmt_str, args) catch return ArcStrError.OutOfMemory;
    defer { unsafe { alloc.free(rendered); } }
    return ArcStr.fromSlice(alloc, rendered);
}

/// Formats arguments into a newly allocated `Substr`.
pub fn formatSubstr(alloc: std.mem.Allocator, comptime fmt_str: []const u8, args: anytype): ArcStrError!Substr {
    const arc = try format(alloc, fmt_str, args);
    return Substr.full(arc);
}

/// Joins a slice of byte slices with `sep` into a single-allocation `ArcStr`.
pub fn join(alloc: std.mem.Allocator, parts: []const []const u8, sep: []const u8): ArcStrError!ArcStr {
    if (parts.len == 0) {
        return ArcStr.new();
    }
    if (parts.len == 1) {
        return ArcStr.fromSlice(alloc, parts[0]);
    }
    let total: usize = 0;
    for (i of 0..parts.len) {
        total = std.math.add(usize, total, parts[i].len) catch return ArcStrError.LengthOverflow;
        if (i + 1 < parts.len) {
            total = std.math.add(usize, total, sep.len) catch return ArcStrError.LengthOverflow;
        }
    }
    if (total == 0) {
        return ArcStr.new();
    }
    const buf = unsafe { alloc.alloc(u8, total) } catch return ArcStrError.OutOfMemory;
    defer { unsafe { alloc.free(buf); } }
    let pos: usize = 0;
    for (i of 0..parts.len) {
        const part = parts[i];
        @memcpy(buf[pos .. pos + part.len], part);
        pos += part.len;
        if (i + 1 < parts.len && sep.len > 0) {
            @memcpy(buf[pos .. pos + sep.len], sep);
            pos += sep.len;
        }
    }
    return ArcStr.fromSlice(alloc, buf);
}

/// Joins a slice of `ArcStr` values with `sep` into a single `ArcStr`.
pub fn joinArcStrs(alloc: std.mem.Allocator, parts: []const ArcStr, sep: []const u8): ArcStrError!ArcStr {
    if (parts.len == 0) {
        return ArcStr.new();
    }
    if (parts.len == 1) {
        return parts[0].clone();
    }
    let total: usize = 0;
    for (i of 0..parts.len) {
        total = std.math.add(usize, total, parts[i].len()) catch return ArcStrError.LengthOverflow;
        if (i + 1 < parts.len) {
            total = std.math.add(usize, total, sep.len) catch return ArcStrError.LengthOverflow;
        }
    }
    if (total == 0) {
        return ArcStr.new();
    }
    const buf = unsafe { alloc.alloc(u8, total) } catch return ArcStrError.OutOfMemory;
    defer { unsafe { alloc.free(buf); } }
    let pos: usize = 0;
    for (i of 0..parts.len) {
        const s = parts[i].asStr();
        @memcpy(buf[pos .. pos + s.len], s);
        pos += s.len;
        if (i + 1 < parts.len && sep.len > 0) {
            @memcpy(buf[pos .. pos + sep.len], sep);
            pos += sep.len;
        }
    }
    return ArcStr.fromSlice(alloc, buf);
}

/// Concatenates all byte slices in `parts` without any separator.
pub fn concatAll(alloc: std.mem.Allocator, parts: []const []const u8): ArcStrError!ArcStr {
    return join(alloc, parts, "");
}

/// Returns a `Substr` slice from `arc` covering `bounds`.
pub fn sliceOf(arc: *const ArcStr, bounds: Range): ArcStrError!Substr {
    return arc.substrRange(bounds);
}

/// Snake-case alias for `literalSubstr`.
pub fn literal_substr(s: []const u8): Substr {
    return literalSubstr(s);
}
