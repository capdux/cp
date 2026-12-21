// metro-config/src/loadConfig.cp — Metro config discovery, JSON loading, deep merging, CLI overrides, and validation
const std = @import("std");
import { strEq } from "cap:ascii";
import { exists, readFileSync } from "cap:fs";
import {
    ConfigError,
    TlsConfig,
    MetroConfig,
    MetroConfigOverrides,
    ResolverOverrides,
    SerializerOverrides,
    ServerOverrides,
    TransformerOverrides,
    WatcherOverrides,
    ArgvInput,
    ConfigResult,
    ConfigValidationResult,
} from "./types.cp";
import { getDefaultConfig } from "./defaults.cp";

pub const SEARCH_JS_EXTS: [4][]const u8 = .{ ".js", ".cjs", ".mjs", ".json" };
pub const SEARCH_TS_EXTS: [3][]const u8 = .{ ".ts", ".cts", ".mts" };
pub const SEARCH_PLACES: [15][]const u8 = .{
    "metro.config.js",
    "metro.config.cjs",
    "metro.config.mjs",
    "metro.config.json",
    "metro.config.ts",
    "metro.config.cts",
    "metro.config.mts",
    ".config/metro.js",
    ".config/metro.cjs",
    ".config/metro.mjs",
    ".config/metro.json",
    ".config/metro.ts",
    ".config/metro.cts",
    ".config/metro.mts",
    "package.json",
};
pub const PACKAGE_JSON_PROP_NAME: []const u8 = "metro";

pub fn isSupportedJsExt(ext: []const u8): bool {
    for (e of SEARCH_JS_EXTS) {
        if (strEq(e, ext)) { return true; }
    }
    return false;
}

pub fn isSupportedTsExt(ext: []const u8): bool {
    for (e of SEARCH_TS_EXTS) {
        if (strEq(e, ext)) { return true; }
    }
    return false;
}

pub fn isYamlExt(ext: []const u8): bool {
    return strEq(ext, ".yaml") || strEq(ext, ".yml");
}

pub fn pathExtname(file_path: []const u8): []const u8 {
    let base_start: usize = 0;
    let i: usize = 0;
    while (i < file_path.len) {
        if (file_path[i] == '/' || file_path[i] == '\\') {
            base_start = i + 1;
        }
        i += 1;
    }
    const base = file_path[base_start..];
    let dot_idx: usize? = null;
    i = 0;
    while (i < base.len) {
        if (base[i] == '.') { dot_idx = i; }
        i += 1;
    }
    if (d := dot_idx) {
        if (d > 0) {
            return base[d..];
        }
    }
    return "";
}

pub fn pathDirname(file_path: []const u8): []const u8 {
    if (file_path.len == 0) { return "."; }
    let end = file_path.len;
    while (end > 1 && (file_path[end - 1] == '/' || file_path[end - 1] == '\\')) {
        end -= 1;
    }
    let idx = end;
    while (idx > 0) {
        idx -= 1;
        if (file_path[idx] == '/' || file_path[idx] == '\\') {
            if (idx == 0) { return "/"; }
            return file_path[0..idx];
        }
    }
    return ".";
}

pub fn pathBasename(file_path: []const u8): []const u8 {
    let end = file_path.len;
    while (end > 1 && (file_path[end - 1] == '/' || file_path[end - 1] == '\\')) {
        end -= 1;
    }
    let idx = end;
    while (idx > 0) {
        idx -= 1;
        if (file_path[idx] == '/' || file_path[idx] == '\\') {
            return file_path[idx + 1 .. end];
        }
    }
    return file_path[0..end];
}

pub fn isExistingFile(file_path: []const u8): bool {
    return exists(file_path);
}

/// Concatenate two string slices while deduplicating entries and preserving order.
pub fn concatUnique(
    allocator: std.mem.Allocator,
    first: []const []const u8,
    second: []const []const u8,
): ![]const []const u8 {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(allocator);
    for (item of first) {
        let dup = false;
        for (seen of out.items) {
            if (strEq(seen, item)) { dup = true; break; }
        }
        if (!dup) { try out.append(allocator, item); }
    }
    for (item of second) {
        let dup = false;
        for (seen of out.items) {
            if (strEq(seen, item)) { dup = true; break; }
        }
        if (!dup) { try out.append(allocator, item); }
    }
    return try out.toOwnedSlice(allocator);
}

