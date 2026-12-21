// High-level and per-submodule accessors with validation for gix-submodule.
// Mirrors crates.io/gix-submodule/src/access.rs.

const std = @import("std");
import { File as ConfigFile } from "../../gix-config/src/index.cp";
import { Branch, FetchRecurse, Ignore, Update } from "./config.cp";
import { IsActivePlatform } from "./is_active_platform.cp";

/// Parsed Git submodule URL (standard URL, SCP-like, or relative/local file path).
pub struct SubmoduleUrl {
    raw: []u8,
    scheme: ([]u8)?,
    host: ([]u8)?,
    path: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.raw); }
        if (s := _.scheme) unsafe { alloc.free(s); }
        if (h := _.host) unsafe { alloc.free(h); }
        unsafe { alloc.free(_.path); }
    }

    pub fn isRelative(): bool {
        return _.scheme == null && _.host == null &&
            (std.mem.startsWith(u8, _.path, "./") || std.mem.startsWith(u8, _.path, "../"));
    }
}

/// Pair of submodule name and its evaluated active state.
pub struct SubmoduleActiveEntry {
    name: []u8,
    active: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
    }
}

/// Validate a submodule checkout path (must be non-empty, relative, and stay within the worktree).
pub fn validateSubmodulePath(alloc: std.mem.Allocator, path_bytes: []const u8): ![]u8 {
    if (path_bytes.len == 0) return error.MissingPath;
    if (path_bytes[0] == '/' || path_bytes[0] == '\\') return error.InvalidPath;
    if (path_bytes.len >= 2 && std.ascii.isAlphabetic(path_bytes[0]) && path_bytes[1] == ':') {
        return error.InvalidPath;
    }

    let depth: i64 = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= path_bytes.len) {
        if (i == path_bytes.len || path_bytes[i] == '/' || path_bytes[i] == '\\') {
            const comp = path_bytes[start..i];
            if (comp.len > 0 && !std.mem.eql(u8, comp, ".")) {
                if (std.mem.eql(u8, comp, "..")) {
                    depth -= 1;
                    if (depth < 0) return error.PathOutsideWorktree;
                } else {
                    depth += 1;
                }
            }
            start = i + 1;
        }
        i += 1;
    }
    return try unsafe { alloc.dupe(u8, path_bytes) };
}

/// Validate and parse a submodule URL (RFC 3986 scheme://host/path, SCP user@host:path, or local/relative path).
pub fn parseSubmoduleUrl(alloc: std.mem.Allocator, raw_url: []const u8): !SubmoduleUrl {
    if (raw_url.len == 0) return error.MissingUrl;
    if (std.mem.indexOfScalar(u8, raw_url, 0) != null) return error.InvalidUrl;

    const raw_dup = try unsafe { alloc.dupe(u8, raw_url) };
    errdefer { unsafe { alloc.free(raw_dup); } }

    if (sep := std.mem.indexOf(u8, raw_url, "://")) {
        if (sep == 0) return error.InvalidUrl;
        const scheme = try unsafe { alloc.dupe(u8, raw_url[0..sep]) };
        errdefer { unsafe { alloc.free(scheme); } }
        const after = raw_url[sep + 3 ..];
        if (std.mem.eql(u8, scheme, "file")) {
            return SubmoduleUrl { raw: raw_dup, scheme: scheme, host: null, path: try unsafe { alloc.dupe(u8, after) } };
        }
        const slash = std.mem.indexOfScalar(u8, after, '/') orelse after.len;
        const auth = after[0..slash];
        const host_part = if (at := std.mem.indexOfScalar(u8, auth, '@')) auth[at + 1 ..] else auth;
        const host_no_port = if (col := std.mem.indexOfScalar(u8, host_part, ':')) host_part[0..col] else host_part;
        if (host_no_port.len == 0) return error.InvalidUrl;
        const host_dup = try unsafe { alloc.dupe(u8, host_no_port) };
        errdefer { unsafe { alloc.free(host_dup); } }
        const path_part = if (slash < after.len) after[slash..] else "";
        return SubmoduleUrl { raw: raw_dup, scheme: scheme, host: host_dup, path: try unsafe { alloc.dupe(u8, path_part) } };
    }

    if (colon := std.mem.indexOfScalar(u8, raw_url, ':')) {
        const prefix = raw_url[0..colon];
        if (colon > 1 && std.mem.indexOfScalar(u8, prefix, '/') == null) {
            const host_part = if (at := std.mem.indexOfScalar(u8, prefix, '@')) prefix[at + 1 ..] else prefix;
            const scheme = try unsafe { alloc.dupe(u8, "ssh") };
            errdefer { unsafe { alloc.free(scheme); } }
            const host_dup = try unsafe { alloc.dupe(u8, host_part) };
            errdefer { unsafe { alloc.free(host_dup); } }
            return SubmoduleUrl { raw: raw_dup, scheme: scheme, host: host_dup, path: try unsafe { alloc.dupe(u8, raw_url[colon + 1 ..]) } };
        }
    }

    return SubmoduleUrl { raw: raw_dup, scheme: null, host: null, path: try unsafe { alloc.dupe(u8, raw_url) } };
}

