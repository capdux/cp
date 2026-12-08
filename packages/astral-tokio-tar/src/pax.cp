// POSIX.1-2001 PAX extended header record parser, serializer, and override aggregator.
const std = @import("std");

/// A single key/value pair parsed from a PAX extended header record (`"<len> <key>=<value>\n"`).
pub const PaxExtension = struct {
    key_raw: []const u8,
    value_raw: []const u8,

    pub fn key(): ![]const u8 {
        if (!std.unicode.utf8ValidateSlice(_.key_raw)) return error.InvalidUtf8;
        return _.key_raw;
    }

    pub fn keyBytes(): []const u8 {
        return _.key_raw;
    }

    pub fn value(): ![]const u8 {
        if (!std.unicode.utf8ValidateSlice(_.value_raw)) return error.InvalidUtf8;
        return _.value_raw;
    }

    pub fn valueBytes(): []const u8 {
        return _.value_raw;
    }
};

/// Streaming iterator over PAX extended header records in a byte slice.
/// Empty bodies yield zero items (matching CPython, Go, libarchive, and astral-tokio-tar).
/// Values may contain arbitrary bytes including embedded newlines (`\n`).
pub const PaxExtensions = struct {
    data: []const u8,
    failed: bool,

    pub static fn init(data: []const u8): PaxExtensions {
        return PaxExtensions {
            data: data,
            failed: false,
        };
    }

    /// Parses and returns the next `PaxExtension`, `null` at end-of-stream,
    /// or `error.InvalidPaxExtension` if a record is malformed.
    pub fn next(*_): !(PaxExtension?) {
        if (_.failed or _.data.len == 0) return null;

        const d = _.data;
        const space_idx = std.mem.indexOfScalar(u8, d, ' ') orelse {
            _.data = "";
            _.failed = true;
            return error.InvalidPaxExtension;
        };
        if (space_idx == 0) {
            _.data = "";
            _.failed = true;
            return error.InvalidPaxExtension;
        }

        const record_len = std.fmt.parseInt(usize, d[0..space_idx], 10) catch {
            _.data = "";
            _.failed = true;
            return error.InvalidPaxExtension;
        };

        const kv_start = space_idx + 1;
        if (record_len <= kv_start or record_len > d.len) {
            _.data = "";
            _.failed = true;
            return error.InvalidPaxExtension;
        }

        const record = d[0..record_len];
        const value_end = record_len - 1;
        if (record[value_end] != '\n') {
            _.data = "";
            _.failed = true;
            return error.InvalidPaxExtension;
        }

        const kv_slice = record[kv_start..value_end];
        const eq_rel = std.mem.indexOfScalar(u8, kv_slice, '=') orelse {
            _.data = "";
            _.failed = true;
            return error.InvalidPaxExtension;
        };
        if (eq_rel == 0) {
            _.data = "";
            _.failed = true;
            return error.InvalidPaxExtension;
        }

        _.data = d[record_len..];
        return PaxExtension {
            key_raw: kv_slice[0..eq_rel],
            value_raw: kv_slice[eq_rel + 1 ..],
        };
    }
};

/// Creates a `PaxExtensions` iterator over `data`.
pub fn paxExtensions(data: []const u8): PaxExtensions {
    return PaxExtensions.init(data);
}

/// Parses an unsigned decimal integer from a PAX attribute value (e.g. `size`, `uid`, `gid`).
pub fn parsePaxDecimal(value: []const u8): !u64 {
    if (value.len == 0) return error.InvalidPaxDecimal;
    return std.fmt.parseInt(u64, value, 10) catch return error.InvalidPaxDecimal;
}

/// Parses a PAX timestamp (`"<seconds>"` or `"<seconds>.<fractional>"`), returning integer seconds.
pub fn parsePaxTimestampSecs(value: []const u8): !u64 {
    if (value.len == 0) return error.InvalidPaxDecimal;
    const dot = std.mem.indexOfScalar(u8, value, '.');
    const sec_part = if (d := dot) value[0..d] else value;
    if (sec_part.len == 0) return error.InvalidPaxDecimal;
    if (sec_part[0] == '-') return 0; // Clamp pre-epoch timestamps to 0
    return std.fmt.parseInt(u64, sec_part, 10) catch return error.InvalidPaxDecimal;
}

