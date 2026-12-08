// metro-config/src/defaults.cp — Default Metro configuration values, module ID factory, exclusionList, and getMaxWorkers
const std = @import("std");
import { strEq } from "cap:ascii";
import {
    ResolverConfig,
    SerializerConfig,
    ServerConfig,
    SymbolicatorConfig,
    MinifierConfig,
    TransformerConfig,
    HealthCheckConfig,
    AutoSaveCacheConfig,
    WatchmanConfig,
    WatcherConfig,
    MetroConfig,
    PerfLogger,
} from "./types.cp";

pub const ASSET_EXTS: [28][]const u8 = .{
    "bmp", "gif", "jpg", "jpeg", "png", "psd", "svg", "webp", "xml",
    "m4v", "mov", "mp4", "mpeg", "mpg", "webm",
    "aac", "aiff", "caf", "m4a", "mp3", "wav",
    "html", "pdf", "yaml", "yml", "otf", "ttf", "zip",
};

pub const ASSET_RESOLUTIONS: [5][]const u8 = .{ "1", "1.5", "2", "3", "4" };
pub const SOURCE_EXTS: [5][]const u8 = .{ "js", "jsx", "json", "ts", "tsx" };
pub const ADDITIONAL_EXTS: [2][]const u8 = .{ "cjs", "mjs" };
pub const PLATFORMS: [4][]const u8 = .{ "ios", "android", "windows", "web" };
pub const RESOLVER_MAIN_FIELDS: [2][]const u8 = .{ "browser", "main" };
pub const WATCHMAN_DEFER_STATES: [1][]const u8 = .{ "hg.update" };

pub const MODULE_SYSTEM: []const u8 = "metro:runtime/polyfills/require";
pub const DEFAULT_METRO_MINIFIER_PATH: []const u8 = "metro-minify-terser";

/// Stateful module path -> sequential numeric ID factory (createModuleIdFactory).
pub struct ModuleIdFactory {
    map: std.StringHashMap(u32),
    next_id: u32,

    pub static fn init(allocator: std.mem.Allocator): ModuleIdFactory {
        return ModuleIdFactory{
            map: std.StringHashMap(u32).init(allocator),
            next_id: 0,
        };
    }

    pub fn deinit(*_) {
        _.map.deinit();
    }

    pub fn getId(*_, module_path: []const u8): !u32 {
        if (existing := _.map.get(module_path)) {
            return existing;
        }
        const id = _.next_id;
        _.next_id += 1;
        try _.map.put(module_path, id);
        return id;
    }

    pub fn count(): usize {
        return _.map.count();
    }
}

pub fn defaultCreateModuleIdFactory(allocator: std.mem.Allocator): ModuleIdFactory {
    return ModuleIdFactory.init(allocator);
}

/// Compute default worker count using Metro's exact core-scaling curve:
/// `Math.max(1, Math.ceil(cores * (0.5 + 0.5 * Math.exp(-cores * 0.07)) - 1))`
pub fn getMaxWorkers(workers: u32?, cores_override: u32?): u32 {
    const cores: u32 = cores_override ?? @as(u32, @intCast(std.Thread.getCpuCount() catch 4));
    const safe_cores: u32 = if (cores == 0) 1 else cores;
    if (w := workers) {
        const clamped = if (w > 0) w else 1;
        return if (clamped < safe_cores) clamped else safe_cores;
    }
    const c_f: f64 = @floatFromInt(safe_cores);
    const val = @ceil(c_f * (0.5 + 0.5 * @exp(-c_f * 0.07)) - 1.0);
    if (val < 1.0) {
        return 1;
    }
    return @intFromFloat(val);
}

