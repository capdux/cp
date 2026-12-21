// Diagnostics, cache integrity verification, symlink auditing, and platform coverage analysis
// for metro-file-map@0.88.1.

const std = @import("std");
import { GENERIC_PLATFORM, FileMapError } from "./constants.cp";
import { sortStrings } from "./pathUtils.cp";
import { TreeFS } from "./treeFs.cp";
import { HastePlugin } from "./hastePlugin.cp";
import { MockPlugin } from "./mockPlugin.cp";
import { DependencyPlugin } from "./dependencyPlugin.cp";

pub struct CacheIntegrityReport {
    pub checked_files: usize = 0;
    pub valid_files: usize = 0;
    pub missing_on_disk: usize = 0;
    pub mtime_mismatches: usize = 0;
    pub size_mismatches: usize = 0;
    pub stale_paths: [][]const u8 = &.{};

    pub fn isClean(): bool {
        return _.missing_on_disk == 0 && _.mtime_mismatches == 0 && _.size_mismatches == 0;
    }
}

/// Verify cached TreeFS entries against live disk `stat` metadata to detect cache drift.
pub fn verifyCacheIntegrity(allocator: std.mem.Allocator, tfs: *const TreeFS): CacheIntegrityReport! {
    let report = CacheIntegrityReport{};
    let stale = std.ArrayList([]const u8).empty;
    errdefer stale.deinit(allocator);

    let it = tfs.files.iterator();
    while (kv := it.next()) {
        const norm = kv.key_ptr.*;
        const meta = kv.value_ptr.*;
        if (meta.isSymlink()) continue;
        report.checked_files += 1;

        const abs_path = try tfs.path_utils.normalToAbsolute(allocator, norm);
        defer { unsafe { allocator.free(abs_path); } }

        const io = std.Io.Threaded.global_single_threaded.io();
        const st = std.Io.Dir.statFile(.cwd(), io, abs_path, .{}) catch {
            report.missing_on_disk += 1;
            try stale.append(allocator, norm);
            continue;
        };

        const disk_mtime: i64 = @intCast(@divTrunc(st.mtime.nanoseconds, 1_000_000));
        let ok = true;
        if (meta.size != st.size) {
            report.size_mismatches += 1;
            ok = false;
        }
        if (meta.mtime != 0 && meta.mtime != disk_mtime) {
            report.mtime_mismatches += 1;
            ok = false;
        }
        if (ok) {
            report.valid_files += 1;
        } else {
            try stale.append(allocator, norm);
        }
    }

    sortStrings(stale.items);
    report.stale_paths = try stale.toOwnedSlice(allocator);
    return report;
}

pub enum SymlinkIssueKind {
    Dangling = 0,
    EscapesRoot = 1,
    Cycle = 2,
}

pub struct SymlinkIssue {
    pub link_path: []const u8 = "";
    pub target: []const u8 = "";
    pub kind: SymlinkIssueKind = SymlinkIssueKind.Dangling;
}

pub struct SymlinkAuditReport {
    pub total_symlinks: usize = 0;
    pub valid_symlinks: usize = 0;
    pub dangling_count: usize = 0;
    pub escaping_count: usize = 0;
    pub cycle_count: usize = 0;
    pub issues: []SymlinkIssue = &.{};

    pub fn isHealthy(): bool {
        return _.issues.len == 0;
    }
}

/// Audit all symlinks registered in TreeFS for cycles, escaping root targets, and dangling links.
pub fn auditSymlinks(allocator: std.mem.Allocator, tfs: *const TreeFS): SymlinkAuditReport! {
    let report = SymlinkAuditReport{};
    let issues = std.ArrayList(SymlinkIssue).empty;
    errdefer issues.deinit(allocator);

    let it = tfs.files.iterator();
    while (kv := it.next()) {
        const norm = kv.key_ptr.*;
        const meta = kv.value_ptr.*;
        const sym = meta.symlink_target orelse continue;
        report.total_symlinks += 1;

        if (resolved := tfs.resolveRealNormal(allocator, norm) catch null) {
            defer { unsafe { allocator.free(resolved); } }
            if (!tfs.path_utils.isUnderRoot(resolved)) {
                report.escaping_count += 1;
                try issues.append(allocator, SymlinkIssue{
                    link_path: norm,
                    target: sym,
                    kind: SymlinkIssueKind.EscapesRoot,
                });
            } else if (!tfs.files.contains(resolved) && !tfs.dirs.contains(resolved)) {
                report.dangling_count += 1;
                try issues.append(allocator, SymlinkIssue{
                    link_path: norm,
                    target: sym,
                    kind: SymlinkIssueKind.Dangling,
                });
            } else {
                report.valid_symlinks += 1;
            }
        } else {
            report.cycle_count += 1;
            try issues.append(allocator, SymlinkIssue{
                link_path: norm,
                target: sym,
                kind: SymlinkIssueKind.Cycle,
            });
        }
    }

    report.issues = try issues.toOwnedSlice(allocator);
    return report;
}

