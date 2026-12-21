// Random-access TAR archive index for O(1) slice extraction without re-scanning.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { EntryType } from "./entry_type.cp";
import { Archive } from "./archive.cp";

/// Metadata record for a single indexed entry in a TAR archive.
pub const IndexedEntry = struct {
    path: []u8,
    link_target: ([]u8)?,
    entry_type: EntryType,
    mode: u32,
    size: u64,
    mtime: u64,
    uid: u64,
    gid: u64,
    header_offset: u64,
    data_offset: u64,
    data_len: usize,
};

/// In-memory random-access directory index built in a single streaming pass over a TAR archive.
pub const ArchiveIndex = struct {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(IndexedEntry),
    total_payload_bytes: u64,

    pub static fn build(allocator: std.mem.Allocator, tar_bytes: []const u8): !ArchiveIndex {
        let idx = ArchiveIndex {
            allocator: allocator,
            entries: std.ArrayListUnmanaged(IndexedEntry).empty,
            total_payload_bytes: 0,
        };
        errdefer idx.deinit();

        const arch = Archive.new(allocator, tar_bytes);
        let it = arch.entries();
        defer it.deinit();

        while (entry_opt := it.next()?) {
            let entry = entry_opt;
            defer entry.deinit();

            const p = unsafe { allocator.dupe(u8, entry.path()) }?;
            errdefer { unsafe { allocator.free(p); } }

            let link: ([]u8)? = null;
            if (ln := entry.linkName()) {
                link = unsafe { allocator.dupe(u8, ln) }?;
            }
            errdefer {
                if (l := link) unsafe { allocator.free(l); }
            }

            const sz = entry.size();
            idx.total_payload_bytes += sz;
            idx.entries.append(allocator, IndexedEntry {
                path: p,
                link_target: link,
                entry_type: entry.entryType(),
                mode: entry.header().mode() catch 0o644,
                size: sz,
                mtime: entry.mtime(),
                uid: entry.uid(),
                gid: entry.gid(),
                header_offset: entry.rawHeaderPosition(),
                data_offset: entry.rawFilePosition(),
                data_len: entry.data().len,
            })?;
        }

        return idx;
    }

    pub fn deinit(*_) {
        for (e in _.entries.items) {
            unsafe { _.allocator.free(e.path); }
            if (l := e.link_target) unsafe { _.allocator.free(l); }
        }
        _.entries.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Looks up the first entry matching `path`.
    pub fn find(path: []const u8): (*const IndexedEntry)? {
        for (i in 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].path, path)) {
                return &_.entries.items[i];
            }
        }
        return null;
    }

    /// Looks up the last entry matching `path` (matching POSIX TAR overwrite-last-wins semantics).
    pub fn findLast(path: []const u8): (*const IndexedEntry)? {
        let i: usize = _.entries.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.entries.items[i].path, path)) {
                return &_.entries.items[i];
            }
        }
        return null;
    }

    /// Returns a zero-copy byte slice of `entry`'s payload directly from `tar_bytes`.
    pub fn readPayloadSlice(tar_bytes: []const u8, entry: *const IndexedEntry): ![]const u8 {
        const start: usize = @intCast(entry.data_offset);
        if (start + entry.data_len > tar_bytes.len) return error.OutOfBounds;
        return tar_bytes[start .. start + entry.data_len];
    }

    /// Collects indices of all entries whose path starts with `prefix`.
    pub fn findIndicesByPrefix(allocator: std.mem.Allocator, prefix: []const u8): ![]usize {
        let out = std.ArrayListUnmanaged(usize).empty;
        errdefer out.deinit(allocator);
        for (i in 0.._.entries.items.len) {
            if (std.mem.startsWith(u8, _.entries.items[i].path, prefix)) {
                out.append(allocator, i)?;
            }
        }
        return out.toOwnedSlice(allocator);
    }

    /// Formats a `tar -tv`-style multi-line listing of all indexed entries.
    pub fn formatListing(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let line_buf: [256]u8 = undefined;

        for (e in _.entries.items) {
            const line = std.fmt.bufPrint(
                &line_buf,
                "{s} 0o{o:0>4} {d:>8} {s}\n",
                .{ e.entry_type.name(), e.mode & 0o7777, e.size, e.path },
            )?;
            out.appendSlice(line)?;
        }
        return out.toOwnedSlice();
    }
};
