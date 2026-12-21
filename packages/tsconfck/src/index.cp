// Source: npm/tsconfck@3.1.6 (https://github.com/dominikg/tsconfck, MIT) | Upstream LOC: 1599 -> CP LOC: 1364 (85.3%)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { exists, isDirectory, readFileSync } from "cap:fs";
import { isAbsolutePosix, joinPosix } from "cap:path";
import { JSON, JsonValue, JsonField } from "cap:json";
import { strEq, startsWith, endsWith } from "cap:ascii";

export { toJson, stripBom, stripJsonComments, stripDanglingComma } from "./to_json.cp";
export {
    GLOB_ALL_PATTERN,
    TS_EXTENSIONS,
    JS_EXTENSIONS,
    TSJS_EXTENSIONS,
    isInNodeModules,
    native2posix,
    posix2native,
    normalizeTsPath,
    resolve2posix,
    relativeTsPath,
    hasTsExtension,
    isGlobMatch,
    getJsonField,
    hasJsonField,
    setJsonField,
    cloneJsonValue,
    replaceConfigDirTokens,
} from "./util.cp";
import { toJson } from "./to_json.cp";
import {
    GLOB_ALL_PATTERN,
    isInNodeModules,
    normalizeTsPath,
    resolve2posix,
    relativeTsPath,
    hasTsExtension,
    isGlobMatch,
    getJsonField,
    hasJsonField,
    setJsonField,
    cloneJsonValue,
    replaceConfigDirTokens,
} from "./util.cp";

fn getGlobalIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

pub struct CachedParseEntry {
    pub tsconfig_file: ([]const u8)?,
    pub tsconfig: JsonValue,
    pub extended_files: [][]const u8,
    pub referenced_files: [][]const u8,
    pub is_root_file: bool,
}

pub struct OptPath {
    pub path: ([]u8)? = null,
}

pub struct TSConfckCache {
    pub config_paths: std.StringHashMap(OptPath),
    pub parsed: std.StringHashMap(CachedParseEntry),

    pub static fn init(allocator: std.mem.Allocator): TSConfckCache {
        return TSConfckCache{
            config_paths: std.StringHashMap(OptPath).init(allocator),
            parsed: std.StringHashMap(CachedParseEntry).init(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clear(allocator);
        _.config_paths.deinit();
        _.parsed.deinit();
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        let it1 = _.config_paths.iterator();
        while (entry := it1.next()) {
            unsafe { allocator.free(entry.key_ptr.*); }
            if (v := entry.value_ptr.path) unsafe { allocator.free(v); }
        }
        _.config_paths.clearRetainingCapacity();

        let it2 = _.parsed.iterator();
        while (entry := it2.next()) {
            unsafe { allocator.free(entry.key_ptr.*); }
        }
        _.parsed.clearRetainingCapacity();
    }

    static fn makeConfigKey(buf: []u8, dir: []const u8, config_name: []const u8): []const u8 {
        return std.fmt.bufPrint(buf, "{s}/{s}", .{ dir, config_name }) catch dir;
    }

    pub fn hasConfigPath(dir: []const u8, config_name: []const u8): bool {
        let buf: [4096]u8 = undefined;
        const key = TSConfckCache.makeConfigKey(buf[0..], dir, config_name);
        return _.config_paths.contains(key);
    }

    pub fn getConfigPath(dir: []const u8, config_name: []const u8): ([]const u8)? {
        let buf: [4096]u8 = undefined;
        const key = TSConfckCache.makeConfigKey(buf[0..], dir, config_name);
        const entry = _.config_paths.get(key) orelse return null;
        return entry.path;
    }

    pub fn setConfigPath(*_, allocator: std.mem.Allocator, dir: []const u8, config_path: ([]const u8)?, config_name: []const u8): !void {
        const key = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ dir, config_name });
        let val: ([]u8)? = null;
        if (cp := config_path) {
            val = try unsafe { allocator.dupe(u8, cp) };
        }
        if (old := _.config_paths.fetchRemove(key)) {
            unsafe { allocator.free(old.key); }
            if (ov := old.value.path) unsafe { allocator.free(ov); }
        }
        try _.config_paths.put(key, OptPath{ path: val });
    }