pub struct PlatformCoverageEntry {
    pub platform: []const u8 = "";
    pub override_count: usize = 0;
}

pub struct PlatformCoverageReport {
    pub total_haste_names: usize = 0;
    pub generic_only_count: usize = 0;
    pub platform_specific_count: usize = 0;
    pub per_platform: []PlatformCoverageEntry = &.{};
}

/// Analyze how Haste modules are distributed across generic vs platform-specific implementations.
pub fn analyzePlatformCoverage(
    allocator: std.mem.Allocator,
    plugin: *const HastePlugin,
    platforms: []const []const u8,
): PlatformCoverageReport! {
    let counts = try unsafe { allocator.alloc(usize, platforms.len) };
    defer { unsafe { allocator.free(counts); } }
    @memset(counts, 0);

    let generic_only: usize = 0;
    let plat_specific: usize = 0;

    let it = plugin.modules.valueIterator();
    while (rec := it.next()) {
        let has_non_generic = false;
        for (e of rec.entries.items) {
            if (!std.mem.eql(u8, e.platform, GENERIC_PLATFORM)) {
                has_non_generic = true;
                let idx: usize = 0;
                while (idx < platforms.len) : (idx += 1) {
                    if (std.mem.eql(u8, platforms[idx], e.platform)) {
                        counts[idx] += 1;
                    }
                }
            }
        }
        if (has_non_generic) {
            plat_specific += 1;
        } else {
            generic_only += 1;
        }
    }

    let entries = try unsafe { allocator.alloc(PlatformCoverageEntry, platforms.len) };
    let i: usize = 0;
    while (i < platforms.len) : (i += 1) {
        entries[i] = PlatformCoverageEntry{
            platform: platforms[i],
            override_count: counts[i],
        };
    }

    return PlatformCoverageReport{
        total_haste_names: plugin.moduleCount(),
        generic_only_count: generic_only,
        platform_specific_count: plat_specific,
        per_platform: entries,
    };
}

pub struct FileMapDiagnosticsSummary {
    pub total_files: usize = 0;
    pub total_dirs: usize = 0;
    pub total_symlinks: usize = 0;
    pub total_bytes: u64 = 0;
    pub files_with_sha1: usize = 0;
    pub haste_modules: usize = 0;
    pub mock_modules: usize = 0;
    pub dependency_tracked_files: usize = 0;
}

/// Compute a comprehensive diagnostic snapshot across TreeFS and all Metro FileMap plugins.
pub fn collectFileMapDiagnostics(
    tfs: *const TreeFS,
    haste: *const HastePlugin,
    mocks: *const MockPlugin,
    deps: *const DependencyPlugin,
): FileMapDiagnosticsSummary {
    let total_bytes: u64 = 0;
    let with_sha1: usize = 0;
    let symlinks: usize = 0;

    let it = tfs.files.valueIterator();
    while (m := it.next()) {
        total_bytes += m.size;
        if (m.sha1 != null) with_sha1 += 1;
        if (m.isSymlink()) symlinks += 1;
    }

    return FileMapDiagnosticsSummary{
        total_files: tfs.files.count(),
        total_dirs: tfs.dirs.count(),
        total_symlinks: symlinks,
        total_bytes: total_bytes,
        files_with_sha1: with_sha1,
        haste_modules: haste.moduleCount(),
        mock_modules: mocks.mockCount(),
        dependency_tracked_files: deps.trackedFileCount(),
    };
}

/// Format a human-readable diagnostics summary line for logging and CLI inspection.
pub fn formatDiagnosticsSummary(allocator: std.mem.Allocator, diag: FileMapDiagnosticsSummary): ([]u8)! {
    return std.fmt.allocPrint(
        allocator,
        "MetroFileMap: files={d} dirs={d} symlinks={d} bytes={d} sha1={d} haste={d} mocks={d} deps={d}",
        .{
            diag.total_files,
            diag.total_dirs,
            diag.total_symlinks,
            diag.total_bytes,
            diag.files_with_sha1,
            diag.haste_modules,
            diag.mock_modules,
            diag.dependency_tracked_files,
        },
    );
}
