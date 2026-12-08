// Advanced Haste conflict analysis, shadowing detection, case-insensitive collision checks,
// and query helpers for metro-file-map@0.88.1 (completing plugins/haste/computeConflicts.js).

const std = @import("std");
import { GENERIC_PLATFORM, MODULE_TYPE_MODULE, MODULE_TYPE_PACKAGE } from "./constants.cp";
import { dirnamePosix, sortStrings } from "./pathUtils.cp";
import { HastePlugin, HasteConflict, HasteConflictKind } from "./hastePlugin.cp";

pub enum DetailedConflictKind {
    DuplicateSamePlatform = 0,
    ModulePackageCollision = 1,
    PlatformShadowing = 2,
    CaseInsensitiveCollision = 3,
}

pub struct DetailedHasteConflict {
    pub id: []const u8 = "";
    pub other_id: ([]const u8)? = null;
    pub platform: ([]const u8)? = null;
    pub paths: [][]const u8 = &.{};
    pub kind: DetailedConflictKind = DetailedConflictKind.DuplicateSamePlatform;
}

pub struct HasteValidationReport {
    pub total_modules: usize = 0;
    pub total_packages: usize = 0;
    pub duplicate_count: usize = 0;
    pub shadowing_count: usize = 0;
    pub case_collision_count: usize = 0;
    pub conflicts: []DetailedHasteConflict = &.{};

    pub fn isValid(): bool {
        return _.conflicts.len == 0;
    }
}

/// Run comprehensive Haste conflict validation including:
/// 1) Same-platform duplicates
/// 2) Module vs Package collisions
/// 3) Platform-specific shadowing of generic modules across distinct directories
/// 4) Case-insensitive Haste ID collisions (for macOS/Windows portability)
pub fn computeDetailedHasteConflicts(
    allocator: std.mem.Allocator,
    plugin: *const HastePlugin,
    check_shadowing: bool,
    check_case_collisions: bool,
): HasteValidationReport! {
    let report = HasteValidationReport{};
    let conflicts = std.ArrayList(DetailedHasteConflict).empty;
    errdefer conflicts.deinit(allocator);

    let all_ids = try plugin.getAllModules(allocator);
    defer allocator.free(all_ids);

    for (id of all_ids) {
        const rec = plugin.modules.get(id) orelse continue;

        let has_module = false;
        let has_package = false;
        let generic_dir: ([]const u8)? = null;
        let generic_path: ([]const u8)? = null;

        for (e of rec.entries.items) {
            if (e.module_type == MODULE_TYPE_PACKAGE) {
                has_package = true;
                report.total_packages += 1;
            } else {
                has_module = true;
                report.total_modules += 1;
            }
            if (std.mem.eql(u8, e.platform, GENERIC_PLATFORM)) {
                generic_dir = dirnamePosix(e.file_path);
                generic_path = e.file_path;
            }

            // 1. Same-platform duplicates
            if (rec.hasDuplicateForPlatform(e.platform)) {
                let dup_paths = std.ArrayList([]const u8).empty;
                errdefer dup_paths.deinit(allocator);
                try dup_paths.append(allocator, e.file_path);
                for (d of rec.duplicates.items) {
                    if (std.mem.eql(u8, d.platform, e.platform)) {
                        try dup_paths.append(allocator, d.file_path);
                    }
                }
                sortStrings(dup_paths.items);
                try conflicts.append(allocator, DetailedHasteConflict{
                    id: id,
                    platform: if (std.mem.eql(u8, e.platform, GENERIC_PLATFORM)) null else e.platform,
                    paths: try dup_paths.toOwnedSlice(allocator),
                    kind: DetailedConflictKind.DuplicateSamePlatform,
                });
                report.duplicate_count += 1;
            }
        }

        // 2. Module vs Package collision under the same Haste name
        if (has_module && has_package) {
            let paths = std.ArrayList([]const u8).empty;
            errdefer paths.deinit(allocator);
            for (e of rec.entries.items) try paths.append(allocator, e.file_path);
            sortStrings(paths.items);
            try conflicts.append(allocator, DetailedHasteConflict{
                id: id,
                paths: try paths.toOwnedSlice(allocator),
                kind: DetailedConflictKind.ModulePackageCollision,
            });
            report.duplicate_count += 1;
        }

        // 3. Cross-directory platform shadowing
        if (check_shadowing && generic_dir != null && generic_path != null) {
            const gdir = generic_dir.?;
            const gpath = generic_path.?;
            for (e of rec.entries.items) {
                if (std.mem.eql(u8, e.platform, GENERIC_PLATFORM)) continue;
                const pdir = dirnamePosix(e.file_path);
                if (!std.mem.eql(u8, pdir, gdir)) {
                    let paths = try allocator.alloc([]const u8, 2);
                    paths[0] = gpath;
                    paths[1] = e.file_path;
                    try conflicts.append(allocator, DetailedHasteConflict{
                        id: id,
                        platform: e.platform,
                        paths: paths,
                        kind: DetailedConflictKind.PlatformShadowing,
                    });
                    report.shadowing_count += 1;
                }
            }
        }
    }

    // 4. Case-insensitive ID collision check
    if (check_case_collisions && all_ids.len > 1) {
        let i: usize = 0;
        while (i < all_ids.len) : (i += 1) {
            let j: usize = i + 1;
            while (j < all_ids.len) : (j += 1) {
                if (std.ascii.eqlIgnoreCase(all_ids[i], all_ids[j])) {
                    const r1 = plugin.modules.get(all_ids[i]).?;
                    const r2 = plugin.modules.get(all_ids[j]).?;
                    let paths = std.ArrayList([]const u8).empty;
                    errdefer paths.deinit(allocator);
                    if (r1.entries.items.len > 0) try paths.append(allocator, r1.entries.items[0].file_path);
                    if (r2.entries.items.len > 0) try paths.append(allocator, r2.entries.items[0].file_path);
                    try conflicts.append(allocator, DetailedHasteConflict{
                        id: all_ids[i],
                        other_id: all_ids[j],
                        paths: try paths.toOwnedSlice(allocator),
                        kind: DetailedConflictKind.CaseInsensitiveCollision,
                    });
                    report.case_collision_count += 1;
                }
            }
        }
    }

    report.conflicts = try conflicts.toOwnedSlice(allocator);
    return report;
}