    pub fn hasParseResult(file: []const u8): bool {
        return _.parsed.contains(file);
    }

    pub fn getParseResult(file: []const u8): CachedParseEntry? {
        return _.parsed.get(file);
    }

    pub fn setParseResult(*_, allocator: std.mem.Allocator, file: []const u8, entry: CachedParseEntry): !void {
        const key = try unsafe { allocator.dupe(u8, file) };
        if (old := _.parsed.fetchRemove(key)) {
            unsafe { allocator.free(old.key); }
        }
        try _.parsed.put(key, entry);
    }
}

pub type CachePtr = *TSConfckCache;

pub struct TSConfckFindOptions {
    pub root: ([]const u8)? = null,
    pub config_name: []const u8 = "tsconfig.json",
    pub ignore_node_modules: bool = false,
    pub cache: CachePtr? = null,
}

// Find the closest tsconfig.json (or custom config_name) walking up from filename's directory.
pub fn findTsConfig(allocator: std.mem.Allocator, filename: []const u8, options: TSConfckFindOptions): !OptPath {
    const norm_file = try normalizeTsPath(allocator, filename);
    defer { unsafe { allocator.free(norm_file); } }

    const start_dir = if (exists(norm_file) && isDirectory(norm_file))
        norm_file
    else
        (std.fs.path.dirname(norm_file) orelse norm_file);

    if (options.ignore_node_modules && isInNodeModules(start_dir)) {
        return OptPath{};
    }

    const cfg_name = if (options.config_name.len > 0) options.config_name else "tsconfig.json";
    if (cache := options.cache) {
        if (cache.hasConfigPath(start_dir, cfg_name)) {
            if (hit := cache.getConfigPath(start_dir, cfg_name)) {
                return OptPath{ path: try unsafe { allocator.dupe(u8, hit) } };
            }
            return OptPath{};
        }
    }

    let root_norm: ([]u8)? = null;
    defer if (rn := root_norm) unsafe { allocator.free(rn); }
    if (r := options.root) {
        root_norm = try normalizeTsPath(allocator, r);
    }

    let visited = ManagedVec<[]const u8>.init(allocator);

    let dir = start_dir;
    let found_path: ([]u8)? = null;
    let path_buf: [4096]u8 = undefined;

    while (true) {
        if (cache := options.cache) {
            if (cache.hasConfigPath(dir, cfg_name)) {
                if (hit := cache.getConfigPath(dir, cfg_name)) {
                    found_path = try unsafe { allocator.dupe(u8, hit) };
                }
                break;
            }
        }

        try visited.push(dir);

        const parts: [2][]const u8 = [dir, cfg_name];
        const candidate = joinPosix(parts[0..], path_buf[0..]);
        if (exists(candidate) && !isDirectory(candidate)) {
            found_path = try unsafe { allocator.dupe(u8, candidate) };
            break;
        }

        if (rn := root_norm) {
            if (strEq(dir, rn)) break;
        }
        const parent = std.fs.path.dirname(dir) orelse dir;
        if (strEq(parent, dir)) break;
        dir = parent;
    }

    if (cache := options.cache) {
        for (i of 0..visited.items.len) {
            try cache.setConfigPath(allocator, visited.items[i], found_path, cfg_name);
        }
    }

    return OptPath{ path: found_path };
}

pub fn find(allocator: std.mem.Allocator, filename: []const u8, options: TSConfckFindOptions): !OptPath {
    return try findTsConfig(allocator, filename, options);
}

pub fn findNative(allocator: std.mem.Allocator, filename: []const u8, options: TSConfckFindOptions): !OptPath {
    return try findTsConfig(allocator, filename, options);
}

pub type SkipDirFn = fn ([]const u8) bool;

pub struct TSConfckFindAllOptions {
    pub config_names: []const []const u8 = [],
    pub skip: SkipDirFn? = null,
}

fn matchesConfigName(name: []const u8, config_names: []const []const u8): bool {
    if (config_names.len == 0) return strEq(name, "tsconfig.json");
    for (i of 0..config_names.len) {
        if (strEq(name, config_names[i])) return true;
    }
    return false;
}

