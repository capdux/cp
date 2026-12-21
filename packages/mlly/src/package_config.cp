const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    DEFAULT_CONDITIONS,
    DEFAULT_EXTENSIONS,
    isNodeBuiltin,
    isRelativeSpecifier,
    fileURLToPath,
    pathToFileURL,
    fileExistsSync,
    readFileTextSync,
} from "./utils.cp";

pub const ResolveError = error {
    InvalidModuleSpecifier,
    InvalidPackageConfig,
    InvalidPackageTarget,
    PackagePathNotExported,
    PackageImportNotDefined,
    ModuleNotFound,
};

pub enum PackageType {
    none,
    commonjs,
    module,
}

pub struct ParsedPackageName {
    pub package_name: []const u8,
    pub package_subpath: []const u8,
    pub is_scoped: bool,
}

pub fn parsePackageName(specifier: []const u8): !ParsedPackageName {
    if (specifier.len == 0) return ResolveError.InvalidModuleSpecifier;
    let sep_idx = std.mem.indexOfScalar(u8, specifier, '/');
    let is_scoped = false;
    if (specifier[0] == '@') {
        is_scoped = true;
        if (sep_idx == null) return ResolveError.InvalidModuleSpecifier;
        const after = specifier[sep_idx.? + 1..specifier.len];
        const second = std.mem.indexOfScalar(u8, after, '/');
        sep_idx = if (second != null) sep_idx.? + 1 + second.? else null;
    }

    const pkg_name = if (sep_idx != null) specifier[0..sep_idx.?] else specifier;
    if (pkg_name.len == 0 || pkg_name[0] == '.' ||
        std.mem.indexOfScalar(u8, pkg_name, '\\') != null ||
        std.mem.indexOfScalar(u8, pkg_name, '%') != null)
    {
        return ResolveError.InvalidModuleSpecifier;
    }
    const subpath = if (sep_idx != null) specifier[sep_idx.?..specifier.len] else "";
    return ParsedPackageName {
        package_name: pkg_name,
        package_subpath: subpath,
        is_scoped: is_scoped,
    };
}

pub fn isArrayIndex(key: []const u8): bool {
    if (key.len == 0) return false;
    if (key.len > 1 && key[0] == '0') return false;
    for (i of 0..key.len) {
        if (key[i] < '0' || key[i] > '9') return false;
    }
    const v = std.fmt.parseInt(u64, key, 10) catch return false;
    return v <= 4294967294;
}

pub fn patternKeyCompare(a: []const u8, b: []const u8): i32 {
    const a_star = std.mem.indexOfScalar(u8, a, '*');
    const b_star = std.mem.indexOfScalar(u8, b, '*');
    const base_len_a = if (a_star != null) a_star.? + 1 else a.len;
    const base_len_b = if (b_star != null) b_star.? + 1 else b.len;
    if (base_len_a > base_len_b) return -1;
    if (base_len_b > base_len_a) return 1;
    if (a_star == null) return 1;
    if (b_star == null) return -1;
    if (a.len > b.len) return -1;
    if (b.len > a.len) return 1;
    return 0;
}

pub fn hasCondition(conditions: []const []const u8, cond: []const u8): bool {
    if (std.mem.eql(u8, cond, "default")) return true;
    for (i of 0..conditions.len) {
        if (std.mem.eql(u8, conditions[i], cond)) return true;
    }
    return false;
}

pub fn isConditionalExportsMainSugar(exports_val: std.json.Value): bool {
    if (exports_val == .string || exports_val == .array) return true;
    if (exports_val != .object) return false;
    let it = exports_val.object.iterator();
    let has_dot = false;
    let has_non_dot = false;
    while (entry := it.next()) {
        const k = entry.key_ptr.*;
        if (k.len > 0 && k[0] == '.') {
            has_dot = true;
        } else {
            has_non_dot = true;
        }
    }
    return has_non_dot && !has_dot;
}

fn validateTargetString(target: []const u8, internal: bool): bool {
    if (!internal && !std.mem.startsWith(u8, target, "./")) return false;
    if (std.mem.indexOf(u8, target, "/../") != null || std.mem.endsWith(u8, target, "/..")) return false;
    if (std.mem.indexOf(u8, target, "/node_modules/") != null) return false;
    return true;
}

