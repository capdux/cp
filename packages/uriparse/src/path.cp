// RFC 3986 Section 3.3 Path & Segment components + Section 5.2.4 remove_dot_segments.
// Mirrors uriparse/src/path.rs.
const std = @import("std");
import {
    percentEncodedEquality,
    percentEncodedHash,
    normalizePercentEncoded,
    validatePercentEncodedSlice,
} from "./utility.cp";

pub error PathError {
    InvalidCharacter,
    InvalidPercentEncoding,
    StartsWithDoubleSlash,
    EmptySegment,
    OutOfMemory,
}

/// A single RFC 3986 path segment (`*pchar`).
pub struct Segment {
    pub raw: []const u8,
    pub owned: ([]u8)?,
    pub alloc: std.mem.Allocator?,
    pub normalized: bool,

    pub static fn parse(value: []const u8): PathError!Segment {
        let norm = true;
        if (!validatePercentEncodedSlice(value, true, true, true, false, false, &norm)) {
            return PathError.InvalidCharacter;
        }
        return Segment {
            raw: value,
            owned: null,
            alloc: null,
            normalized: norm,
        };
    }

    pub static fn empty(): Segment {
        return Segment { raw: "", owned: null, alloc: null, normalized: true };
    }

    pub static fn dot(): Segment {
        return Segment { raw: ".", owned: null, alloc: null, normalized: true };
    }

    pub static fn dotDot(): Segment {
        return Segment { raw: "..", owned: null, alloc: null, normalized: true };
    }

