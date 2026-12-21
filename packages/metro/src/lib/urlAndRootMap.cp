// packages/metro/src/lib/urlAndRootMap.cp — URL bundle option parsing, RootUrlMap, and ContextModule templates
// Ports:
//   - src/lib/parseBundleOptionsFromBundleRequestUrl.js
//   - src/lib/RootUrlMap.js
//   - src/lib/contextModule.js
//   - src/lib/contextModuleTemplates.js
const std = @import("std");
import { strEq } from "cap:ascii";
import { appendJsonString } from "../../../metro-source-map/src/index.cp";
import {
    MetroError,
    KeyValue,
    BundleType,
    BundleOptions,
    RequireContextMode,
    RequireContextParams,
    parseBundleType,
    requireContextModeToString,
} from "../types.cp";
import {
    percentDecode,
    percentEncode,
    cleanPosixPath,
    stripTrailingSlash,
    isWithinDirectory,
    parseCustomResolverOptions,
    parseCustomTransformOptions,
} from "./utils.cp";

// ---------------------------------------------------------------------------
// Query string parser & boolean option helper
// ---------------------------------------------------------------------------

pub struct ParsedUrl {
    pub pathname: []const u8 = "/",
    pub query: []const u8 = "",
    pub params: std.ArrayListUnmanaged(KeyValue) = std.ArrayListUnmanaged(KeyValue).empty,