/// Merge a single `MetroConfigOverrides` onto `base`, returning the merged `MetroConfig`.
pub fn mergeConfigObjects(
    allocator: std.mem.Allocator,
    base: MetroConfig,
    overrides: MetroConfigOverrides,
): !MetroConfig {
    let out = base.clone();

    if (v := overrides.cache_version) { out.cache_version = v; }
    if (v := overrides.project_root) { out.project_root = v; }
    if (v := overrides.sticky_workers) { out.sticky_workers = v; }
    if (v := overrides.watch_folders) { out.watch_folders = v; }
    if (v := overrides.transformer_path) { out.transformer_path = v; }
    if (v := overrides.unstable_hedge_cache_reads_after_ms) { out.unstable_hedge_cache_reads_after_ms = v; }
    if (v := overrides.max_workers) { out.max_workers = v; }
    if (v := overrides.reset_cache) { out.reset_cache = v; }
    if (v := overrides.verbose) { out.verbose = v; }

    if (r := overrides.resolver) {
        if (v := r.asset_exts) { out.resolver.asset_exts = v; }
        if (v := r.asset_resolutions) { out.resolver.asset_resolutions = v; }
        if (v := r.platforms) { out.resolver.platforms = v; }
        if (v := r.source_exts) { out.resolver.source_exts = v; }
        if (v := r.block_list_pattern) { out.resolver.block_list_pattern = v; }
        if (v := r.dependency_extractor) { out.resolver.dependency_extractor = v; }
        if (v := r.disable_hierarchical_lookup) { out.resolver.disable_hierarchical_lookup = v; }
        if (v := r.empty_module_path) { out.resolver.empty_module_path = v; }
        if (v := r.enable_global_packages) { out.resolver.enable_global_packages = v; }
        if (v := r.haste_impl_module_path) { out.resolver.haste_impl_module_path = v; }
        if (v := r.node_modules_paths) { out.resolver.node_modules_paths = v; }
        if (v := r.resolver_main_fields) { out.resolver.resolver_main_fields = v; }
        if (v := r.unstable_enable_package_exports) { out.resolver.unstable_enable_package_exports = v; }
        if (v := r.use_watchman) { out.resolver.use_watchman = v; }
    }

    if (s := overrides.serializer) {
        if (v := s.polyfill_module_names) { out.serializer.polyfill_module_names = v; }
        if (v := s.unstable_inline_dependency_map) { out.serializer.unstable_inline_dependency_map = v; }
        if (v := s.unstable_lazily_define_modules) { out.serializer.unstable_lazily_define_modules = v; }
    }

    if (srv := overrides.server) {
        if (v := srv.forward_client_logs) { out.server.forward_client_logs = v; }
        if (v := srv.port) { out.server.port = v; }
        if (v := srv.unstable_server_root) { out.server.unstable_server_root = v; }
        if (v := srv.use_global_hotkey) { out.server.use_global_hotkey = v; }
        if (v := srv.verify_connections) { out.server.verify_connections = v; }
        if (mw := srv.unstable_middleware) {
            out.server.unstable_middleware = try concatUnique(allocator, base.server.unstable_middleware, mw);
        }
        if (pmw := srv.unstable_priority_middleware) {
            out.server.unstable_priority_middleware = try concatUnique(allocator, pmw, base.server.unstable_priority_middleware);
        }
        if (tls_ov := srv.tls) {
            if (!tls_ov.enabled) {
                out.server.tls = TlsConfig{ enabled: false };
            } else {
                out.server.tls.enabled = true;
                if (k := tls_ov.key) { out.server.tls.key = k; }
                if (c := tls_ov.cert) { out.server.tls.cert = c; }
                if (ca := tls_ov.ca) { out.server.tls.ca = ca; }
            }
        }
    }

    if (t := overrides.transformer) {
        if (v := t.babel_transformer_path) { out.transformer.babel_transformer_path = v; }
        if (v := t.minifier_path) { out.transformer.minifier_path = v; }
        if (v := t.global_prefix) { out.transformer.global_prefix = v; }
        if (v := t.hermes_parser) { out.transformer.hermes_parser = v; }
        if (v := t.optimization_size_limit) { out.transformer.optimization_size_limit = v; }
        if (v := t.public_path) { out.transformer.public_path = v; }
        if (v := t.allow_optional_dependencies) { out.transformer.allow_optional_dependencies = v; }
        if (v := t.unstable_compact_output) { out.transformer.unstable_compact_output = v; }
        if (v := t.unstable_worker_threads) { out.transformer.unstable_worker_threads = v; }
    }

    if (w := overrides.watcher) {
        if (v := w.additional_exts) { out.watcher.additional_exts = v; }
        if (v := w.health_check) { out.watcher.health_check = v; }
        if (v := w.unstable_lazy_sha1) { out.watcher.unstable_lazy_sha1 = v; }
        if (v := w.unstable_auto_save_cache) { out.watcher.unstable_auto_save_cache = v; }
        if (v := w.watchman) { out.watcher.watchman = v; }
    }

    return out;
}