fn walkDir(
    allocator: std.mem.Allocator,
    dir_path: []const u8,
    options: TSConfckFindAllOptions,
    files: *std.ArrayList([]u8)
): !void {
    const io = getGlobalIo();
    let dir = std.Io.Dir.openDir(.cwd(), io, dir_path, .{ .iterate = true }) catch return;
    defer dir.close(io);

    let subdirs: std.ArrayList([]u8) = .empty;
    defer {
        for (i of 0..subdirs.items.len) unsafe { allocator.free(subdirs.items[i]); }
        subdirs.deinit(allocator);
    }

    let it = dir.iterate();
    while (entry := it.next(io) catch null) {
        if (entry.kind == .directory) {
            if (skip_fn := options.skip) {
                if (skip_fn(entry.name)) continue;
            }
            const sub = try resolve2posix(allocator, dir_path, entry.name);
            try subdirs.append(allocator, sub);
        } else if (entry.kind == .file) {
            if (matchesConfigName(entry.name, options.config_names)) {
                const full = try resolve2posix(allocator, dir_path, entry.name);
                try files.append(allocator, full);
            }
        }
    }

    for (i of 0..subdirs.items.len) {
        try walkDir(allocator, subdirs.items[i], options, files);
    }
}

// Recursively find all tsconfig.json (or config_names) files inside dir.
pub fn findAll(allocator: std.mem.Allocator, dir: []const u8, options: TSConfckFindAllOptions): ![][]u8 {
    const norm_dir = try normalizeTsPath(allocator, dir);
    defer { unsafe { allocator.free(norm_dir); } }
    let files: std.ArrayList([]u8) = .empty;
    errdefer {
        for (i of 0..files.items.len) unsafe { allocator.free(files.items[i]); }
        files.deinit(allocator);
    }
    try walkDir(allocator, norm_dir, options, &files);
    return try files.toOwnedSlice(allocator);
}

pub const TSConfckError = error{
    ParseFileFailed,
    ExtendsCircular,
    ExtendsResolveFailed,
    NotRegularFile,
    OutOfMemory,
};

pub const EXTENDABLE_KEYS: [8][]const u8 = [
    "compilerOptions",
    "files",
    "include",
    "exclude",
    "watchOptions",
    "compileOnSave",
    "typeAcquisition",
    "buildOptions",
];

pub const REBASE_KEYS: [12][]const u8 = [
    "files",
    "include",
    "exclude",
    "baseUrl",
    "rootDir",
    "rootDirs",
    "typeRoots",
    "outDir",
    "outFile",
    "declarationDir",
    "excludeDirectories",
    "excludeFiles",
];

pub struct TSConfckParseOptions {
    pub root: ([]const u8)? = null,
    pub config_name: []const u8 = "tsconfig.json",
    pub ignore_node_modules: bool = false,
    pub cache: CachePtr? = null,
    pub resolve_solution: bool = true,
}

pub struct TSConfckExtendedEntry {
    pub tsconfig_file: []const u8,
    pub tsconfig: JsonValue,
}

pub struct TSConfckParseResult {
    pub tsconfig_file: ([]const u8)? = null,
    pub tsconfig: JsonValue,
    pub extended: []TSConfckExtendedEntry = [],
    pub referenced: []TSConfckParseResult = [],
    pub solution_file: ([]const u8)? = null,
}

fn emptyObject(): JsonValue {
    return JsonValue{ tag: .Object, obj_val: [] };
}

fn isInList(list: []const []const u8, key: []const u8): bool {
    for (i of 0..list.len) {
        if (strEq(list[i], key)) return true;
    }
    return false;
}

pub fn isJSConfig(config_file: []const u8): bool {
    const base = std.fs.path.basename(config_file);
    return strEq(base, "jsconfig.json");
}