    pub static fn init(): ParsedUrl {
        return ParsedUrl{
            pathname: "/",
            query: "",
            params: std.ArrayListUnmanaged(KeyValue).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.params.deinit(allocator);
    }

    pub fn getParam(name: []const u8): ([]const u8)? {
        for (kv of _.params.items) {
            if (strEq(kv.key, name)) {
                return kv.value;
            }
        }
        return null;
    }

    pub fn getBoolParam(name: []const u8, default_val: bool): bool {
        if (val := _.getParam(name)) {
            if (strEq(val, "true") || strEq(val, "1")) { return true; }
            if (strEq(val, "false") || strEq(val, "0")) { return false; }
        }
        return default_val;
    }
}

pub fn parseRequestUrl(allocator: std.mem.Allocator, raw_url: []const u8): !ParsedUrl {
    let result = ParsedUrl.init();
    errdefer result.deinit(allocator);

    // Strip protocol + host if full URL (e.g. http://localhost:8081/index.bundle?dev=true)
    let path_and_query = raw_url;
    if (scheme_idx := std.mem.indexOf(u8, raw_url, "://")) {
        const after_scheme = raw_url[scheme_idx + 3 ..];
        if (slash_idx := std.mem.indexOfScalar(u8, after_scheme, '/')) {
            path_and_query = after_scheme[slash_idx..];
        } else {
            path_and_query = "/";
        }
    }

    // Strip hash fragment
    if (hash_idx := std.mem.indexOfScalar(u8, path_and_query, '#')) {
        path_and_query = path_and_query[0..hash_idx];
    }

    if (q_idx := std.mem.indexOfScalar(u8, path_and_query, '?')) {
        result.pathname = path_and_query[0..q_idx];
        result.query = path_and_query[q_idx + 1 ..];
    } else {
        result.pathname = path_and_query;
        result.query = "";
    }

    if (result.query.len > 0) {
        let it = std.mem.splitScalar(u8, result.query, '&');
        while (pair := it.next()) {
            if (pair.len == 0) {
                continue;
            }
            if (eq_idx := std.mem.indexOfScalar(u8, pair, '=')) {
                const k = try percentDecode(allocator, pair[0..eq_idx]);
                const v = try percentDecode(allocator, pair[eq_idx + 1 ..]);
                try result.params.append(allocator, KeyValue{ key: k, value: v });
            } else {
                const k = try percentDecode(allocator, pair);
                try result.params.append(allocator, KeyValue{ key: k, value: "" });
            }
        }
    }

    return result;
}

/// Extract platform from bundle pathname like `/index.ios.bundle` when `?platform=` is absent.
pub fn extractPlatformFromPathname(pathname: []const u8, known_platforms: []const []const u8): ([]const u8)? {
    // Strip extension (.bundle / .map / .assets / .delta / .include)
    const dot_idx = std.mem.lastIndexOfScalar(u8, pathname, '.') ?? return null;
    const without_ext = pathname[0..dot_idx];
    const plat_dot = std.mem.lastIndexOfScalar(u8, without_ext, '.') ?? return null;
    const candidate = without_ext[plat_dot + 1 ..];
    for (p of known_platforms) {
        if (strEq(p, candidate)) {
            return p;
        }
    }
    return null;
}

/// Parse Metro bundle options from an HTTP request URL.
/// Port of `src/lib/parseBundleOptionsFromBundleRequestUrl.js`.
pub fn parseBundleOptionsFromBundleRequestUrl(
    allocator: std.mem.Allocator,
    raw_url: []const u8,
    known_platforms: []const []const u8,
): !BundleOptions {
    let parsed = try parseRequestUrl(allocator, raw_url);
    defer parsed.deinit(allocator);

    const decoded_pathname = try percentDecode(allocator, parsed.pathname);

    // Determine bundle type from pathname extension
    let bundle_type = BundleType.Bundle;
    let entry_pathname = decoded_pathname;
    if (dot_idx := std.mem.lastIndexOfScalar(u8, decoded_pathname, '.')) {
        const ext = decoded_pathname[dot_idx + 1 ..];
        if (bt := parseBundleType(ext)) {
            bundle_type = bt;
            entry_pathname = decoded_pathname[0..dot_idx];
        }
    }

    // Platform resolution: query param overrides pathname suffix
    let platform: ([]const u8)? = parsed.getParam("platform");
    if (platform == null) {
        platform = extractPlatformFromPathname(decoded_pathname, known_platforms);
    }

    // Strip leading slash from entry_file and append `.js` only if not already present (Metro leaves entry relative)
    const clean_entry = if (entry_pathname.len > 0 && entry_pathname[0] == '/')
        entry_pathname[1..]
    else
        entry_pathname;

    const dev = parsed.getBoolParam("dev", true);
    const minify = parsed.getBoolParam("minify", false);
    const exclude_source = parsed.getBoolParam("excludeSource", false);
    const inline_source_map = parsed.getBoolParam("inlineSourceMap", false);
    const modules_only = parsed.getBoolParam("modulesOnly", false);
    const run_module = parsed.getBoolParam("runModule", true);
    const shallow = parsed.getBoolParam("shallow", false);
    const lazy = parsed.getBoolParam("lazy", false);
    const hot = parsed.getBoolParam("hot", false);
    const include_async_paths = parsed.getBoolParam("includeAsyncPaths", false);

    const transform_profile = parsed.getParam("unstable_transformProfile") ?? "default";
    const source_paths = parsed.getParam("sourcePaths") ?? "absolute";

    // Build default sourceMapUrl by replacing `.bundle` with `.map`
    let source_map_url: ([]const u8)? = null;
    if (bundle_type == BundleType.Bundle && !inline_source_map) {
        if (parsed.query.len > 0) {
            source_map_url = try std.fmt.allocPrint(allocator, "{s}.map?{s}", .{ entry_pathname, parsed.query });
        } else {
            source_map_url = try std.fmt.allocPrint(allocator, "{s}.map", .{entry_pathname});
        }
    }

    const custom_resolver = try parseCustomResolverOptions(allocator, parsed.params.items);
    const custom_transform = try parseCustomTransformOptions(allocator, parsed.params.items);

    return BundleOptions{
        bundle_type: bundle_type,
        custom_resolver_options: custom_resolver,
        custom_transform_options: custom_transform,
        dev: dev,
        entry_file: clean_entry,
        exclude_source: exclude_source,
        hot: hot,
        inline_source_map: inline_source_map,
        lazy: lazy,
        minify: minify,
        modules_only: modules_only,
        platform: platform,
        run_module: run_module,
        shallow: shallow,
        source_map_url: source_map_url,
        source_url: try unsafe { allocator.dupe(u8, raw_url) },
        source_paths: source_paths,
        unstable_transform_profile: transform_profile,
        serializer_options_include_async_paths: include_async_paths,
    };
}

// ---------------------------------------------------------------------------
// RootUrlMap.js — Maps URL pathnames <-> filesystem roots (serverRoot + dynamicRoots)
// ---------------------------------------------------------------------------

pub const DYNAMIC_ROOT_PREFIX: []const u8 = "/__metro_root__/";

pub struct RootUrlMap {
    pub project_root: []const u8 = "/",
    pub server_root_dir: []const u8 = "/",
    pub extra_roots: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,

