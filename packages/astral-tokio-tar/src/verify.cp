// Archive inspection, integrity verification, extraction-by-path, and archive filtering/concatenation.
const std = @import("std");
import { EntryType } from "./entry_type.cp";
import { Header } from "./header.cp";
import { Archive } from "./archive.cp";
import { Builder } from "./builder.cp";

/// Summary report produced by `inspectArchive`.
pub const ArchiveSummary = struct {
    total_entries: usize,
    regular_files: usize,
    directories: usize,
    symlinks: usize,
    hard_links: usize,
    other_entries: usize,
    total_payload_bytes: u64,
    archive_bytes: usize,
    has_pax_extensions: bool,

    pub fn overheadBytes(): u64 {
        const arch_u64: u64 = @intCast(_.archive_bytes);
        if (arch_u64 <= _.total_payload_bytes) return 0;
        return arch_u64 - _.total_payload_bytes;
    }
};

/// Scans a TAR archive byte buffer, verifying every header checksum and collecting statistics.
pub fn inspectArchive(allocator: std.mem.Allocator, tar_bytes: []const u8): !ArchiveSummary {
    const arch = Archive.new(allocator, tar_bytes);
    let it = arch.entries();
    defer it.deinit();

    let summary = ArchiveSummary {
        total_entries: 0,
        regular_files: 0,
        directories: 0,
        symlinks: 0,
        hard_links: 0,
        other_entries: 0,
        total_payload_bytes: 0,
        archive_bytes: tar_bytes.len,
        has_pax_extensions: false,
    };

    while (entry_opt := it.next()?) {
        let entry = entry_opt;
        defer entry.deinit();

        summary.total_entries += 1;
        summary.total_payload_bytes += entry.size();
        if (entry.paxExtensionsIter() != null) {
            summary.has_pax_extensions = true;
        }

        const et = entry.entryType();
        if (et.isFile() or et.isContiguous()) {
            summary.regular_files += 1;
        } else if (et.isDir()) {
            summary.directories += 1;
        } else if (et.isSymlink()) {
            summary.symlinks += 1;
        } else if (et.isHardLink()) {
            summary.hard_links += 1;
        } else {
            summary.other_entries += 1;
        }
    }

    return summary;
}

/// Extracts the payload bytes of the first entry matching `target_path`, or returns `error.EntryNotFound`.
pub fn extractEntryBytes(
    allocator: std.mem.Allocator,
    tar_bytes: []const u8,
    target_path: []const u8,
): ![]u8 {
    const arch = Archive.new(allocator, tar_bytes);
    let it = arch.entries();
    defer it.deinit();

    while (entry_opt := it.next()?) {
        let entry = entry_opt;
        defer entry.deinit();
        if (std.mem.eql(u8, entry.path(), target_path)) {
            return unsafe { allocator.dupe(u8, entry.data()) };
        }
    }
    return error.EntryNotFound;
}

/// Concatenates two TAR archives into a single valid TAR archive with one final EOF trailer.
pub fn concatenateArchives(
    allocator: std.mem.Allocator,
    tar_a: []const u8,
    tar_b: []const u8,
): ![]u8 {
    let builder = Builder.new(allocator);
    defer builder.deinit();

    const inputs: [2][]const u8 = [tar_a, tar_b];
    for (src in inputs) {
        const arch = Archive.new(allocator, src);
        let it = arch.entries();
        defer it.deinit();
        while (entry_opt := it.next()?) {
            let entry = entry_opt;
            defer entry.deinit();
            let hdr = entry.header().*;
            const et = entry.entryType();
            if (et.isSymlink() or et.isHardLink()) {
                const target = entry.linkName() orelse "";
                builder.appendLink(&hdr, entry.path(), target)?;
            } else {
                builder.appendData(&hdr, entry.path(), entry.data())?;
            }
        }
    }

    return builder.intoBytes();
}

/// Filters a TAR archive, keeping only entries whose path starts with `prefix`.
pub fn filterArchiveByPrefix(
    allocator: std.mem.Allocator,
    tar_bytes: []const u8,
    prefix: []const u8,
): ![]u8 {
    let builder = Builder.new(allocator);
    defer builder.deinit();

    const arch = Archive.new(allocator, tar_bytes);
    let it = arch.entries();
    defer it.deinit();

    while (entry_opt := it.next()?) {
        let entry = entry_opt;
        defer entry.deinit();
        if (!std.mem.startsWith(u8, entry.path(), prefix)) continue;

        let hdr = entry.header().*;
        const et = entry.entryType();
        if (et.isSymlink() or et.isHardLink()) {
            const target = entry.linkName() orelse "";
            builder.appendLink(&hdr, entry.path(), target)?;
        } else {
            builder.appendData(&hdr, entry.path(), entry.data())?;
        }
    }

    return builder.intoBytes();
}
