// Source: crates.io/gix-submodule@0.37.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 567 -> CP LOC: 671 (118.3%)
// Primitives for describing git submodules (.gitmodules parsing, overrides, active state, validation).
// Pure CP port of crates.io/gix-submodule@0.37.0.

const std = @import("std");
import { File as ConfigFile, Metadata, InitOptions } from "../../gix-config/src/index.cp";

export { Ignore, FetchRecurse, Branch, Update } from "./config.cp";
export { ActiveSpec, IsActivePlatform } from "./is_active_platform.cp";
export { SubmoduleUrl, SubmoduleActiveEntry, validateSubmodulePath, parseSubmoduleUrl } from "./access.cp";

import { Ignore, FetchRecurse, Branch, Update } from "./config.cp";
import { IsActivePlatform } from "./is_active_platform.cp";
import {
    SubmoduleUrl,
    SubmoduleActiveEntry,
    collectModuleNames,
    findNameByPath,
    lookupTryPath,
    lookupPath,
    lookupUrl,
    lookupUpdate,
    lookupBranch,
    lookupFetchRecurse,
    lookupIgnore,
    lookupShallow,
    evaluateNamesAndActiveState,
} from "./access.cp";

/// Errors returned by gix-submodule operations.
pub const SubmoduleError = error {
    ParseFailed, MissingPath, InvalidPath, PathOutsideWorktree,
    MissingUrl, InvalidUrl, InvalidUpdate, SharedUpdateCommandDisallowed,
    InvalidBranch, InvalidFetchRecurse, InvalidIgnore, InvalidActiveSpec,
    InvalidBoolean, OutOfMemory,
};

const OVERRIDE_FIELDS: [5][]const u8 = ["url", "fetchRecurseSubmodules", "ignore", "update", "branch"];

/// All relevant information about git submodules, typically parsed from `.gitmodules`
/// with optional overrides applied from superproject configuration.
pub struct SubmoduleFile {
    alloc: std.mem.Allocator,
    config: *ConfigFile,
    config_path_buf: ([]u8)?,
    module_names: std.StringHashMapUnmanaged(u8),
    overridden_updates: std.StringHashMapUnmanaged(u8),

    /// Parse `bytes` as `.gitmodules` configuration and apply submodule overrides from `override_config`.
    pub static fn fromBytes(
        alloc: std.mem.Allocator,
        bytes: []const u8,
        config_path: ([]const u8)?,
        override_config: (*ConfigFile)?,
    ): !SubmoduleFile {
        const parsed = ConfigFile.fromBytesNoIncludes(alloc, bytes, Metadata.api(), InitOptions.defaultOptions());
        if (!parsed.isOk()) return error.ParseFailed;

        let cfg_ptr = try unsafe { alloc.create(ConfigFile) };
        cfg_ptr.* = parsed.file.?;

        let f = SubmoduleFile {
            alloc: alloc,
            config: cfg_ptr,
            config_path_buf: if (p := config_path) try unsafe { alloc.dupe(u8, p) } else null,
            module_names: std.StringHashMapUnmanaged(u8).empty,
            overridden_updates: std.StringHashMapUnmanaged(u8).empty,
        };
        errdefer f.deinit();

        if (secs_opt := f.config.sectionsByName("submodule")) {
            let secs = secs_opt;
            defer secs.deinit(alloc);
            for (sec of secs.items) {
                if (sub := sec.header().subsectionName()) {
                    if (!f.module_names.contains(sub)) {
                        const k_dup = try unsafe { alloc.dupe(u8, sub) };
                        try f.module_names.put(alloc, k_dup, 1);
                    }
                }
            }
        }

        if (ov := override_config) try f.appendSubmoduleOverrides(ov);
        return f;
    }

    pub fn deinit(*_) {
        _.config.deinit();
        unsafe { _.alloc.destroy(_.config); }
        if (p := _.config_path_buf) unsafe { _.alloc.free(p); }
        _.config_path_buf = null;
        let it1 = _.module_names.keyIterator();
        while (k := it1.next()) unsafe { _.alloc.free(k.*); }
        _.module_names.deinit(_.alloc);
        let it2 = _.overridden_updates.keyIterator();
        while (k := it2.next()) unsafe { _.alloc.free(k.*); }
        _.overridden_updates.deinit(_.alloc);
    }

    /// Apply submodule overrides (`url`, `fetchRecurseSubmodules`, `ignore`, `update`, `branch`)
    /// from superproject `override_config`.
    pub fn appendSubmoduleOverrides(*_, override_config: *ConfigFile): !void {
        let secs_opt = override_config.sectionsByName("submodule");
        if (secs_opt == null) return;
        let secs = secs_opt.?;
        defer secs.deinit(_.alloc);

        for (sec of secs.items) {
            const module_name = sec.header().subsectionName() orelse continue;
            let has_any = false;
            for (field of OVERRIDE_FIELDS) {
                if (v := sec.value(_.alloc, field)) {
                    unsafe { _.alloc.free(v); }
                    has_any = true;
                    break;
                }
            }
            if (!has_any) continue;

            const dest_res = _.config.newSection("submodule", module_name);
            if (!dest_res.isOk()) return error.ParseFailed;
            let dest = dest_res.section.?;

            for (field of OVERRIDE_FIELDS) {
                if (val := sec.value(_.alloc, field)) {
                    defer { unsafe { _.alloc.free(val); } }
                    * = dest.push(field, val);
                    if (std.mem.eql(u8, field, "update") && !_.overridden_updates.contains(module_name)) {
                        const k_dup = try unsafe { _.alloc.dupe(u8, module_name) };
                        try _.overridden_updates.put(_.alloc, k_dup, 1);
                    }
                }
            }
        }
    }

    pub fn configPtr(*_): *ConfigFile { return _.config; }
    pub fn configPath(): ([]const u8)? { return _.config_path_buf; }
    pub fn names(*_): !std.ArrayListUnmanaged([]u8) { return collectModuleNames(_.alloc, _.config, &_.module_names); }
    pub fn nameByPath(*_, relative_path: []const u8): !([]u8)? { return findNameByPath(_.alloc, _.config, &_.module_names, relative_path); }
    pub fn tryPath(*_, name: []const u8): !([]u8)? { return lookupTryPath(_.alloc, _.config, name); }
    pub fn path(*_, name: []const u8): ![]u8 { return lookupPath(_.alloc, _.config, name); }
    pub fn url(*_, name: []const u8): !SubmoduleUrl { return lookupUrl(_.alloc, _.config, name); }
    pub fn update(*_, name: []const u8): !Update? { return lookupUpdate(_.alloc, _.config, &_.overridden_updates, name); }
    pub fn branch(*_, name: []const u8): !Branch? { return lookupBranch(_.alloc, _.config, name); }
    pub fn fetchRecurse(*_, name: []const u8): !FetchRecurse? { return lookupFetchRecurse(_.alloc, _.config, name); }
    pub fn ignore(*_, name: []const u8): !Ignore? { return lookupIgnore(_.alloc, _.config, name); }
    pub fn shallow(*_, name: []const u8): !bool? { return lookupShallow(_.config, name); }
    pub fn isActivePlatform(*_, super_config: *ConfigFile): !IsActivePlatform { return IsActivePlatform.initFromConfig(_.alloc, super_config); }
    pub fn namesAndActiveState(*_, super_config: *ConfigFile): !std.ArrayListUnmanaged(SubmoduleActiveEntry) {
        return evaluateNamesAndActiveState(_.alloc, _.config, &_.module_names, super_config);
    }
}

pub type File = SubmoduleFile;