/// Format a detailed validation report into a multi-line diagnostic string.
pub fn formatValidationReport(allocator: std.mem.Allocator, report: HasteValidationReport): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    const summary = try std.fmt.allocPrint(
        allocator,
        "Haste validation: {d} module(s), {d} package(s), {d} conflict(s) (dup={d}, shadow={d}, case={d})",
        .{
            report.total_modules,
            report.total_packages,
            report.conflicts.len,
            report.duplicate_count,
            report.shadowing_count,
            report.case_collision_count,
        },
    );
    defer allocator.free(summary);
    try out.appendSlice(allocator, summary);

    for (c of report.conflicts) {
        const tag = switch (c.kind) {
            DetailedConflictKind.DuplicateSamePlatform => "DUPLICATE",
            DetailedConflictKind.ModulePackageCollision => "MOD_PKG_COLLISION",
            DetailedConflictKind.PlatformShadowing => "SHADOWING",
            DetailedConflictKind.CaseInsensitiveCollision => "CASE_COLLISION",
        };
        const plat = c.platform ?? "generic";
        const line = try std.fmt.allocPrint(allocator, "\n  [{s}] {s} ({s}):", .{ tag, c.id, plat });
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
        for (p of c.paths) {
            try out.appendSlice(allocator, "\n    - ");
            try out.appendSlice(allocator, p);
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Find all Haste module names that start with `prefix`.
pub fn findHasteModulesByPrefix(
    allocator: std.mem.Allocator,
    plugin: *const HastePlugin,
    prefix: []const u8,
): ([][]const u8)! {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(allocator);
    let it = plugin.modules.keyIterator();
    while (k := it.next()) {
        if (std.mem.startsWith(u8, k.*, prefix)) {
            try out.append(allocator, k.*);
        }
    }
    sortStrings(out.items);
    return out.toOwnedSlice(allocator);
}

/// Return all registered Haste packages (entries with `MODULE_TYPE_PACKAGE`).
pub fn getAllHastePackages(allocator: std.mem.Allocator, plugin: *const HastePlugin): ([][]const u8)! {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(allocator);
    let it = plugin.modules.iterator();
    while (kv := it.next()) {
        for (e of kv.value_ptr.entries.items) {
            if (e.module_type == MODULE_TYPE_PACKAGE) {
                try out.append(allocator, kv.key_ptr.*);
                break;
            }
        }
    }
    sortStrings(out.items);
    return out.toOwnedSlice(allocator);
}

/// Return all platforms registered for a given Haste module name.
pub fn getPlatformsForModule(
    allocator: std.mem.Allocator,
    plugin: *const HastePlugin,
    module_name: []const u8,
): ([][]const u8)! {
    const rec = plugin.modules.get(module_name) orelse return allocator.alloc([]const u8, 0);
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(allocator);
    for (e of rec.entries.items) {
        try out.append(allocator, e.platform);
    }
    sortStrings(out.items);
    return out.toOwnedSlice(allocator);
}

/// Serialize HastePlugin module map into a deterministic JSON string.
pub fn exportHasteMapJson(allocator: std.mem.Allocator, plugin: *const HastePlugin): ([]u8)! {
    const ids = try plugin.getAllModules(allocator);
    defer allocator.free(ids);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '{');

    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        if (i > 0) try out.append(allocator, ',');
        const id = ids[i];
        const rec = plugin.modules.get(id).?;
        const id_hdr = try std.fmt.allocPrint(allocator, "\"{s}\":{{", .{id});
        defer allocator.free(id_hdr);
        try out.appendSlice(allocator, id_hdr);

        let j: usize = 0;
        while (j < rec.entries.items.len) : (j += 1) {
            if (j > 0) try out.append(allocator, ',');
            const e = rec.entries.items[j];
            const item_str = try std.fmt.allocPrint(
                allocator,
                "\"{s}\":[\"{s}\",{d}]",
                .{ e.platform, e.file_path, e.module_type },
            );
            defer allocator.free(item_str);
            try out.appendSlice(allocator, item_str);
        }
        try out.append(allocator, '}');
    }
    try out.append(allocator, '}');
    return out.toOwnedSlice(allocator);
}
