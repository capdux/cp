// HastePlugin & haste utilities for metro-file-map@0.88.1
// (ports of HastePlugin.js, getPlatformExtension.js, computeConflicts.js,
// DuplicateHasteCandidatesError.js, HasteConflictsError.js, plugins/haste/worker.js).

const std = @import("std");
import {
    GENERIC_PLATFORM,
    NATIVE_PLATFORM,
    MODULE_TYPE_MODULE,
    MODULE_TYPE_PACKAGE,
    FileMetaData,
    FileEntry,
    FileMapError,
} from "./constants.cp";
import { basenamePosix, sortStrings } from "./pathUtils.cp";

/// Extract platform extension from a filename (e.g. `Foo.ios.js` -> `"ios"`),
/// returning null if no platform in `platforms` matches (port of `getPlatformExtension.js`).
pub fn getPlatformExtension(file_path: []const u8, platforms: []const []const u8): ([]const u8)? {
    const base = basenamePosix(file_path);
    const last_dot = std.mem.lastIndexOfScalar(u8, base, '.') orelse return null;
    if (last_dot == 0) return null;
    const before_ext = base[0..last_dot];
    const second_dot = std.mem.lastIndexOfScalar(u8, before_ext, '.') orelse return null;
    const candidate = before_ext[second_dot + 1 ..];
    if (candidate.len == 0) return null;
    for (p of platforms) {
        if (std.mem.eql(u8, candidate, p)) return p;
    }
    return null;
}

pub enum HasteConflictKind {
    Duplicate = 0,
    Shadowing = 1,
}

pub struct HasteConflict {
    pub id: []const u8 = "";
    pub platform: ([]const u8)? = null;
    pub absolute_paths: [][]const u8 = &.{};
    pub kind: HasteConflictKind = HasteConflictKind.Duplicate;
}

pub struct DuplicateHasteCandidatesInfo {
    pub name: []const u8 = "";
    pub platform: []const u8 = GENERIC_PLATFORM;
    pub supports_native_platform: bool = false;
    pub duplicate_paths: [][]const u8 = &.{};
}

/// Format a human-readable error message matching upstream `DuplicateHasteCandidatesError`.
pub fn formatDuplicateHasteError(allocator: std.mem.Allocator, info: DuplicateHasteCandidatesInfo): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "The name `");
    try out.appendSlice(allocator, info.name);
    try out.appendSlice(allocator, "` was looked up in the Haste module map. It cannot be resolved, because there exists several different files, or packages, that provide a module for that particular name and platform (");
    try out.appendSlice(allocator, info.platform);
    try out.appendSlice(allocator, "):");
    for (p of info.duplicate_paths) {
        try out.appendSlice(allocator, "\n  * ");
        try out.appendSlice(allocator, p);
    }
    return out.toOwnedSlice(allocator);
}

/// Format a human-readable multi-conflict message matching upstream `HasteConflictsError`.
pub fn formatHasteConflictsError(allocator: std.mem.Allocator, conflicts: []const HasteConflict): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    const hdr = try std.fmt.allocPrint(allocator, "Found {d} Haste naming conflict(s):", .{conflicts.len});
    defer allocator.free(hdr);
    try out.appendSlice(allocator, hdr);
    for (c of conflicts) {
        const tag = if (c.kind == HasteConflictKind.Duplicate) "duplicate" else "shadowing";
        const line = try std.fmt.allocPrint(allocator, "\n- [{s}] {s} ({d} paths)", .{ tag, c.id, c.absolute_paths.len });
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
    }
    return out.toOwnedSlice(allocator);
}

pub struct PlatformModuleEntry {
    pub platform: []const u8 = GENERIC_PLATFORM;
    pub file_path: []const u8 = "";
    pub module_type: u8 = MODULE_TYPE_MODULE;
}

pub struct HasteModuleRecord {
    pub entries: std.ArrayList(PlatformModuleEntry) = std.ArrayList(PlatformModuleEntry).empty,
    pub duplicates: std.ArrayList(PlatformModuleEntry) = std.ArrayList(PlatformModuleEntry).empty,

    pub static fn init(): HasteModuleRecord {
        return HasteModuleRecord{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
        _.duplicates.deinit(allocator);
    }

    pub fn findPlatform(platform: []const u8): PlatformModuleEntry? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.platform, platform)) return e;
        }
        return null;
    }

    pub fn hasDuplicateForPlatform(platform: []const u8): bool {
        for (d of _.duplicates.items) {
            if (std.mem.eql(u8, d.platform, platform)) return true;
        }
        return false;
    }
}