/// Merge a sequence of override objects left-to-right onto `base`.
pub fn mergeConfig(
    allocator: std.mem.Allocator,
    base: MetroConfig,
    configs: []const MetroConfigOverrides,
): !MetroConfig {
    let current = base.clone();
    for (ov of configs) {
        current = try mergeConfigObjects(allocator, current, ov);
    }
    return current;
}

/// Apply CLI arguments onto a resolved MetroConfig.
pub fn overrideConfigWithArguments(
    allocator: std.mem.Allocator,
    config: MetroConfig,
    argv: ArgvInput,
): !MetroConfig {
    let ov = MetroConfigOverrides{};
    let res_ov = ResolverOverrides{};
    let has_res = false;
    let srv_ov = ServerOverrides{};
    let has_srv = false;
    let tr_ov = TransformerOverrides{};
    let has_tr = false;

    if (p := argv.port) { srv_ov.port = p; has_srv = true; }
    if (r := argv.project_root) { ov.project_root = r; }
    if (wf := argv.watch_folders) { ov.watch_folders = wf; }
    if (ae := argv.asset_exts) { res_ov.asset_exts = ae; has_res = true; }
    if (se := argv.source_exts) { res_ov.source_exts = se; has_res = true; }
    if (pl := argv.platforms) { res_ov.platforms = pl; has_res = true; }
    if (mw := argv.max_workers) { ov.max_workers = mw; }
    if (tr := argv.transformer) { tr_ov.babel_transformer_path = tr; has_tr = true; }
    if (rc := argv.reset_cache) { ov.reset_cache = rc; }
    if (vb := argv.verbose) { ov.verbose = vb; }

    if (has_res) { ov.resolver = res_ov; }
    if (has_srv) { ov.server = srv_ov; }
    if (has_tr) { ov.transformer = tr_ov; }

    return try mergeConfigObjects(allocator, config, ov);
}

/// Validate a resolved MetroConfig against Metro's structural invariants.
pub fn validateConfig(config: MetroConfig): ConfigValidationResult {
    if (config.server.port == 0) {
        return ConfigValidationResult{ valid: false, warning_count: 0, error_message: "server.port must be non-zero" };
    }
    if (config.max_workers == 0) {
        return ConfigValidationResult{ valid: false, warning_count: 0, error_message: "maxWorkers must be >= 1" };
    }
    if (config.project_root.len == 0) {
        return ConfigValidationResult{ valid: false, warning_count: 0, error_message: "projectRoot must not be empty" };
    }
    let warnings: usize = 0;
    if (config.cache_version.len == 0) { warnings += 1; }
    if (config.resolver.source_exts.len == 0) { warnings += 1; }
    return ConfigValidationResult{ valid: true, warning_count: warnings, error_message: null };
}

/// Parse JSON Metro config object (top-level or under `"metro"` in `package.json`).
pub fn parseConfigJson(allocator: std.mem.Allocator, content: []const u8, from_package_json: bool): !MetroConfigOverrides {
    const parsed = std.json.parseFromSlice(std.json.Value, allocator, content, .{}) catch {
        return ConfigError.InvalidJson;
    };
    defer parsed.deinit();
    if (parsed.value != .object) {
        return ConfigError.InvalidJson;
    }
    const root_obj = if (from_package_json) blk: {
        const metro_val = parsed.value.object.get(PACKAGE_JSON_PROP_NAME) orelse break :blk null;
        if (metro_val != .object) break :blk null;
        break :blk metro_val.object;
    } else parsed.value.object;

    let ov = MetroConfigOverrides{};
    if (root_obj == null) {
        return ov;
    }
    const obj = root_obj.?;
    if (v := obj.get("projectRoot")) {
        if (v == .string) { ov.project_root = try unsafe { allocator.dupe(u8, v.string) }; }
    }
    if (v := obj.get("cacheVersion")) {
        if (v == .string) { ov.cache_version = try unsafe { allocator.dupe(u8, v.string) }; }
    }
    if (v := obj.get("maxWorkers")) {
        if (v == .integer && v.integer > 0) { ov.max_workers = @intCast(v.integer); }
    }
    if (v := obj.get("resetCache")) {
        if (v == .bool) { ov.reset_cache = v.bool; }
    }
    if (v := obj.get("stickyWorkers")) {
        if (v == .bool) { ov.sticky_workers = v.bool; }
    }
    if (v := obj.get("transformerPath")) {
        if (v == .string) { ov.transformer_path = try unsafe { allocator.dupe(u8, v.string) }; }
    }
    if (srv_val := obj.get("server")) {
        if (srv_val == .object) {
            let s = ServerOverrides{};
            if (p := srv_val.object.get("port")) {
                if (p == .integer && p.integer > 0 && p.integer <= 65535) { s.port = @intCast(p.integer); }
            }
            if (f := srv_val.object.get("forwardClientLogs")) {
                if (f == .bool) { s.forward_client_logs = f.bool; }
            }
            ov.server = s;
        }
    }
    if (tr_val := obj.get("transformer")) {
        if (tr_val == .object) {
            let t = TransformerOverrides{};
            if (mp := tr_val.object.get("minifierPath")) {
                if (mp == .string) { t.minifier_path = try unsafe { allocator.dupe(u8, mp.string) }; }
            }
            if (gp := tr_val.object.get("globalPrefix")) {
                if (gp == .string) { t.global_prefix = try unsafe { allocator.dupe(u8, gp.string) }; }
            }
            if (hp := tr_val.object.get("hermesParser")) {
                if (hp == .bool) { t.hermes_parser = hp.bool; }
            }
            ov.transformer = t;
        }
    }
    return ov;
}