// Apply TypeScript's default compilerOptions for jsconfig.json files.
pub fn applyJsConfigDefaults(allocator: std.mem.Allocator, tsconfig: JsonValue, config_file: []const u8): !JsonValue {
    if (!isJSConfig(config_file)) return tsconfig;
    let co = getJsonField(tsconfig, "compilerOptions") orelse emptyObject();
    if (!hasJsonField(co, "allowJs")) co = try setJsonField(allocator, co, "allowJs", JsonValue{ tag: .Bool, bool_val: true });
    if (!hasJsonField(co, "maxNodeModuleJsDepth")) co = try setJsonField(allocator, co, "maxNodeModuleJsDepth", JsonValue{ tag: .Number, num_val: 2.0 });
    if (!hasJsonField(co, "allowSyntheticDefaultImports")) co = try setJsonField(allocator, co, "allowSyntheticDefaultImports", JsonValue{ tag: .Bool, bool_val: true });
    if (!hasJsonField(co, "skipLibCheck")) co = try setJsonField(allocator, co, "skipLibCheck", JsonValue{ tag: .Bool, bool_val: true });
    if (!hasJsonField(co, "noEmit")) co = try setJsonField(allocator, co, "noEmit", JsonValue{ tag: .Bool, bool_val: true });
    return try setJsonField(allocator, tsconfig, "compilerOptions", co);
}

// Normalize compilerOptions.baseUrl to an absolute posix path unless it starts with '${' or is already absolute.
pub fn normalizeTSConfig(allocator: std.mem.Allocator, tsconfig: JsonValue, dir: []const u8): !JsonValue {
    const co = getJsonField(tsconfig, "compilerOptions") orelse return tsconfig;
    const base_val = getJsonField(co, "baseUrl") orelse return tsconfig;
    if (base_val.tag != .String) return tsconfig;
    const base_url = base_val.str_val;
    if (base_url.len == 0 || startsWith(base_url, "${") || isAbsolutePosix(base_url)) return tsconfig;
    const resolved = try resolve2posix(allocator, dir, base_url);
    const updated_co = try setJsonField(allocator, co, "baseUrl", JsonValue{ tag: .String, str_val: resolved });
    return try setJsonField(allocator, tsconfig, "compilerOptions", updated_co);
}

pub fn rebasePath(allocator: std.mem.Allocator, value: []const u8, prepend_path: []const u8): ![]const u8 {
    if (isAbsolutePosix(value) || startsWith(value, "${configDir}")) {
        return value;
    }
    if (prepend_path.len == 0) {
        return try normalizeTsPath(allocator, value);
    }
    let buf: [4096]u8 = undefined;
    const parts: [2][]const u8 = [prepend_path, value];
    const joined = joinPosix(parts[0..], buf[0..]);
    return try normalizeTsPath(allocator, joined);
}

fn rebaseValue(allocator: std.mem.Allocator, key: []const u8, value: JsonValue, prepend_path: []const u8): !JsonValue {
    if (!isInList(REBASE_KEYS[0..], key)) return value;
    if (value.tag == .String) {
        const rebased = try rebasePath(allocator, value.str_val, prepend_path);
        return JsonValue{ tag: .String, str_val: rebased };
    }
    if (value.tag == .Array) {
        let out = try unsafe { allocator.alloc(JsonValue, value.arr_val.len) };
        for (i of 0..value.arr_val.len) {
            if (value.arr_val[i].tag == .String) {
                const rebased = try rebasePath(allocator, value.arr_val[i].str_val, prepend_path);
                out[i] = JsonValue{ tag: .String, str_val: rebased };
            } else {
                out[i] = value.arr_val[i];
            }
        }
        return JsonValue{ tag: .Array, arr_val: out };
    }
    return value;
}

// Merge an extended base tsconfig into the extending child tsconfig, rebasing relative paths.
pub fn extendTSConfig(
    allocator: std.mem.Allocator,
    extending_file: []const u8,
    extending_cfg: JsonValue,
    extended_file: []const u8,
    extended_cfg: JsonValue
): !JsonValue {
    if (extended_cfg.tag != .Object) return extending_cfg;
    const extending_dir = std.fs.path.dirname(extending_file) orelse ".";
    const extended_dir = std.fs.path.dirname(extended_file) orelse ".";
    const rel_path = try relativeTsPath(allocator, extending_dir, extended_dir);
    defer { unsafe { allocator.free(rel_path); } }

    let out = extending_cfg;
    for (i of 0..extended_cfg.obj_val.len) {
        const field = extended_cfg.obj_val[i];
        if (!isInList(EXTENDABLE_KEYS[0..], field.key)) continue;

        if (strEq(field.key, "compilerOptions") && field.value.tag == .Object) {
            let co = getJsonField(out, "compilerOptions") orelse emptyObject();
            for (ci of 0..field.value.obj_val.len) {
                const opt = field.value.obj_val[ci];
                if (hasJsonField(co, opt.key)) continue;
                const rebased = try rebaseValue(allocator, opt.key, opt.value, rel_path);
                co = try setJsonField(allocator, co, opt.key, rebased);
            }
            out = try setJsonField(allocator, out, "compilerOptions", co);
        } else if (!hasJsonField(out, field.key)) {
            if (strEq(field.key, "watchOptions") && field.value.tag == .Object) {
                let wo = emptyObject();
                for (wi of 0..field.value.obj_val.len) {
                    const opt = field.value.obj_val[wi];
                    const rebased = try rebaseValue(allocator, opt.key, opt.value, rel_path);
                    wo = try setJsonField(allocator, wo, opt.key, rebased);
                }
                out = try setJsonField(allocator, out, "watchOptions", wo);
            } else {
                const rebased = try rebaseValue(allocator, field.key, field.value, rel_path);
                out = try setJsonField(allocator, out, field.key, rebased);
            }
        }
    }
    return out;
}