pub struct HastePluginOptions {
    pub platforms: []const []const u8 = &.{},
    pub enable_haste_packages: bool = true,
    pub fail_validation_on_conflicts: bool = false,
    pub root_dir: []const u8 = "/",
}

pub struct HastePlugin {
    pub allocator: std.mem.Allocator = undefined;
    pub options: HastePluginOptions = HastePluginOptions{},
    pub modules: std.StringHashMap(HasteModuleRecord) = undefined;
    pub file_to_id: std.StringHashMap([]const u8) = undefined;
    pub owned_strings: std.ArrayList([]u8) = std.ArrayList([]u8).empty;

    pub static fn init(allocator: std.mem.Allocator, options: HastePluginOptions): HastePlugin {
        return HastePlugin{
            allocator: allocator,
            options: options,
            modules: std.StringHashMap(HasteModuleRecord).init(allocator),
            file_to_id: std.StringHashMap([]const u8).init(allocator),
            owned_strings: std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        let it = _.modules.valueIterator();
        while (rec := it.next()) {
            rec.deinit(_.allocator);
        }
        _.modules.deinit();
        _.file_to_id.deinit();
        for (s of _.owned_strings.items) _.allocator.free(s);
        _.owned_strings.deinit(_.allocator);
    }

    fn intern(*_, s: []const u8): ([]const u8)! {
        const dup = try _.allocator.dupe(u8, s);
        try _.owned_strings.append(_.allocator, dup);
        return dup;
    }

    /// Initialize Haste map from an initial set of file entries.
    pub fn initialize(*_, entries: []const FileEntry)! {
        for (e of entries) {
            try _.onChanged(e.path, e.meta);
        }
        if (_.options.fail_validation_on_conflicts) {
            const conflicts = try _.computeConflicts(_.allocator);
            defer {
                for (c of conflicts) _.allocator.free(c.absolute_paths);
                _.allocator.free(conflicts);
            }
            if (conflicts.len > 0) return FileMapError.HasteConflicts;
        }
    }

    /// Register or update a single file in the Haste map.
    pub fn onChanged(*_, normal_path: []const u8, meta: FileMetaData)! {
        // Remove previous binding if path was previously indexed under a different id
        if (old_id := _.file_to_id.get(normal_path)) {
            if (!std.mem.eql(u8, old_id, meta.id)) {
                _.removeFromModuleRecord(old_id, normal_path);
                * = _.file_to_id.remove(normal_path);
            } else {
                return;
            }
        }

        if (meta.id.len == 0) return;
        const is_pkg = std.mem.eql(u8, basenamePosix(normal_path), "package.json");
        if (is_pkg && !_.options.enable_haste_packages) return;

        const mod_type: u8 = if (is_pkg) MODULE_TYPE_PACKAGE else MODULE_TYPE_MODULE;
        const plat = getPlatformExtension(normal_path, _.options.platforms) ?? GENERIC_PLATFORM;

        const key_path = try _.intern(normal_path);
        const key_id = try _.intern(meta.id);
        try _.file_to_id.put(key_path, key_id);

        if (rec_ptr := _.modules.getPtr(key_id)) {
            if (existing := rec_ptr.findPlatform(plat)) {
                if (!std.mem.eql(u8, existing.file_path, key_path)) {
                    try rec_ptr.duplicates.append(_.allocator, PlatformModuleEntry{
                        platform: plat,
                        file_path: key_path,
                        module_type: mod_type,
                    });
                }
            } else {
                try rec_ptr.entries.append(_.allocator, PlatformModuleEntry{
                    platform: plat,
                    file_path: key_path,
                    module_type: mod_type,
                });
            }
        } else {
            let rec = HasteModuleRecord.init();
            try rec.entries.append(_.allocator, PlatformModuleEntry{
                platform: plat,
                file_path: key_path,
                module_type: mod_type,
            });
            try _.modules.put(key_id, rec);
        }
    }

    fn removeFromModuleRecord(*_, id: []const u8, normal_path: []const u8) {
        if (rec_ptr := _.modules.getPtr(id)) {
            let i: usize = 0;
            while (i < rec_ptr.entries.items.len) {
                if (std.mem.eql(u8, rec_ptr.entries.items[i].file_path, normal_path)) {
                    const removed_plat = rec_ptr.entries.items[i].platform;
                    * = rec_ptr.entries.orderedRemove(i);
                    // Promote a duplicate for the same platform if one exists
                    let j: usize = 0;
                    while (j < rec_ptr.duplicates.items.len) : (j += 1) {
                        if (std.mem.eql(u8, rec_ptr.duplicates.items[j].platform, removed_plat)) {
                            const promoted = rec_ptr.duplicates.orderedRemove(j);
                            rec_ptr.entries.append(_.allocator, promoted) catch {};
                            break;
                        }
                    }
                } else {
                    i += 1;
                }
            }
            i = 0;
            while (i < rec_ptr.duplicates.items.len) {
                if (std.mem.eql(u8, rec_ptr.duplicates.items[i].file_path, normal_path)) {
                    * = rec_ptr.duplicates.orderedRemove(i);
                } else {
                    i += 1;
                }
            }
            if (rec_ptr.entries.items.len == 0 && rec_ptr.duplicates.items.len == 0) {
                rec_ptr.deinit(_.allocator);
                * = _.modules.remove(id);
            }
        }
    }

    /// Remove a deleted file from the Haste map.
    pub fn onRemovedFile(*_, normal_path: []const u8) {
        if (kv := _.file_to_id.fetchRemove(normal_path)) {
            _.removeFromModuleRecord(kv.value, normal_path);
        }
    }

    /// Resolve a Haste module path by name, optional platform, and optional native fallback.
    pub fn getModule(
        name: []const u8,
        platform: ([]const u8)?,
        supports_native_platform: bool,
        expected_type: u8?,
    ): ([]const u8)?! {
        const rec = _.modules.get(name) orelse return null;
        const req_type = expected_type ?? MODULE_TYPE_MODULE;

        // Priority: specific platform -> "native" (if supported) -> "g" (generic)
        if (p := platform) {
            if (rec.hasDuplicateForPlatform(p)) return FileMapError.DuplicateHasteCandidates;
            if (e := rec.findPlatform(p)) {
                if (e.module_type == req_type) return e.file_path;
            }
        }
        if (supports_native_platform) {
            if (rec.hasDuplicateForPlatform(NATIVE_PLATFORM)) return FileMapError.DuplicateHasteCandidates;
            if (e := rec.findPlatform(NATIVE_PLATFORM)) {
                if (e.module_type == req_type) return e.file_path;
            }
        }
        if (rec.hasDuplicateForPlatform(GENERIC_PLATFORM)) return FileMapError.DuplicateHasteCandidates;
        if (e := rec.findPlatform(GENERIC_PLATFORM)) {
            if (e.module_type == req_type) return e.file_path;
        }
        return null;
    }

    /// Resolve a Haste package.json path by package name.
    pub fn getPackage(name: []const u8, platform: ([]const u8)?, supports_native_platform: bool): ([]const u8)?! {
        return _.getModule(name, platform, supports_native_platform, MODULE_TYPE_PACKAGE);
    }

    /// Look up the Haste module name provided by `normal_path`.
    pub fn getModuleName(normal_path: []const u8): ([]const u8)? {
        return _.file_to_id.get(normal_path);
    }

    /// Return all registered Haste module names sorted lexicographically.
    pub fn getAllModules(allocator: std.mem.Allocator): ([][]const u8)! {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(allocator);
        let it = _.modules.keyIterator();
        while (k := it.next()) {
            try out.append(allocator, k.*);
        }
        sortStrings(out.items);
        return out.toOwnedSlice(allocator);
    }

    /// Compute all duplicate Haste naming conflicts across the module map.
    pub fn computeConflicts(allocator: std.mem.Allocator): ([]HasteConflict)! {
        let conflicts = std.ArrayList(HasteConflict).empty;
        errdefer conflicts.deinit(allocator);

        let it = _.modules.iterator();
        while (kv := it.next()) {
            const id = kv.key_ptr.*;
            const rec = kv.value_ptr.*;
            if (rec.duplicates.items.len == 0) continue;

            // Group duplicate paths per platform
            for (entry of rec.entries.items) {
                if (!rec.hasDuplicateForPlatform(entry.platform)) continue;
                let paths = std.ArrayList([]const u8).empty;
                errdefer paths.deinit(allocator);
                try paths.append(allocator, entry.file_path);
                for (dup of rec.duplicates.items) {
                    if (std.mem.eql(u8, dup.platform, entry.platform)) {
                        try paths.append(allocator, dup.file_path);
                    }
                }
                sortStrings(paths.items);
                try conflicts.append(allocator, HasteConflict{
                    id: id,
                    platform: if (std.mem.eql(u8, entry.platform, GENERIC_PLATFORM)) null else entry.platform,
                    absolute_paths: try paths.toOwnedSlice(allocator),
                    kind: HasteConflictKind.Duplicate,
                });
            }
        }
        return conflicts.toOwnedSlice(allocator);
    }

    pub fn moduleCount(): usize {
        return _.modules.count();
    }
}