/// Load a Metro config file from disk (JSON or `package.json`), rejecting YAML and unknown extensions.
pub fn loadConfigFile(allocator: std.mem.Allocator, absolute_path: []const u8): !ConfigResult {
    const ext = pathExtname(absolute_path);
    if (isYamlExt(ext)) {
        return ConfigError.YamlNotSupported;
    }
    if (!isSupportedJsExt(ext) && !isSupportedTsExt(ext)) {
        return ConfigError.UnsupportedExtension;
    }
    if (!exists(absolute_path)) {
        return ConfigError.ConfigNotFound;
    }
    const content = readFileSync(absolute_path);
    const is_pkg_json = strEq(pathBasename(absolute_path), "package.json");
    let ov = MetroConfigOverrides{};
    if (strEq(ext, ".json")) {
        ov = try parseConfigJson(allocator, content, is_pkg_json);
    }
    return ConfigResult{
        is_empty: false,
        filepath: try unsafe { allocator.dupe(u8, absolute_path) },
        overrides: ov,
    };
}

/// Walk upward from `start_dir` to `stop_dir` searching `SEARCH_PLACES` for a Metro config file.
pub fn searchForConfigFile(
    allocator: std.mem.Allocator,
    start_dir: []const u8,
    stop_dir: []const u8,
): !([]u8)? {
    let current = start_dir;
    while (true) {
        for (candidate of SEARCH_PLACES) {
            const full = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ current, candidate });
            if (isExistingFile(full)) {
                if (strEq(candidate, "package.json")) {
                    const content = readFileSync(full);
                    if (std.mem.indexOf(u8, content, "\"metro\"") != null) {
                        return full;
                    }
                    unsafe { allocator.free(full); }
                } else {
                    return full;
                }
            } else {
                unsafe { allocator.free(full); }
            }
        }
        if (strEq(current, stop_dir) || strEq(current, "/") || strEq(current, ".")) {
            break;
        }
        const parent = pathDirname(current);
        if (strEq(parent, current)) { break; }
        current = parent;
    }
    return null;
}

/// Resolve a config file by explicit path or directory search, falling back to an empty stub.
pub fn resolveConfig(
    allocator: std.mem.Allocator,
    file_path: ([]const u8)?,
    cwd: ([]const u8)?,
): !ConfigResult {
    const base_dir = cwd ?? ".";
    if (fp := file_path) {
        return try loadConfigFile(allocator, fp);
    }
    if (found := try searchForConfigFile(allocator, base_dir, "/")) {
        defer { unsafe { allocator.free(found); } }
        return try loadConfigFile(allocator, found);
    }
    const stub = try std.fmt.allocPrint(allocator, "{s}/metro.config.stub.js", .{base_dir});
    return ConfigResult{
        is_empty: true,
        filepath: stub,
        overrides: MetroConfigOverrides{},
    };
}

/// Full Metro config loading pipeline: discover -> defaults -> merge overrides -> validate -> CLI overrides -> prepend projectRoot to watchFolders.
pub fn loadConfig(
    allocator: std.mem.Allocator,
    argv: ArgvInput,
    default_overrides: MetroConfigOverrides,
): !MetroConfig {
    const resolved = try resolveConfig(allocator, argv.config, argv.cwd);
    let root_path = pathDirname(resolved.filepath);
    if (strEq(pathBasename(root_path), ".config")) {
        root_path = pathDirname(root_path);
    }
    const defaults = getDefaultConfig(root_path);
    const with_defaults = try mergeConfigObjects(allocator, defaults, default_overrides);
    const loaded = try mergeConfigObjects(allocator, with_defaults, resolved.overrides);
    const validation = validateConfig(loaded);
    if (!validation.valid) {
        return ConfigError.InvalidConfig;
    }
    let with_args = try overrideConfigWithArguments(allocator, loaded, argv);
    const root_slice: [1][]const u8 = .{ with_args.project_root };
    with_args.watch_folders = try concatUnique(allocator, &root_slice, with_args.watch_folders);
    return with_args;
}