fn checkCandidateFile(allocator: std.mem.Allocator, candidate: []const u8): !OptPath {
    if (exists(candidate) && !isDirectory(candidate)) {
        return OptPath{ path: try normalizeTsPath(allocator, candidate) };
    }
    if (!endsWith(candidate, ".json")) {
        const with_ext = try std.fmt.allocPrint(allocator, "{s}.json", .{candidate});
        if (exists(with_ext) && !isDirectory(with_ext)) {
            const norm = try normalizeTsPath(allocator, with_ext);
            unsafe { allocator.free(with_ext); }
            return OptPath{ path: norm };
        }
        unsafe { allocator.free(with_ext); }
    }
    return OptPath{};
}

// Resolve an "extends" specifier from `from_file` (supports '.', '..', relative, absolute, and node_modules packages).
pub fn resolveExtends(allocator: std.mem.Allocator, raw_extended: []const u8, from_file: []const u8): ![]u8 {
    const from_dir = std.fs.path.dirname(from_file) orelse ".";
    const spec = if (strEq(raw_extended, ".") || strEq(raw_extended, ".."))
        try std.fmt.allocPrint(allocator, "{s}/tsconfig.json", .{raw_extended})
    else
        try unsafe { allocator.dupe(u8, raw_extended) };
    defer { unsafe { allocator.free(spec); } }

    if (isAbsolutePosix(spec)) {
        const hit_opt = try checkCandidateFile(allocator, spec);
        if (hit := hit_opt.path) return hit;
        return TSConfckError.ExtendsResolveFailed;
    }

    if (startsWith(spec, ".")) {
        const cand = try resolve2posix(allocator, from_dir, spec);
        defer { unsafe { allocator.free(cand); } }
        const h1 = try checkCandidateFile(allocator, cand);
        if (hit := h1.path) return hit;
        const as_dir_ts = try std.fmt.allocPrint(allocator, "{s}/tsconfig.json", .{cand});
        defer { unsafe { allocator.free(as_dir_ts); } }
        const h2 = try checkCandidateFile(allocator, as_dir_ts);
        if (hit := h2.path) return hit;
        return TSConfckError.ExtendsResolveFailed;
    }

    // Walk up node_modules directories
    let dir = from_dir;
    while (true) {
        const nm_pkg = try std.fmt.allocPrint(allocator, "{s}/node_modules/{s}", .{ dir, spec });
        const h3 = try checkCandidateFile(allocator, nm_pkg);
        if (hit := h3.path) {
            unsafe { allocator.free(nm_pkg); }
            return hit;
        }
        const nm_ts = try std.fmt.allocPrint(allocator, "{s}/tsconfig.json", .{nm_pkg});
        unsafe { allocator.free(nm_pkg); }
        const h4 = try checkCandidateFile(allocator, nm_ts);
        if (hit := h4.path) {
            unsafe { allocator.free(nm_ts); }
            return hit;
        }
        unsafe { allocator.free(nm_ts); }

        const parent = std.fs.path.dirname(dir) orelse dir;
        if (strEq(parent, dir)) break;
        dir = parent;
    }

    return TSConfckError.ExtendsResolveFailed;
}