fn substitutePattern(alloc: std.mem.Allocator, target: []const u8, pattern_match: ([]const u8)?): ![]u8 {
    if (pattern_match == null) return try unsafe { alloc.dupe(u8, target) };
    const pm = pattern_match.?;
    let out = OwnedBytes.init(alloc);
    for (i of 0..target.len) {
        if (target[i] == '*') {
            try out.appendSlice(pm);
        } else {
            try out.appendByte(target[i]);
        }
    }
    return try out.toOwnedSlice();
}

pub fn resolvePackageTarget(
    alloc: std.mem.Allocator,
    pkg_dir: []const u8,
    target: std.json.Value,
    pattern_match: ([]const u8)?,
    internal: bool,
    conditions: []const []const u8,
): !([]u8)? {
    if (target == .string) {
        const t_str = target.string;
        if (!validateTargetString(t_str, internal)) return ResolveError.InvalidPackageTarget;
        const expanded = try substitutePattern(alloc, t_str, pattern_match);
        defer { unsafe { alloc.free(expanded); } }
        if (std.mem.startsWith(u8, expanded, "./")) {
            const parts: [2][]const u8 = [pkg_dir, expanded];
            return try std.fs.path.resolve(alloc, &parts);
        }
        return try unsafe { alloc.dupe(u8, expanded) };
    }

    if (target == .array) {
        for (i of 0..target.array.items.len) {
            const res = resolvePackageTarget(alloc, pkg_dir, target.array.items[i], pattern_match, internal, conditions) catch continue;
            if (res != null) return res;
        }
        return null;
    }

    if (target == .object) {
        let it = target.object.iterator();
        while (entry := it.next()) {
            const cond = entry.key_ptr.*;
            if (hasCondition(conditions, cond)) {
                const res = try resolvePackageTarget(alloc, pkg_dir, entry.value_ptr.*, pattern_match, internal, conditions);
                if (res != null) return res;
            }
        }
        return null;
    }

    return null;
}

pub fn packageExportsResolve(
    alloc: std.mem.Allocator,
    pkg_dir: []const u8,
    subpath_in: []const u8,
    exports_val: std.json.Value,
    conditions: []const []const u8,
): !([]u8)? {
    const subpath = if (subpath_in.len == 0) "." else subpath_in;

    if (isConditionalExportsMainSugar(exports_val)) {
        if (!std.mem.eql(u8, subpath, ".")) return ResolveError.PackagePathNotExported;
        return try resolvePackageTarget(alloc, pkg_dir, exports_val, null, false, conditions);
    }

    if (exports_val != .object) return ResolveError.PackagePathNotExported;

    // Exact match
    if (exact := exports_val.object.get(subpath)) {
        if (std.mem.indexOfScalar(u8, subpath, '*') == null) {
            return try resolvePackageTarget(alloc, pkg_dir, exact, null, false, conditions);
        }
    }

    // Pattern match (sorted by patternKeyCompare specificity)
    let best_key: ([]const u8)? = null;
    let best_val: std.json.Value? = null;
    let best_match: ([]const u8)? = null;

    let it = exports_val.object.iterator();
    while (entry := it.next()) {
        const k = entry.key_ptr.*;
        const star = std.mem.indexOfScalar(u8, k, '*') orelse continue;
        const prefix = k[0..star];
        const suffix = k[star + 1..k.len];
        if (subpath.len >= prefix.len + suffix.len &&
            std.mem.startsWith(u8, subpath, prefix) &&
            std.mem.endsWith(u8, subpath, suffix))
        {
            if (best_key == null || patternKeyCompare(k, best_key.?) < 0) {
                best_key = k;
                best_val = entry.value_ptr.*;
                best_match = subpath[prefix.len..subpath.len - suffix.len];
            }
        }
    }

    if (best_val != null) {
        return try resolvePackageTarget(alloc, pkg_dir, best_val.?, best_match, false, conditions);
    }
    return ResolveError.PackagePathNotExported;
}