/// Appends a single PAX extended header record `"<len> <key>=<value>\n"` to `out`,
/// automatically converging the self-referential decimal length prefix.
pub fn appendPaxRecord(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: []const u8,
    value: []const u8,
): !void {
    // "<digits> " + key + "=" + value + "\n"
    const rest_len = 1 + key.len + 1 + value.len + 1;
    let total_len = rest_len + 1;
    while (true) {
        let num_buf: [32]u8 = undefined;
        const num_str = std.fmt.bufPrint(&num_buf, "{d}", .{total_len})?;
        const expected = num_str.len + rest_len;
        if (expected == total_len) {
            out.appendSlice(allocator, num_str)?;
            out.append(allocator, ' ')?;
            out.appendSlice(allocator, key)?;
            out.append(allocator, '=')?;
            out.appendSlice(allocator, value)?;
            out.append(allocator, '\n')?;
            return;
        }
        total_len = expected;
    }
}

/// Aggregated metadata overrides parsed from PAX global (`g`) and local (`x`) extended headers.
pub const PaxOverrides = struct {
    path: ([]const u8)?,
    linkpath: ([]const u8)?,
    size: u64?,
    uid: u64?,
    gid: u64?,
    uname: ([]const u8)?,
    gname: ([]const u8)?,
    mtime: u64?,
    gnu_sparse_size: u64?,
    gnu_sparse_name: ([]const u8)?,
    gnu_sparse_map: ([]const u8)?,
    gnu_sparse_major: u64?,
    gnu_sparse_minor: u64?,

    pub static fn empty(): PaxOverrides {
        return PaxOverrides {
            path: null,
            linkpath: null,
            size: null,
            uid: null,
            gid: null,
            uname: null,
            gname: null,
            mtime: null,
            gnu_sparse_size: null,
            gnu_sparse_name: null,
            gnu_sparse_map: null,
            gnu_sparse_major: null,
            gnu_sparse_minor: null,
        };
    }

    /// Applies all records from a PAX extension body into this override struct.
    pub fn applyRaw(*_, raw: []const u8): !void {
        let it = paxExtensions(raw);
        while (ext := it.next()?) {
            const k = ext.keyBytes();
            const v = ext.valueBytes();
            if (std.mem.eql(u8, k, "path")) {
                _.path = v;
            } else if (std.mem.eql(u8, k, "linkpath")) {
                _.linkpath = v;
            } else if (std.mem.eql(u8, k, "size")) {
                _.size = parsePaxDecimal(v)?;
            } else if (std.mem.eql(u8, k, "uid")) {
                _.uid = parsePaxDecimal(v)?;
            } else if (std.mem.eql(u8, k, "gid")) {
                _.gid = parsePaxDecimal(v)?;
            } else if (std.mem.eql(u8, k, "uname")) {
                _.uname = v;
            } else if (std.mem.eql(u8, k, "gname")) {
                _.gname = v;
            } else if (std.mem.eql(u8, k, "mtime")) {
                _.mtime = parsePaxTimestampSecs(v)?;
            } else if (std.mem.eql(u8, k, "GNU.sparse.size") or std.mem.eql(u8, k, "GNU.sparse.realsize")) {
                _.gnu_sparse_size = parsePaxDecimal(v)?;
            } else if (std.mem.eql(u8, k, "GNU.sparse.name")) {
                _.gnu_sparse_name = v;
            } else if (std.mem.eql(u8, k, "GNU.sparse.map")) {
                _.gnu_sparse_map = v;
            } else if (std.mem.eql(u8, k, "GNU.sparse.major")) {
                _.gnu_sparse_major = parsePaxDecimal(v)?;
            } else if (std.mem.eql(u8, k, "GNU.sparse.minor")) {
                _.gnu_sparse_minor = parsePaxDecimal(v)?;
            }
        }
    }

    /// Merges `local` overrides on top of `self` (global defaults).
    pub fn mergedWith(local: PaxOverrides): PaxOverrides {
        return PaxOverrides {
            path: local.path orelse _.path,
            linkpath: local.linkpath orelse _.linkpath,
            size: local.size orelse _.size,
            uid: local.uid orelse _.uid,
            gid: local.gid orelse _.gid,
            uname: local.uname orelse _.uname,
            gname: local.gname orelse _.gname,
            mtime: local.mtime orelse _.mtime,
            gnu_sparse_size: local.gnu_sparse_size orelse _.gnu_sparse_size,
            gnu_sparse_name: local.gnu_sparse_name orelse _.gnu_sparse_name,
            gnu_sparse_map: local.gnu_sparse_map orelse _.gnu_sparse_map,
            gnu_sparse_major: local.gnu_sparse_major orelse _.gnu_sparse_major,
            gnu_sparse_minor: local.gnu_sparse_minor orelse _.gnu_sparse_minor,
        };
    }
};