pub fn parseFileRaw(allocator: std.mem.Allocator, tsconfig_file: []const u8): !TSConfckExtendedEntry {
    if (!exists(tsconfig_file) || isDirectory(tsconfig_file)) {
        return TSConfckError.ParseFileFailed;
    }
    const raw = readFileSync(tsconfig_file);
    const strict_json = try toJson(allocator, raw);
    // Note: keep strict_json alive because JSON.parse slices directly into it.
    let parsed = JSON.parse(allocator, strict_json) catch return TSConfckError.ParseFileFailed;
    parsed = try applyJsConfigDefaults(allocator, parsed, tsconfig_file);
    const dir = std.fs.path.dirname(tsconfig_file) orelse ".";
    parsed = try normalizeTSConfig(allocator, parsed, dir);
    return TSConfckExtendedEntry{
        tsconfig_file: tsconfig_file,
        tsconfig: parsed,
    };
}

fn resolveExtendsList(allocator: std.mem.Allocator, ext_val: JsonValue, from_file: []const u8): ![][]u8 {
    let out: std.ArrayList([]u8) = .empty;
    errdefer {
        for (i of 0..out.items.len) unsafe { allocator.free(out.items[i]); }
        out.deinit(allocator);
    }
    if (ext_val.tag == .String && ext_val.str_val.len > 0) {
        try out.append(allocator, try resolveExtends(allocator, ext_val.str_val, from_file));
    } else if (ext_val.tag == .Array) {
        // TypeScript 5.0 treats ['a', 'b', 'c'] as c extends b extends a (reverse order)
        let idx: usize = ext_val.arr_val.len;
        while (idx > 0) {
            idx -= 1;
            const item = ext_val.arr_val[idx];
            if (item.tag == .String && item.str_val.len > 0) {
                try out.append(allocator, try resolveExtends(allocator, item.str_val, from_file));
            }
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn containsPath(paths: []const []const u8, target: []const u8): bool {
    for (i of 0..paths.len) {
        if (strEq(paths[i], target)) return true;
    }
    return false;
}

pub fn parseExtends(allocator: std.mem.Allocator, result: *TSConfckParseResult): !void {
    if (!hasJsonField(result.tsconfig, "extends")) return;
    const root_file = result.tsconfig_file orelse return;

    let extended: std.ArrayList(TSConfckExtendedEntry) = .empty;
    try extended.append(allocator, TSConfckExtendedEntry{
        tsconfig_file: root_file,
        tsconfig: try cloneJsonValue(allocator, result.tsconfig),
    });

    let extends_path = ManagedVec<[]const u8>.init(allocator);
    let pos: usize = 0;
    let branch_depth: usize = 0;

    while (pos < extended.items.len) {
        const cur = extended.items[pos];
        try extends_path.push(cur.tsconfig_file);
        if (ext_val := getJsonField(cur.tsconfig, "extends")) {
            branch_depth += 1;
            const resolved = try resolveExtendsList(allocator, ext_val, cur.tsconfig_file);
            defer { unsafe { allocator.free(resolved); } }

            for (ri of 0..resolved.len) {
                if (containsPath(extends_path.items, resolved[ri])) {
                    return TSConfckError.ExtendsCircular;
                }
            }

            // Insert newly parsed configs right after `pos`
            let inserted = ManagedVec<TSConfckExtendedEntry>.init(allocator);
            for (ri of 0..resolved.len) {
                const parsed_ext = try parseFileRaw(allocator, resolved[ri]);
                try inserted.push(parsed_ext);
            }
            let tail = ManagedVec<TSConfckExtendedEntry>.init(allocator);
            let ti: usize = pos + 1;
            while (ti < extended.items.len) {
                try tail.push(extended.items[ti]);
                ti += 1;
            }
            extended.items.len = pos + 1;
            try extended.appendSlice(allocator, inserted.items);
            try extended.appendSlice(allocator, tail.items);
        } else {
            if (branch_depth <= extends_path.items.len) {
                extends_path.items.len -= branch_depth;
            } else {
                extends_path.items.len = 0;
            }
            branch_depth = 0;
        }
        pos += 1;
    }

    result.extended = try extended.toOwnedSlice(allocator);
    let ei: usize = 1;
    while (ei < result.extended.len) {
        result.tsconfig = try extendTSConfig(
            allocator,
            root_file,
            result.tsconfig,
            result.extended[ei].tsconfig_file,
            result.extended[ei].tsconfig,
        );
        ei += 1;
    }
}

pub fn resolveReferencedTSConfigFiles(allocator: std.mem.Allocator, result: TSConfckParseResult, config_name: []const u8): ![][]u8 {
    let out: std.ArrayList([]u8) = .empty;
    errdefer {
        for (i of 0..out.items.len) unsafe { allocator.free(out.items[i]); }
        out.deinit(allocator);
    }
    const refs_opt = getJsonField(result.tsconfig, "references");
    if (refs_opt == null) return try out.toOwnedSlice(allocator);
    const refs = refs_opt.?;
    if (refs.tag != .Array) return try out.toOwnedSlice(allocator);
    const root_opt = result.tsconfig_file;
    if (root_opt == null) return try out.toOwnedSlice(allocator);
    const root_file = root_opt.?;
    const dir = std.fs.path.dirname(root_file) orelse ".";
    const cfg_name = if (config_name.len > 0) config_name else "tsconfig.json";

    for (i of 0..refs.arr_val.len) {
        const entry = refs.arr_val[i];
        if (entry.tag != .Object) continue;
        const pval = getJsonField(entry, "path") orelse continue;
        if (pval.tag != .String || pval.str_val.len == 0) continue;
        if (endsWith(pval.str_val, ".json")) {
            try out.append(allocator, try resolve2posix(allocator, dir, pval.str_val));
        } else {
            const joined = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ pval.str_val, cfg_name });
            defer { unsafe { allocator.free(joined); } }
            try out.append(allocator, try resolve2posix(allocator, dir, joined));
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn collectStringArray(allocator: std.mem.Allocator, val: JsonValue?): ![][]const u8 {
    let out: std.ArrayList([]const u8) = .empty;
    if (v := val) {
        if (v.tag == .Array) {
            for (i of 0..v.arr_val.len) {
                if (v.arr_val[i].tag == .String) {
                    try out.append(allocator, v.arr_val[i].str_val);
                }
            }
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn isIncluded(allocator: std.mem.Allocator, filename: []const u8, result: TSConfckParseResult): !bool {
    const cfg_file = result.tsconfig_file orelse return false;
    const dir = std.fs.path.dirname(cfg_file) orelse ".";
    const abs_file = try normalizeTsPath(allocator, filename);
    defer { unsafe { allocator.free(abs_file); } }

    const files_arr = try collectStringArray(allocator, getJsonField(result.tsconfig, "files"));
    defer { unsafe { allocator.free(files_arr); } }
    for (i of 0..files_arr.len) {
        const resolved = try resolve2posix(allocator, dir, files_arr[i]);
        defer { unsafe { allocator.free(resolved); } }
        if (strEq(resolved, abs_file)) return true;
    }

    let allow_js = false;
    if (co := getJsonField(result.tsconfig, "compilerOptions")) {
        if (aj := getJsonField(co, "allowJs")) {
            if (aj.tag == .Bool) allow_js = aj.bool_val;
        }
    }

    const inc_field = getJsonField(result.tsconfig, "include");
    const has_files = hasJsonField(result.tsconfig, "files");
    const default_all: [1][]const u8 = [GLOB_ALL_PATTERN];
    let inc_owned: ([][]const u8)? = null;
    defer if (io := inc_owned) unsafe { allocator.free(io); }
    let inc_patterns: []const []const u8 = [];
    if (inc_field != null) {
        const arr = try collectStringArray(allocator, inc_field);
        inc_owned = arr;
        inc_patterns = arr;
    } else if (!has_files) {
        inc_patterns = default_all[0..];
    }

    const included = try isGlobMatch(allocator, abs_file, dir, inc_patterns, allow_js);
    if (!included) return false;

    const exc_arr = try collectStringArray(allocator, getJsonField(result.tsconfig, "exclude"));
    defer { unsafe { allocator.free(exc_arr); } }
    if (exc_arr.len > 0) {
        const excluded = try isGlobMatch(allocator, abs_file, dir, exc_arr, allow_js);
        return !excluded;
    }
    return true;
}

pub fn resolveSolutionTSConfig(allocator: std.mem.Allocator, filename: []const u8, result: TSConfckParseResult): !TSConfckParseResult {
    if (result.referenced.len == 0) return result;
    let allow_js = false;
    if (co := getJsonField(result.tsconfig, "compilerOptions")) {
        if (aj := getJsonField(co, "allowJs")) {
            if (aj.tag == .Bool) allow_js = aj.bool_val;
        }
    }
    if (!hasTsExtension(filename, allow_js)) return result;
    if (try isIncluded(allocator, filename, result)) return result;

    for (i of 0..result.referenced.len) {
        if (try isIncluded(allocator, filename, result.referenced[i])) {
            return result.referenced[i];
        }
    }
    return result;
}

pub fn parseReferences(allocator: std.mem.Allocator, result: *TSConfckParseResult, options: TSConfckParseOptions): !void {
    if (!hasJsonField(result.tsconfig, "references")) return;
    const ref_files = try resolveReferencedTSConfigFiles(allocator, result.*, options.config_name);
    defer { unsafe { allocator.free(ref_files); } }

    let refs: std.ArrayList(TSConfckParseResult) = .empty;
    for (i of 0..ref_files.len) {
        const entry = try parseFileRaw(allocator, ref_files[i]);
        let ref_res = TSConfckParseResult{
            tsconfig_file: entry.tsconfig_file,
            tsconfig: entry.tsconfig,
            solution_file: result.tsconfig_file,
        };
        try parseExtends(allocator, &ref_res);
        const ref_dir = std.fs.path.dirname(entry.tsconfig_file) orelse ".";
        ref_res.tsconfig = try replaceConfigDirTokens(allocator, ref_res.tsconfig, ref_dir);
        try refs.append(allocator, ref_res);
    }
    result.referenced = try refs.toOwnedSlice(allocator);
}

// Parse the closest tsconfig.json for `filename` (which may be a .json config, source file, or directory).
pub fn parseTsConfig(allocator: std.mem.Allocator, filename: []const u8, options: TSConfckParseOptions): !TSConfckParseResult {
    const norm_input = try normalizeTsPath(allocator, filename);

    if (cache := options.cache) {
        if (cached := cache.getParseResult(norm_input)) {
            return TSConfckParseResult{
                tsconfig_file: cached.tsconfig_file,
                tsconfig: cached.tsconfig,
            };
        }
    }

    let tsconfig_file: ([]u8)? = null;
    if (endsWith(norm_input, ".json") && exists(norm_input)) {
        if (isDirectory(norm_input)) return TSConfckError.NotRegularFile;
        tsconfig_file = norm_input;
    } else {
        const found_res = try findTsConfig(allocator, norm_input, TSConfckFindOptions{
            root: options.root,
            config_name: options.config_name,
            ignore_node_modules: options.ignore_node_modules,
            cache: options.cache,
        });
        tsconfig_file = found_res.path;
    }

    const cfg_file = tsconfig_file orelse {
        return TSConfckParseResult{
            tsconfig_file: null,
            tsconfig: emptyObject(),
        };
    };

    const entry = try parseFileRaw(allocator, cfg_file);
    let result = TSConfckParseResult{
        tsconfig_file: entry.tsconfig_file,
        tsconfig: entry.tsconfig,
    };

    try parseExtends(allocator, &result);
    try parseReferences(allocator, &result, options);

    const cfg_dir = std.fs.path.dirname(cfg_file) orelse ".";
    result.tsconfig = try replaceConfigDirTokens(allocator, result.tsconfig, cfg_dir);

    if (cache := options.cache) {
        try cache.setParseResult(allocator, cfg_file, CachedParseEntry{
            tsconfig_file: result.tsconfig_file,
            tsconfig: result.tsconfig,
            extended_files: [],
            referenced_files: [],
            is_root_file: true,
        });
    }

    if (options.resolve_solution) {
        return try resolveSolutionTSConfig(allocator, norm_input, result);
    }
    return result;
}

pub fn parse(allocator: std.mem.Allocator, filename: []const u8, options: TSConfckParseOptions): !TSConfckParseResult {
    return try parseTsConfig(allocator, filename, options);
}

pub fn parseNative(allocator: std.mem.Allocator, filename: []const u8, options: TSConfckParseOptions): !TSConfckParseResult {
    return try parseTsConfig(allocator, filename, options);
}