pub fn packageImportsResolve(
    alloc: std.mem.Allocator,
    pkg_dir: []const u8,
    name: []const u8,
    imports_val: std.json.Value,
    conditions: []const []const u8,
): !([]u8)? {
    if (name.len <= 1 || name[0] != '#' || std.mem.startsWith(u8, name, "#/")) {
        return ResolveError.InvalidModuleSpecifier;
    }
    if (imports_val != .object) return ResolveError.PackageImportNotDefined;

    if (exact := imports_val.object.get(name)) {
        return try resolvePackageTarget(alloc, pkg_dir, exact, null, true, conditions);
    }

    let best_key: ([]const u8)? = null;
    let best_val: std.json.Value? = null;
    let best_match: ([]const u8)? = null;
    let it = imports_val.object.iterator();
    while (entry := it.next()) {
        const k = entry.key_ptr.*;
        const star = std.mem.indexOfScalar(u8, k, '*') orelse continue;
        const prefix = k[0..star];
        const suffix = k[star + 1..k.len];
        if (name.len >= prefix.len + suffix.len &&
            std.mem.startsWith(u8, name, prefix) &&
            std.mem.endsWith(u8, name, suffix))
        {
            if (best_key == null || patternKeyCompare(k, best_key.?) < 0) {
                best_key = k;
                best_val = entry.value_ptr.*;
                best_match = name[prefix.len..name.len - suffix.len];
            }
        }
    }
    if (best_val != null) {
        return try resolvePackageTarget(alloc, pkg_dir, best_val.?, best_match, true, conditions);
    }
    return ResolveError.PackageImportNotDefined;
}

pub fn readPackageTypeSync(alloc: std.mem.Allocator, start_dir: []const u8): !PackageType {
    let cur = try unsafe { alloc.dupe(u8, start_dir) };
    defer { unsafe { alloc.free(cur); } }

    while (true) {
        const parts: [2][]const u8 = [cur, "package.json"];
        const pjson = try std.fs.path.resolve(alloc, &parts);
        defer { unsafe { alloc.free(pjson); } }
        if (fileExistsSync(pjson)) {
            const raw_opt = try readFileTextSync(alloc, pjson);
            if (raw_opt != null) {
                defer { unsafe { alloc.free(raw_opt.?); } }
                let parsed = std.json.parseFromSlice(std.json.Value, alloc, raw_opt.?, .{}) catch {
                    return PackageType.none;
                };
                defer parsed.deinit();
                if (parsed.value == .object) {
                    if (t_val := parsed.value.object.get("type")) {
                        if (t_val == .string) {
                            if (std.mem.eql(u8, t_val.string, "module")) return PackageType.module;
                            if (std.mem.eql(u8, t_val.string, "commonjs")) return PackageType.commonjs;
                        }
                    }
                }
                return PackageType.commonjs;
            }
        }
        const parent = std.fs.path.dirname(cur) orelse break;
        if (std.mem.eql(u8, parent, cur)) break;
        const next_cur = try unsafe { alloc.dupe(u8, parent) };
        unsafe { alloc.free(cur); }
        cur = next_cur;
    }
    return PackageType.none;
}

pub fn tryResolveFileWithExtensions(alloc: std.mem.Allocator, base_path: []const u8, extensions: []const []const u8): !([]u8)? {
    if (fileExistsSync(base_path)) {
        return try unsafe { alloc.dupe(u8, base_path) };
    }
    for (i of 0..extensions.len) {
        const cand = try std.fmt.allocPrint(alloc, "{s}{s}", .{ base_path, extensions[i] });
        if (fileExistsSync(cand)) return cand;
        unsafe { alloc.free(cand); }
    }
    for (i of 0..extensions.len) {
        const cand = try std.fmt.allocPrint(alloc, "{s}/index{s}", .{ base_path, extensions[i] });
        if (fileExistsSync(cand)) return cand;
        unsafe { alloc.free(cand); }
    }
    return null;
}

