// Capability directory integrity manifest generation, serialization, parsing, and verification.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    CapIoError,
    DirSnapshot,
    crc32Ieee,
    fnv1a64,
} from "cap-primitives";
import { Dir } from "./fs_dir.cp";

/// Single file entry recorded in a `DirManifest`.
pub struct ManifestEntry {
    rel_path: []u8;
    size: u64;
    fnv1a: u64;
    crc32: u32;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.rel_path); }
    }
}

/// Verification report returned by `DirManifest.verifyAgainst`.
pub struct ManifestVerifyReport {
    verified_ok: u64 = 0;
    missing_files: u64 = 0;
    size_mismatches: u64 = 0;
    hash_mismatches: u64 = 0;

    pub fn isClean(): bool {
        return _.missing_files == 0 && _.size_mismatches == 0 && _.hash_mismatches == 0;
    }
}

/// Cryptographic/integrity manifest of all regular files beneath a capability `Dir`.
pub struct DirManifest {
    allocator: std.mem.Allocator;
    entries: std.ArrayListUnmanaged(ManifestEntry);

    pub static fn init(allocator: std.mem.Allocator): DirManifest {
        return .{
            .allocator = allocator,
            .entries = .empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Build a manifest by scanning all regular files beneath `dir/rel_root`.
    pub static fn buildFromDir(allocator: std.mem.Allocator, dir: Dir, rel_root: []const u8): DirManifest! {
        let snap = try DirSnapshot.capture(allocator, dir.innerHandle(), rel_root, false);
        defer snap.deinit();

        let manifest = DirManifest.init(allocator);
        errdefer manifest.deinit();

        let i: usize = 0;
        while (i < snap.entries.items.len) {
            const se = snap.entries.items[i];
            if (se.file_type.isFile()) {
                const bytes = try dir.read(se.rel_path);
                defer { unsafe { allocator.free(bytes); } }
                const path_dup = try unsafe { allocator.dupe(u8, se.rel_path) };
                errdefer { unsafe { allocator.free(path_dup); } }
                try manifest.entries.append(allocator, .{
                    .rel_path = path_dup,
                    .size = @intCast(bytes.len),
                    .fnv1a = fnv1a64(bytes),
                    .crc32 = crc32Ieee(bytes),
                });
            }
            i += 1;
        }
        return manifest;
    }

    /// Serialize manifest to a line-oriented text format: `<size> <fnv1a_hex> <crc32_hex> <rel_path>\n`.
    pub fn serializeAlloc(allocator: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(allocator);

        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            const line = try std.fmt.allocPrint(
                allocator,
                "{d} {x:0>16} {x:0>8} {s}\n",
                .{ e.size, e.fnv1a, e.crc32, e.rel_path },
            );
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(line);
            i += 1;
        }
        return out.toOwnedSlice();
    }

    /// Parse a manifest previously serialized by `serializeAlloc`.
    pub static fn parse(allocator: std.mem.Allocator, text: []const u8): DirManifest! {
        let manifest = DirManifest.init(allocator);
        errdefer manifest.deinit();

        let start: usize = 0;
        let i: usize = 0;
        while (i <= text.len) {
            if (i == text.len || text[i] == '\n') {
                const line = std.mem.trim(u8, text[start..i], " \r\t");
                if (line.len > 0) {
                    const sp1 = std.mem.indexOfScalar(u8, line, ' ') orelse return CapIoError.InvalidData;
                    const rest1 = line[sp1 + 1..];
                    const sp2 = std.mem.indexOfScalar(u8, rest1, ' ') orelse return CapIoError.InvalidData;
                    const rest2 = rest1[sp2 + 1..];
                    const sp3 = std.mem.indexOfScalar(u8, rest2, ' ') orelse return CapIoError.InvalidData;

                    const sz = std.fmt.parseInt(u64, line[0..sp1], 10) catch return CapIoError.InvalidData;
                    const h64 = std.fmt.parseInt(u64, rest1[0..sp2], 16) catch return CapIoError.InvalidData;
                    const c32 = std.fmt.parseInt(u32, rest2[0..sp3], 16) catch return CapIoError.InvalidData;
                    const rel = rest2[sp3 + 1..];
                    if (rel.len == 0) return CapIoError.InvalidData;

                    try manifest.entries.append(allocator, .{
                        .rel_path = try unsafe { allocator.dupe(u8, rel) },
                        .size = sz,
                        .fnv1a = h64,
                        .crc32 = c32,
                    });
                }
                start = i + 1;
            }
            i += 1;
        }
        return manifest;
    }

    /// Verify every entry in this manifest against the live files inside `dir`.
    pub fn verifyAgainst(allocator: std.mem.Allocator, dir: Dir): ManifestVerifyReport! {
        let report: ManifestVerifyReport = .{};
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            const bytes_opt: ([]u8)? = blk: {
                const b = dir.read(e.rel_path) catch |read_err| {
                    if (read_err == CapIoError.NotFound) {
                        break :blk null;
                    }
                    return read_err;
                };
                break :blk b;
            };
            if (bytes := bytes_opt) {
                defer { unsafe { allocator.free(bytes); } }
                if (@as(u64, @intCast(bytes.len)) != e.size) {
                    report.size_mismatches += 1;
                } else if (fnv1a64(bytes) != e.fnv1a || crc32Ieee(bytes) != e.crc32) {
                    report.hash_mismatches += 1;
                } else {
                    report.verified_ok += 1;
                }
            } else {
                report.missing_files += 1;
            }
            i += 1;
        }
        return report;
    }
}