/// Collect unique submodule names that appear in `.gitmodules`.
pub fn collectModuleNames(
    alloc: std.mem.Allocator,
    config: *ConfigFile,
    module_names_set: *const std.StringHashMapUnmanaged(u8),
): !std.ArrayListUnmanaged([]u8) {
    let out = std.ArrayListUnmanaged([]u8).empty;
    errdefer { for (item of out.items) unsafe { alloc.free(item); } out.deinit(alloc); }
    let seen = std.StringHashMapUnmanaged(u8).empty;
    defer seen.deinit(alloc);

    let secs_opt = config.sectionsByName("submodule");
    if (secs_opt == null) return out;
    let secs = secs_opt.?;
    defer secs.deinit(alloc);

    for (sec of secs.items) {
        if (sub := sec.header().subsectionName()) {
            if (!module_names_set.contains(sub)) continue;
            if (!seen.contains(sub)) {
                try seen.put(alloc, sub, 1);
                try out.append(alloc, try unsafe { alloc.dupe(u8, sub) });
            }
        }
    }
    return out;
}

/// Find the submodule name whose configured path matches `relative_path`.
pub fn findNameByPath(
    alloc: std.mem.Allocator,
    config: *ConfigFile,
    module_names_set: *const std.StringHashMapUnmanaged(u8),
    relative_path: []const u8,
): !([]u8)? {
    let names = try collectModuleNames(alloc, config, module_names_set);
    defer { for (n of names.items) unsafe { alloc.free(n); } names.deinit(alloc); }
    for (name of names.items) {
        if (p := try lookupTryPath(alloc, config, name)) {
            defer { unsafe { alloc.free(p); } }
            if (std.mem.eql(u8, p, relative_path)) return try unsafe { alloc.dupe(u8, name) };
        }
    }
    return null;
}

pub fn lookupTryPath(alloc: std.mem.Allocator, config: *ConfigFile, name: []const u8): !([]u8)? {
    const raw = config.stringBy("submodule", name, "path") orelse return null;
    defer { unsafe { alloc.free(raw); } }
    return try validateSubmodulePath(alloc, raw);
}

pub fn lookupPath(alloc: std.mem.Allocator, config: *ConfigFile, name: []const u8): ![]u8 {
    return (try lookupTryPath(alloc, config, name)) orelse return error.MissingPath;
}

pub fn lookupUrl(alloc: std.mem.Allocator, config: *ConfigFile, name: []const u8): !SubmoduleUrl {
    const raw = config.stringBy("submodule", name, "url") orelse return error.MissingUrl;
    defer { unsafe { alloc.free(raw); } }
    return try parseSubmoduleUrl(alloc, raw);
}

pub fn lookupUpdate(
    alloc: std.mem.Allocator,
    config: *ConfigFile,
    overridden_updates: *const std.StringHashMapUnmanaged(u8),
    name: []const u8,
): !Update? {
    const raw = config.stringBy("submodule", name, "update") orelse return null;
    defer { unsafe { alloc.free(raw); } }
    let parsed = try Update.parse(alloc, raw);
    errdefer parsed.deinit(alloc);
    if (parsed.isCommand() && !overridden_updates.contains(name)) return error.SharedUpdateCommandDisallowed;
    return parsed;
}

pub fn lookupBranch(alloc: std.mem.Allocator, config: *ConfigFile, name: []const u8): !Branch? {
    const raw = config.stringBy("submodule", name, "branch") orelse return null;
    defer { unsafe { alloc.free(raw); } }
    return try Branch.parse(alloc, raw);
}

pub fn lookupFetchRecurse(alloc: std.mem.Allocator, config: *ConfigFile, name: []const u8): !FetchRecurse? {
    const bres = config.booleanBy("submodule", name, "fetchRecurseSubmodules");
    if (bres.isOk()) return try FetchRecurse.fromBoolOrRaw(bres.value, null);
    const raw = config.stringBy("submodule", name, "fetchRecurseSubmodules") orelse return error.InvalidFetchRecurse;
    defer { unsafe { alloc.free(raw); } }
    return try FetchRecurse.fromBoolOrRaw(null, raw);
}

pub fn lookupIgnore(alloc: std.mem.Allocator, config: *ConfigFile, name: []const u8): !Ignore? {
    const raw = config.stringBy("submodule", name, "ignore") orelse return null;
    defer { unsafe { alloc.free(raw); } }
    return Ignore.parse(raw) orelse return error.InvalidIgnore;
}

pub fn lookupShallow(config: *ConfigFile, name: []const u8): !bool? {
    const bres = config.booleanBy("submodule", name, "shallow");
    if (!bres.isOk()) return error.InvalidBoolean;
    return bres.value;
}

pub fn evaluateNamesAndActiveState(
    alloc: std.mem.Allocator,
    modules_config: *ConfigFile,
    module_names_set: *const std.StringHashMapUnmanaged(u8),
    super_config: *ConfigFile,
): !std.ArrayListUnmanaged(SubmoduleActiveEntry) {
    let platform = try IsActivePlatform.initFromConfig(alloc, super_config);
    defer platform.deinit();
    let names = try collectModuleNames(alloc, modules_config, module_names_set);
    defer { for (n of names.items) unsafe { alloc.free(n); } names.deinit(alloc); }
    let results = std.ArrayListUnmanaged(SubmoduleActiveEntry).empty;
    errdefer { for (*r of results.items) r.deinit(alloc); results.deinit(alloc); }
    for (name of names.items) {
        try results.append(alloc, SubmoduleActiveEntry {
            name: try unsafe { alloc.dupe(u8, name) },
            active: try platform.isActive(super_config, name),
        });
    }
    return results;
}