pub fn moduleResolveSync(
    alloc: std.mem.Allocator,
    specifier: []const u8,
    base_dir: []const u8,
    conditions: []const []const u8,
    extensions: []const []const u8,
): !([]u8)? {
    const conds = if (conditions.len > 0) conditions else &DEFAULT_CONDITIONS;
    const exts = if (extensions.len > 0) extensions else &DEFAULT_EXTENSIONS;

    if (isNodeBuiltin(specifier)) {
        if (std.mem.startsWith(u8, specifier, "node:")) return try unsafe { alloc.dupe(u8, specifier) };
        return try std.fmt.allocPrint(alloc, "node:{s}", .{ specifier });
    }

    if (std.mem.startsWith(u8, specifier, "file://")) {
        const fp = try fileURLToPath(alloc, specifier);
        defer { unsafe { alloc.free(fp); } }
        return try tryResolveFileWithExtensions(alloc, fp, exts);
    }

    if (isRelativeSpecifier(specifier) || std.mem.startsWith(u8, specifier, "/")) {
        const parts: [2][]const u8 = [base_dir, specifier];
        const abs = try std.fs.path.resolve(alloc, &parts);
        defer { unsafe { alloc.free(abs); } }
        return try tryResolveFileWithExtensions(alloc, abs, exts);
    }

    // Bare package resolution walking node_modules upward
    const parsed_pkg = try parsePackageName(specifier);
    const subpath_dot = if (parsed_pkg.package_subpath.len > 0)
        try std.fmt.allocPrint(alloc, ".{s}", .{ parsed_pkg.package_subpath })
    else
        try unsafe { alloc.dupe(u8, ".") };
    defer { unsafe { alloc.free(subpath_dot); } }

    let cur = try unsafe { alloc.dupe(u8, base_dir) };
    defer { unsafe { alloc.free(cur); } }
    while (true) {
        const pkg_parts: [3][]const u8 = [cur, "node_modules", parsed_pkg.package_name];
        const pkg_dir = try std.fs.path.resolve(alloc, &pkg_parts);
        defer { unsafe { alloc.free(pkg_dir); } }

        const pjson_parts: [2][]const u8 = [pkg_dir, "package.json"];
        const pjson_path = try std.fs.path.resolve(alloc, &pjson_parts);
        defer { unsafe { alloc.free(pjson_path); } }

        if (fileExistsSync(pjson_path)) {
            const raw_opt = try readFileTextSync(alloc, pjson_path);
            if (raw_opt != null) {
                defer { unsafe { alloc.free(raw_opt.?); } }
                let parsed = std.json.parseFromSlice(std.json.Value, alloc, raw_opt.?, .{}) catch null;
                if (parsed != null) {
                    defer parsed.?.deinit();
                    if (parsed.?.value == .object) {
                        if (exp := parsed.?.value.object.get("exports")) {
                            const resolved = try packageExportsResolve(alloc, pkg_dir, subpath_dot, exp, conds);
                            if (resolved != null) return resolved;
                        }
                        if (std.mem.eql(u8, subpath_dot, ".")) {
                            if (main_val := parsed.?.value.object.get("main")) {
                                if (main_val == .string) {
                                    const mp: [2][]const u8 = [pkg_dir, main_val.string];
                                    const m_abs = try std.fs.path.resolve(alloc, &mp);
                                    defer { unsafe { alloc.free(m_abs); } }
                                    const found = try tryResolveFileWithExtensions(alloc, m_abs, exts);
                                    if (found != null) return found;
                                }
                            }
                        }
                    }
                }
            }
            const sub_parts: [2][]const u8 = [pkg_dir, subpath_dot];
            const sub_abs = try std.fs.path.resolve(alloc, &sub_parts);
            defer { unsafe { alloc.free(sub_abs); } }
            const found = try tryResolveFileWithExtensions(alloc, sub_abs, exts);
            if (found != null) return found;
        }

        const parent = std.fs.path.dirname(cur) orelse break;
        if (std.mem.eql(u8, parent, cur)) break;
        const next_cur = try unsafe { alloc.dupe(u8, parent) };
        unsafe { alloc.free(cur); }
        cur = next_cur;
    }
    return null;
}

pub fn resolveToFileUrlSync(
    alloc: std.mem.Allocator,
    specifier: []const u8,
    base_dir: []const u8,
    conditions: []const []const u8,
    extensions: []const []const u8,
): !([]u8)? {
    const p = (try moduleResolveSync(alloc, specifier, base_dir, conditions, extensions)) orelse return null;
    defer { unsafe { alloc.free(p); } }
    if (std.mem.startsWith(u8, p, "node:")) return try unsafe { alloc.dupe(u8, p) };
    return try pathToFileURL(alloc, p);
}