    pub fn deinit(*_) {
        if (buf := _.owned) {
            if (a := _.alloc) a.free(buf);
            _.owned = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Segment {
        const dup = try alloc.dupe(u8, _.raw);
        return Segment { raw: dup, owned: dup, alloc: alloc, normalized: _.normalized };
    }

    pub fn asStr(): []const u8 { return _.raw; }
    pub fn isEmpty(): bool { return _.raw.len == 0; }
    pub fn isDot(): bool { return percentEncodedEquality(_.raw, ".", true); }
    pub fn isDotDot(): bool { return percentEncodedEquality(_.raw, "..", true); }
    pub fn isNormalized(): bool { return _.normalized; }

    pub fn normalize(*_, alloc: std.mem.Allocator): !void {
        if (_.normalized) return;
        const norm_s = try normalizePercentEncoded(alloc, _.raw, true);
        if (buf := _.owned) {
            if (a := _.alloc) a.free(buf);
        }
        _.raw = norm_s;
        _.owned = norm_s;
        _.alloc = alloc;
        _.normalized = true;
    }

    pub fn eql(other: Segment): bool {
        return percentEncodedEquality(_.raw, other.raw, true);
    }

    pub fn eqlStr(s: []const u8): bool {
        return percentEncodedEquality(_.raw, s, true);
    }

    pub fn hashVal(): u64 {
        return percentEncodedHash(_.raw, true);
    }
}

/// RFC 3986 Section 3.3 Path component (`is_absolute` + list of `Segment`s).
pub struct Path {
    pub alloc: std.mem.Allocator,
    pub absolute: bool,
    pub segments_list: std.ArrayListUnmanaged(Segment),
    pub normalized: bool,

    pub static fn empty(alloc: std.mem.Allocator): Path {
        return Path {
            alloc: alloc,
            absolute: false,
            segments_list: .empty,
            normalized: true,
        };
    }

    pub static fn root(alloc: std.mem.Allocator): !Path {
        let p = Path {
            alloc: alloc,
            absolute: true,
            segments_list: .empty,
            normalized: true,
        };
        try p.segments_list.append(alloc, Segment.empty());
        return p;
    }

    /// Parses an RFC 3986 path string into owned `Segment`s.
    pub static fn parse(alloc: std.mem.Allocator, value: []const u8): !Path {
        let p = Path {
            alloc: alloc,
            absolute: false,
            segments_list: .empty,
            normalized: true,
        };
        errdefer p.deinit();

        if (value.len == 0) {
            return p;
        }

        let slice = value;
        if (slice[0] == '/') {
            p.absolute = true;
            slice = slice[1..];
        }

        let it = std.mem.splitScalar(u8, slice, '/');
        while (part := it.next()) {
            const seg = try Segment.parse(part);
            if (!seg.isNormalized() || seg.isDot() || seg.isDotDot()) {
                p.normalized = false;
            }
            const cloned = try seg.clone(alloc);
            try p.segments_list.append(alloc, cloned);
        }
        return p;
    }

    pub fn deinit(*_) {
        for (i of 0.._.segments_list.items.len) {
            _.segments_list.items[i].deinit();
        }
        _.segments_list.deinit(_.alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !Path {
        let out = Path {
            alloc: alloc,
            absolute: _.absolute,
            segments_list: .empty,
            normalized: _.normalized,
        };
        errdefer out.deinit();
        for (i of 0.._.segments_list.items.len) {
            try out.segments_list.append(alloc, try _.segments_list.items[i].clone(alloc));
        }
        return out;
    }

    pub fn isAbsolute(): bool { return _.absolute; }
    pub fn isRelative(): bool { return !_.absolute; }
    pub fn isNormalized(): bool { return _.normalized; }
    pub fn len(): usize { return _.segments_list.items.len; }
    pub fn isEmpty(): bool { return !_.absolute && _.segments_list.items.len == 0; }

    pub fn segments(): []const Segment {
        return _.segments_list.items;
    }

    pub fn setAbsolute(*_, abs: bool) {
        _.absolute = abs;
    }

    /// Appends a segment to this path (validating RFC 3986 pchar rules).
    pub fn push(*_, seg_str: []const u8): !void {
        const seg = try Segment.parse(seg_str);
        if (!seg.isNormalized() || seg.isDot() || seg.isDotDot()) {
            _.normalized = false;
        }
        const cloned = try seg.clone(_.alloc);
        try _.segments_list.append(_.alloc, cloned);
    }

    /// Removes and frees the last segment of this path, returning true if one existed.
    pub fn pop(*_): bool {
        if (_.segments_list.items.len == 0) return false;
        let last = _.segments_list.pop().?;
        last.deinit();
        return true;
    }

    pub fn clear(*_) {
        for (i of 0.._.segments_list.items.len) {
            _.segments_list.items[i].deinit();
        }
        _.segments_list.clearRetainingCapacity();
        _.normalized = true;
    }

    /// RFC 3986 Section 5.2.4 `remove_dot_segments` algorithm applied in place.
    pub fn removeDotSegments(*_): !void {
        let out: std.ArrayListUnmanaged(Segment) = .empty;
        errdefer {
            for (i of 0..out.items.len) out.items[i].deinit();
            out.deinit(_.alloc);
        }

        const total = _.segments_list.items.len;
        let was_dir_dot = false;
        for (i of 0..total) {
            const seg = _.segments_list.items[i];
            if (seg.isDot()) {
                was_dir_dot = (i + 1 == total);
                continue;
            }
            if (seg.isDotDot()) {
                was_dir_dot = (i + 1 == total);
                if (out.items.len > 0) {
                    const last = out.items[out.items.len - 1];
                    if (_.absolute || !last.isDotDot()) {
                        let popped = out.pop().?;
                        popped.deinit();
                    } else {
                        try out.append(_.alloc, try seg.clone(_.alloc));
                    }
                } else if (!_.absolute) {
                    try out.append(_.alloc, try seg.clone(_.alloc));
                }
                continue;
            }
            was_dir_dot = false;
            try out.append(_.alloc, try seg.clone(_.alloc));
        }

        // Preserve trailing slash when input ended with `.` or `..` (e.g. `/a/b/.` -> `/a/b/`, `/a/b/..` -> `/a/`)
        if (was_dir_dot && (_.absolute || out.items.len > 0)) {
            if (out.items.len == 0 || !out.items[out.items.len - 1].isEmpty()) {
                try out.append(_.alloc, Segment.empty());
            }
        }

        // Replace segments_list with normalized output
        for (i of 0.._.segments_list.items.len) {
            _.segments_list.items[i].deinit();
        }
        _.segments_list.deinit(_.alloc);
        _.segments_list = out;
    }

    /// Normalizes every segment's percent-encoding and removes `.` / `..` dot segments.
    pub fn normalize(*_): !void {
        for (i of 0.._.segments_list.items.len) {
            try _.segments_list.items[i].normalize(_.alloc);
        }
        try _.removeDotSegments();
        _.normalized = true;
    }

    /// Writes the serialized path string into `out`.
    pub fn writeTo(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
        if (_.absolute) {
            try out.append(alloc, '/');
        }
        for (i of 0.._.segments_list.items.len) {
            if (i > 0) try out.append(alloc, '/');
            try out.appendSlice(alloc, _.segments_list.items[i].asStr());
        }
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.writeTo(&out, alloc);
        return try out.toOwnedSlice(alloc);
    }

    pub fn eql(other: Path): bool {
        if (_.absolute != other.absolute) return false;
        if (_.segments_list.items.len != other.segments_list.items.len) return false;
        for (i of 0.._.segments_list.items.len) {
            if (!_.segments_list.items[i].eql(other.segments_list.items[i])) return false;
        }
        return true;
    }
}

/// RFC 3986 Section 5.2.3 Merge Paths: merges a relative path `rel` onto `base_path`
/// (taking into account whether the base URI has an authority).
pub fn mergePaths(alloc: std.mem.Allocator, base_has_authority: bool, base_path: *const Path, rel_path: *const Path): !Path {
    if (base_has_authority && base_path.isEmpty()) {
        let res = try rel_path.clone(alloc);
        res.absolute = true;
        return res;
    }
    let res = try base_path.clone(alloc);
    errdefer res.deinit();
    // Discard characters after the right-most "/" in base_path (i.e. pop the last segment)
    if (res.segments_list.items.len > 0) {
        * = res.pop();
    }
    for (i of 0..rel_path.segments_list.items.len) {
        try res.segments_list.append(alloc, try rel_path.segments_list.items[i].clone(alloc));
    }
    res.normalized = false;
    return res;
}