    pub static fn init(project_root: []const u8, server_root: ([]const u8)?): RootUrlMap {
        const clean_proj = stripTrailingSlash(project_root);
        const clean_srv = if (sr := server_root) stripTrailingSlash(sr) else clean_proj;
        return RootUrlMap{
            project_root: clean_proj,
            server_root_dir: clean_srv,
            extra_roots: std.ArrayListUnmanaged([]const u8).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.extra_roots.deinit(allocator);
    }

    pub fn addDynamicRoot(*_, allocator: std.mem.Allocator, root_dir: []const u8): !void {
        const clean = stripTrailingSlash(root_dir);
        for (r of _.extra_roots.items) {
            if (strEq(r, clean)) { return; }
        }
        try _.extra_roots.append(allocator, clean);
    }

    /// Map a filesystem absolute path to a URL pathname.
    pub fn urlPathnameOfFilePath(allocator: std.mem.Allocator, file_path: []const u8): ![]u8 {
        if (isWithinDirectory(_.server_root_dir, file_path)) {
            const rel = if (strEq(_.server_root_dir, "/"))
                file_path
            else
                file_path[_.server_root_dir.len..];
            if (rel.len == 0) {
                return try unsafe { allocator.dupe(u8, "/") };
            }
            if (rel[0] == '/') {
                return try percentEncode(allocator, rel);
            }
            const prefixed = try std.fmt.allocPrint(allocator, "/{s}", .{rel});
            defer { unsafe { allocator.free(prefixed); } }
            return try percentEncode(allocator, prefixed);
        }

        let idx: usize = 0;
        for (root of _.extra_roots.items) {
            if (isWithinDirectory(root, file_path)) {
                const rel = file_path[root.len..];
                const raw = try std.fmt.allocPrint(allocator, "{s}{d}{s}", .{ DYNAMIC_ROOT_PREFIX, idx, rel });
                defer { unsafe { allocator.free(raw); } }
                return try percentEncode(allocator, raw);
            }
            idx += 1;
        }

        return try percentEncode(allocator, file_path);
    }

    /// Map a URL-decoded pathname back to an absolute filesystem path, if valid.
    pub fn filePathOfUrlDecodedPathname(allocator: std.mem.Allocator, decoded_pathname: []const u8): !([]u8)? {
        if (std.mem.startsWith(u8, decoded_pathname, DYNAMIC_ROOT_PREFIX)) {
            const rest = decoded_pathname[DYNAMIC_ROOT_PREFIX.len..];
            const slash = std.mem.indexOfScalar(u8, rest, '/') ?? return null;
            const idx_str = rest[0..slash];
            const idx = std.fmt.parseInt(usize, idx_str, 10) catch return null;
            if (idx >= _.extra_roots.items.len) {
                return null;
            }
            const rel = rest[slash..];
            const joined = try std.fmt.allocPrint(allocator, "{s}{s}", .{ _.extra_roots.items[idx], rel });
            defer { unsafe { allocator.free(joined); } }
            return try cleanPosixPath(allocator, joined);
        }

        const rel = if (decoded_pathname.len > 0 && decoded_pathname[0] == '/')
            decoded_pathname[1..]
        else
            decoded_pathname;

        const combined = if (strEq(_.server_root_dir, "/"))
            try std.fmt.allocPrint(allocator, "/{s}", .{rel})
        else
            try std.fmt.allocPrint(allocator, "{s}/{s}", .{ _.server_root_dir, rel });
        defer { unsafe { allocator.free(combined); } }
        return try cleanPosixPath(allocator, combined);
    }
}

// ---------------------------------------------------------------------------
// contextModule.js & contextModuleTemplates.js
// Generates deterministic virtual module keys and JS code for `require.context(...)`
// ---------------------------------------------------------------------------

pub fn deriveAbsolutePathFromContext(
    allocator: std.mem.Allocator,
    from_dir: []const u8,
    context: RequireContextParams,
): ![]u8 {
    const rec_str: []const u8 = if (context.recursive) "true" else "false";
    const mode_str = requireContextModeToString(context.mode);
    return try std.fmt.allocPrint(
        allocator,
        "{s}?ctx={s}&recursive={s}&filter={s}",
        .{ from_dir, mode_str, rec_str, context.filter_pattern },
    );
}

pub fn fileMatchesContextFilter(rel_path: []const u8, filter_pattern: []const u8): bool {
    if (filter_pattern.len == 0 || strEq(filter_pattern, ".*") || strEq(filter_pattern, "^\\./.*$")) {
        return true;
    }
    // Support common regex suffix patterns like `\.js$`, `\.(js|ts)$`, `\.json$`, or substring match
    if (std.mem.endsWith(u8, filter_pattern, "$")) {
        const inner = filter_pattern[0 .. filter_pattern.len - 1];
        if (std.mem.startsWith(u8, inner, "\\.")) {
            const ext = inner[1..];
            return std.mem.endsWith(u8, rel_path, ext);
        }
        if (std.mem.startsWith(u8, inner, "\\.(") && std.mem.endsWith(u8, inner, ")")) {
            const alts = inner[3 .. inner.len - 1];
            let it = std.mem.splitScalar(u8, alts, '|');
            while (alt := it.next()) {
                if (rel_path.len > alt.len + 1 &&
                    rel_path[rel_path.len - alt.len - 1] == '.' &&
                    strEq(rel_path[rel_path.len - alt.len ..], alt))
                {
                    return true;
                }
            }
            return false;
        }
    }
    return std.mem.indexOf(u8, rel_path, filter_pattern) != null;
}

pub struct ContextModuleEntry {
    pub key: []const u8 = "",
    pub target_path: []const u8 = "",
}

/// Generate virtual JS source for a Metro require.context() module.
/// Port of `src/lib/contextModuleTemplates.js`.
pub fn getContextModuleTemplate(
    allocator: std.mem.Allocator,
    mode: RequireContextMode,
    dir_path: []const u8,
    entries: []const ContextModuleEntry,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "var map = {\n");
    let idx: usize = 0;
    for (entry of entries) {
        try out.appendSlice(allocator, "  ");
        try appendJsonString(allocator, &out, entry.key);
        try out.appendSlice(allocator, ": ");
        switch (mode) {
            RequireContextMode.Sync => {
                try out.appendSlice(allocator, "function() { return require(");
                try appendJsonString(allocator, &out, entry.target_path);
                try out.appendSlice(allocator, "); }");
            },
            RequireContextMode.Eager => {
                try out.appendSlice(allocator, "function() { return Promise.resolve().then(function() { return require(");
                try appendJsonString(allocator, &out, entry.target_path);
                try out.appendSlice(allocator, "); }); }");
            },
            RequireContextMode.Lazy, RequireContextMode.LazyOnce => {
                try out.appendSlice(allocator, "function() { return import(");
                try appendJsonString(allocator, &out, entry.target_path);
                try out.appendSlice(allocator, "); }");
            },
        }
        if (idx + 1 < entries.len) {
            try out.append(allocator, ',');
        }
        try out.append(allocator, '\n');
        idx += 1;
    }
    try out.appendSlice(allocator, "};\n");

    try out.appendSlice(allocator, "function metroContext(key) {\n");
    try out.appendSlice(allocator, "  if (!Object.prototype.hasOwnProperty.call(map, key)) {\n");
    try out.appendSlice(allocator, "    throw new Error(\"Cannot find module '\" + key + \"' in ");
    try out.appendSlice(allocator, dir_path);
    try out.appendSlice(allocator, "\");\n");
    try out.appendSlice(allocator, "  }\n");
    try out.appendSlice(allocator, "  return map[key]();\n");
    try out.appendSlice(allocator, "}\n");
    try out.appendSlice(allocator, "metroContext.keys = function() { return Object.keys(map); };\n");
    try out.appendSlice(allocator, "metroContext.resolve = function(key) { return key; };\n");
    try out.appendSlice(allocator, "metroContext.id = ");
    try appendJsonString(allocator, &out, dir_path);
    try out.appendSlice(allocator, ";\n");
    try out.appendSlice(allocator, "module.exports = metroContext;\n");

    return try out.toOwnedSlice(allocator);
}
