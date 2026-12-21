// Git `ident` filter: substitute `$Id$` with `$Id: <blob-oid> $` and undo back to `$Id$`.
// Mirrors crates.io/gix-filter/src/ident.rs.

const std = @import("std");

/// Object hash format used when expanding `$Id$` into a Git blob hash.
pub enum HashKind: u8 {
    sha1,
    sha256,

    pub fn hexLen(): usize {
        return switch (_) {
            .sha1 => 40,
            .sha256 => 64,
        };
    }

    pub static fn longestHexLen(): usize {
        return 64;
    }
}

/// Compute the lowercase hex Git blob object ID (`"blob <len>\0" + data`) for `kind`.
pub fn computeGitBlobHashHex(alloc: std.mem.Allocator, kind: HashKind, data: []const u8): ![]u8 {
    let hdr_buf: [64]u8 = undefined;
    const hdr = std.fmt.bufPrint(&hdr_buf, "blob {d}\x00", .{data.len}) catch return error.FormatError;

    const hex_chars = "0123456789abcdef";
    switch (kind) {
        .sha1 => {
            let h = std.crypto.hash.Sha1.init(.{});
            h.update(hdr);
            h.update(data);
            let digest: [20]u8 = undefined;
            h.final(&digest);
            let out = try unsafe { alloc.alloc(u8, 40) };
            let i: usize = 0;
            while (i < 20) {
                out[i * 2] = hex_chars[digest[i] >> 4];
                out[i * 2 + 1] = hex_chars[digest[i] & 0x0f];
                i += 1;
            }
            return out;
        },
        .sha256 => {
            let h = std.crypto.hash.sha2.Sha256.init(.{});
            h.update(hdr);
            h.update(data);
            let digest: [32]u8 = undefined;
            h.final(&digest);
            let out = try unsafe { alloc.alloc(u8, 64) };
            let i: usize = 0;
            while (i < 32) {
                out[i * 2] = hex_chars[digest[i] >> 4];
                out[i * 2 + 1] = hex_chars[digest[i] & 0x0f];
                i += 1;
            }
            return out;
        },
    }
}

struct IdentRange {
    start: usize,
    end: usize,
}

fn findIdentRange(input: []const u8): IdentRange? {
    let ofs: usize = 0;
    while (ofs < input.len) {
        const cursor = input[ofs..];
        const start = std.mem.indexOf(u8, cursor, "$Id:") orelse return null;
        const after_prefix = start + 4;
        if (after_prefix >= cursor.len) return null;
        const rest = cursor[after_prefix..];
        const maybe_end = std.mem.indexOfAny(u8, rest, "$\n") orelse return null;
        if (rest[maybe_end] == '\n') {
            ofs += after_prefix + maybe_end + 1;
            continue;
        }
        return IdentRange {
            start: ofs + start,
            end: ofs + after_prefix + maybe_end + 1,
        };
    }
    return null;
}

/// Undo identifiers like `$Id: <hexsha> $` or `$Id: <hexsha>$` back to `$Id$` in `src`
/// and write the result into `buf`. Newlines between `$` delimiters are ignored.
/// Returns `true` if `buf` was written or `false` if `src` needed no changes.
pub fn identUndo(alloc: std.mem.Allocator, src: []const u8, buf: *std.ArrayListUnmanaged(u8)): !bool {
    let ofs: usize = 0;
    let initialized = false;
    while (range := findIdentRange(src[ofs..])) {
        if (!initialized) {
            buf.clearRetainingCapacity();
            try buf.ensureTotalCapacity(alloc, src.len);
            initialized = true;
        }
        try buf.appendSlice(alloc, src[ofs .. ofs + range.start]);
        try buf.appendSlice(alloc, "$Id$");
        ofs += range.end;
    }
    if (initialized) {
        try buf.appendSlice(alloc, src[ofs..]);
    }
    return initialized;
}

/// Substitute all occurrences of `$Id$` with `$Id: <blob-hex> $` in `src` and write to `buf`.
/// Returns `true` if `buf` was written or `false` if no `$Id$` markers were present.
pub fn identApply(
    alloc: std.mem.Allocator,
    src: []const u8,
    kind: HashKind,
    buf: *std.ArrayListUnmanaged(u8),
): !bool {
    let hex_id: ([]u8)? = null;
    defer if (h := hex_id) unsafe { alloc.free(h); }

    let ofs: usize = 0;
    while (pos := std.mem.indexOf(u8, src[ofs..], "$Id$")) {
        if (hex_id == null) {
            hex_id = try computeGitBlobHashHex(alloc, kind, src);
            buf.clearRetainingCapacity();
            try buf.ensureTotalCapacity(alloc, src.len + 4 + HashKind.longestHexLen());
        }
        try buf.appendSlice(alloc, src[ofs .. ofs + pos + 3]);
        try buf.appendSlice(alloc, ": ");
        try buf.appendSlice(alloc, hex_id.?);
        try buf.appendSlice(alloc, " $");
        ofs += pos + 4;
    }
    if (hex_id != null) {
        try buf.appendSlice(alloc, src[ofs..]);
        return true;
    }
    return false;
}