/// Escape regex metacharacters and normalize '/' to platform path separator.
pub fn escapeRegExpPattern(allocator: std.mem.Allocator, pattern: []const u8, sep: u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (ch of pattern) {
        if (ch == '/') {
            try out.append(allocator, '\\');
            try out.append(allocator, sep);
        } else if (ch == '-' || ch == '[' || ch == ']' || ch == '{' || ch == '}' ||
                   ch == '(' || ch == ')' || ch == '*' || ch == '+' || ch == '?' ||
                   ch == '.' || ch == '\\' || ch == '^' || ch == '$' || ch == '|') {
            try out.append(allocator, '\\');
            try out.append(allocator, ch);
        } else {
            try out.append(allocator, ch);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Build a combined Metro blockList regex string from additional exclusions plus `/__tests__/.*`.
pub fn exclusionList(allocator: std.mem.Allocator, additional_exclusions: []const []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '(');
    for (pat of additional_exclusions) {
        const esc = try escapeRegExpPattern(allocator, pat, '/');
        defer allocator.free(esc);
        try out.appendSlice(allocator, esc);
        try out.append(allocator, '|');
    }
    try out.appendSlice(allocator, "\\/__tests__\\/.*");
    try out.appendSlice(allocator, ")$");
    return try out.toOwnedSlice(allocator);
}

/// Check if a file path matches default `__tests__` exclusion or any additional substring exclusion.
pub fn isExcludedPath(file_path: []const u8, additional_exclusions: []const []const u8): bool {
    if (std.mem.indexOf(u8, file_path, "/__tests__/") != null ||
        std.mem.indexOf(u8, file_path, "\\__tests__\\") != null) {
        return true;
    }
    for (pat of additional_exclusions) {
        if (pat.len > 0 && std.mem.indexOf(u8, file_path, pat) != null) {
            return true;
        }
    }
    return false;
}

/// Format Metro's default run-module statement: `${globalPrefix}__r(${moduleId});`.
pub fn getRunModuleStatement(allocator: std.mem.Allocator, module_id: u32, global_prefix: []const u8): ![]u8 {
    return try std.fmt.allocPrint(allocator, "{s}__r({d});", .{ global_prefix, module_id });
}

/// Check if a module path resides inside a `node_modules` directory.
pub fn isThirdPartyModule(module_path: []const u8): bool {
    if (std.mem.startsWith(u8, module_path, "node_modules/") ||
        std.mem.startsWith(u8, module_path, "node_modules\\")) {
        return true;
    }
    return std.mem.indexOf(u8, module_path, "/node_modules/") != null ||
           std.mem.indexOf(u8, module_path, "\\node_modules\\") != null;
}

pub fn noopPerfLoggerFactory(): PerfLogger {
    return PerfLogger{};
}

/// Construct the full Metro default configuration for `project_root`.
pub fn getDefaultValues(project_root: []const u8): MetroConfig {
    return MetroConfig{
        resolver: ResolverConfig{
            asset_exts: &ASSET_EXTS,
            asset_resolutions: &ASSET_RESOLUTIONS,
            platforms: &PLATFORMS,
            source_exts: &SOURCE_EXTS,
            block_list_pattern: "(\\/__tests__\\/.*)$",
            resolver_main_fields: &RESOLVER_MAIN_FIELDS,
        },
        serializer: SerializerConfig{},
        server: ServerConfig{
            port: 8081,
        },
        symbolicator: SymbolicatorConfig{},
        transformer: TransformerConfig{
            minifier_config: MinifierConfig{},
            minifier_path: DEFAULT_METRO_MINIFIER_PATH,
        },
        watcher: WatcherConfig{
            additional_exts: &ADDITIONAL_EXTS,
            health_check: HealthCheckConfig{},
            unstable_lazy_sha1: true,
            unstable_auto_save_cache: AutoSaveCacheConfig{},
            watchman: WatchmanConfig{
                defer_states: &WATCHMAN_DEFER_STATES,
            },
        },
        cache_version: "1.0",
        project_root: if (project_root.len > 0) project_root else ".",
        sticky_workers: true,
        watch_folders: &.{},
        transformer_path: "metro-transform-worker",
        unstable_hedge_cache_reads_after_ms: null,
        max_workers: getMaxWorkers(null, null),
        reset_cache: false,
        verbose: true,
    };
}

pub fn getDefaultConfig(root_path: []const u8): MetroConfig {
    return getDefaultValues(root_path);
}

/// Produce a canonical valid example config (used as validation schema reference).
pub fn validConfig(): MetroConfig {
    let cfg: MetroConfig = getDefaultValues("/path/to/project");
    cfg.unstable_hedge_cache_reads_after_ms = 0;
    cfg.resolver.haste_impl_module_path = "./path";
    cfg.server.unstable_server_root = "";
    return cfg;
}

pub fn hasAssetExt(ext: []const u8): bool {
    for (e of ASSET_EXTS) {
        if (strEq(e, ext)) { return true; }
    }
    return false;
}

pub fn hasSourceExt(ext: []const u8): bool {
    for (e of SOURCE_EXTS) {
        if (strEq(e, ext)) { return true; }
    }
    return false;
}
