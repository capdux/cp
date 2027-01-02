// packages/metro/src/nodeHaste.cp — Metro node-haste DependencyGraph, ModuleResolution, and PackageCache
// Ports:
//   - src/node-haste/PackageCache.js
//   - src/node-haste/DependencyGraph/ModuleResolution.js
//   - src/node-haste/DependencyGraph/createFileMap.js
//   - src/node-haste/DependencyGraph/createModuleResolver.js
//   - src/node-haste/DependencyGraph.js
const std = @import("std");
import { ManagedVec, ManagedStringMap } from "cap:col";
import { strEq } from "cap:ascii";
import {
    TreeFS,
    HastePlugin,
    HastePluginOptions,
    FileMetaData,
    FileProcessor,
    computeContentSha1,
    extractHasteIdFromContent,
} from "../../metro-file-map/src/index.cp";
import { MetroConfig, SOURCE_EXTS, ASSET_EXTS } from "../../metro-config/src/index.cp";
import { MetroError, MetroResolverOptions, RequireContextParams } from "./types.cp";
import {
    cleanPosixPath,
    joinPosixPath,
    stripTrailingSlash,
    isWithinDirectory,
    resolveMetroScheme,
    resolveInlineModule,
} from "./lib/utils.cp";
import { fileMatchesContextFilter } from "./lib/urlAndRootMap.cp";

// ---------------------------------------------------------------------------
// PackageCache.js — Caches parsed package.json metadata (name, main, browser redirects)
// ---------------------------------------------------------------------------

pub struct PackageRedirect {
    pub from: []const u8 = "",
    pub to: ([]const u8)? = null, // null means mapped to `false` (empty module)
}

pub struct PackageRedirectResult {
    pub redirected: bool = false,
    pub replacement: ([]const u8)? = null,
}

pub struct PackageMetadata {
    pub package_json_path: []const u8 = "",
    pub root_dir: []const u8 = "",
    pub name: ([]const u8)? = null,
    pub main: []const u8 = "index.js",
    pub module_entry: ([]const u8)? = null,
    pub react_native_entry: ([]const u8)? = null,
    pub browser_entry: ([]const u8)? = null,
    pub redirects: ManagedVec<PackageRedirect> = ManagedVec<PackageRedirect>.init(std.heap.page_allocator),

    pub static fn init(pkg_json_path: []const u8): PackageMetadata {
        let dir: []const u8 = "/";
        if (slash := std.mem.lastIndexOfScalar(u8, pkg_json_path, '/')) {
            dir = if (slash == 0) "/" else pkg_json_path[0..slash];
        }
        return PackageMetadata{
            package_json_path: pkg_json_path,
            root_dir: dir,
            name: null,
            main: "index.js",
            module_entry: null,
            react_native_entry: null,
            browser_entry: null,
            redirects: ManagedVec<PackageRedirect>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.redirects.deinit();
    }

    pub fn getMain(main_fields: []const []const u8): []const u8 {
        for (field of main_fields) {
            if (strEq(field, "react-native")) {
                if (rn := _.react_native_entry) { return rn; }
            } else if (strEq(field, "browser")) {
                if (br := _.browser_entry) { return br; }
            } else if (strEq(field, "module")) {
                if (m := _.module_entry) { return m; }
            } else if (strEq(field, "main")) {
                return _.main;
            }
        }
        return _.main;
    }

    /// Look up browser/react-native field redirection for a relative/module path.
    pub fn redirectRequire(target: []const u8): PackageRedirectResult {
        for (r of _.redirects.items) {
            if (strEq(r.from, target)) {
                return PackageRedirectResult{ redirected: true, replacement: r.to };
            }
        }
        return PackageRedirectResult{ redirected: false, replacement: target };
    }
}

pub fn parsePackageJson(
    allocator: std.mem.Allocator,
    pkg_json_path: []const u8,
    content: []const u8,
): !PackageMetadata {
    let meta = PackageMetadata.init(try unsafe { allocator.dupe(u8, pkg_json_path) });
    meta.redirects.alloc = allocator;
    errdefer meta.deinit(allocator);

    let parsed = std.json.parseFromSlice(std.json.Value, allocator, content, .{}) catch {
        return MetroError.InvalidJson;
    };
    defer parsed.deinit();

    if (parsed.value != .object) {
        return meta;
    }
    const obj = parsed.value.object;

    if (v := obj.get("name")) {
        if (v == .string) { meta.name = try unsafe { allocator.dupe(u8, v.string) }; }
    }
    if (v := obj.get("main")) {
        if (v == .string && v.string.len > 0) { meta.main = try unsafe { allocator.dupe(u8, v.string) }; }
    }
    if (v := obj.get("module")) {
        if (v == .string && v.string.len > 0) { meta.module_entry = try unsafe { allocator.dupe(u8, v.string) }; }
    }
    if (v := obj.get("react-native")) {
        if (v == .string && v.string.len > 0) {
            meta.react_native_entry = try unsafe { allocator.dupe(u8, v.string) };
        } else if (v == .object) {
            let it = v.object.iterator();
            while (entry := it.next()) {
                const k = try unsafe { allocator.dupe(u8, entry.key_ptr.*) };
                if (entry.value_ptr.* == .string) {
                    try meta.redirects.push(PackageRedirect{
                        from: k,
                        to: try unsafe { allocator.dupe(u8, entry.value_ptr.*.string) },
                    });
                } else if (entry.value_ptr.* == .bool && !entry.value_ptr.*.bool) {
                    try meta.redirects.push(PackageRedirect{ from: k, to: null });
                }
            }
        }
    }
    if (v := obj.get("browser")) {
        if (v == .string && v.string.len > 0) {
            meta.browser_entry = try unsafe { allocator.dupe(u8, v.string) };
        } else if (v == .object) {
            let it = v.object.iterator();
            while (entry := it.next()) {
                const k = try unsafe { allocator.dupe(u8, entry.key_ptr.*) };
                if (entry.value_ptr.* == .string) {
                    try meta.redirects.push(PackageRedirect{
                        from: k,
                        to: try unsafe { allocator.dupe(u8, entry.value_ptr.*.string) },
                    });
                } else if (entry.value_ptr.* == .bool && !entry.value_ptr.*.bool) {
                    try meta.redirects.push(PackageRedirect{ from: k, to: null });
                }
            }
        }
    }

    return meta;
}

pub struct PackageCache {
    pub packages: ManagedStringMap<PackageMetadata> = ManagedStringMap<PackageMetadata>.init(std.heap.page_allocator),

    pub static fn init(): PackageCache {
        return PackageCache{
            packages: ManagedStringMap<PackageMetadata>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let slot: usize = 0;
        while (slot < _.packages.slotCount()) : (slot += 1) {
            if (_.packages.isOccupied(slot)) {
                _.packages.valuePtrAt(slot).deinit(allocator);
            }
        }
        _.packages.deinit();
    }

    pub fn registerPackageJson(*_, allocator: std.mem.Allocator, pkg_json_path: []const u8, content: []const u8): !*PackageMetadata {
        if (_.packages.capacity() == 0) { _.packages.alloc = allocator; }
        const meta = try parsePackageJson(allocator, pkg_json_path, content);
        if (existing := _.packages.getPtr(meta.package_json_path)) {
            existing.deinit(allocator);
            existing.* = meta;
            return existing;
        }
        try _.packages.put(meta.package_json_path, meta);
        return _.packages.getPtr(meta.package_json_path).?;
    }

    pub fn getPackage(pkg_json_path: []const u8): PackageMetadata? {
        return _.packages.get(pkg_json_path);
    }

    pub fn invalidate(*_, allocator: std.mem.Allocator, file_path: []const u8) {
        if (val := _.packages.fetchRemove(file_path)) {
            let v = val;
            v.deinit(allocator);
        }
    }

    /// Walk upward from `module_path` to find the nearest enclosing `package.json`.
    pub fn getPackageForModule(allocator: std.mem.Allocator, module_path: []const u8): !PackageMetadata? {
        let dir = module_path;
        while (true) {
            const slash = std.mem.lastIndexOfScalar(u8, dir, '/') ?? break;
            const parent = if (slash == 0) "/" else dir[0..slash];
            const candidate = if (strEq(parent, "/"))
                try unsafe { allocator.dupe(u8, "/package.json") }
            else
                try std.fmt.allocPrint(allocator, "{s}/package.json", .{parent});
            defer { unsafe { allocator.free(candidate); } }
            if (pkg := _.packages.get(candidate)) {
                return pkg;
            }
            if (slash == 0) { break; }
            dir = parent;
        }
        return null;
    }
}

// ---------------------------------------------------------------------------
// ModuleResolution.js — Resolves relative paths, Haste modules, node_modules,
// platform extensions (.ios.js, .native.js, .js), assets, and empty modules.
// ---------------------------------------------------------------------------

pub enum ResolutionKind {
    SourceFile = 0,
    AssetFiles = 1,
    EmptyModule = 2,
    VirtualModule = 3,
}

pub struct ResolutionResult {
    pub kind: ResolutionKind = ResolutionKind.SourceFile,
    pub file_path: []const u8 = "",
    pub virtual_code: ([]const u8)? = null,
}

pub struct UnableToResolveInfo {
    pub origin_module_path: []const u8 = "",
    pub target_module_name: []const u8 = "",
    pub message: []u8 = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.message.len > 0) {
            unsafe { allocator.free(_.message); }
            _.message = &.{};
        }
    }
}

/// Virtual or in-memory file entry registered in DependencyGraph.
pub struct VirtualFileRecord {
    pub path: []const u8 = "",
    pub content: []const u8 = "",
    pub sha1: []const u8 = "",
    pub haste_name: ([]const u8)? = null,
}

pub struct DependencyGraph {
    pub project_root: []const u8 = "/",
    pub source_exts: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub asset_exts: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub main_fields: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub platforms: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub node_modules_paths: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub files: ManagedStringMap<VirtualFileRecord> = ManagedStringMap<VirtualFileRecord>.init(std.heap.page_allocator),
    pub haste_map: ManagedStringMap<[]const u8> = ManagedStringMap<[]const u8>.init(std.heap.page_allocator),
    pub package_cache: PackageCache = PackageCache.init(),
    pub tree_fs: TreeFS = undefined,
    pub has_tree_fs: bool = false,
    pub file_change_count: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, project_root: []const u8): !DependencyGraph {
        let dg = DependencyGraph{
            project_root: stripTrailingSlash(project_root),
            source_exts: ManagedVec<[]const u8>.init(allocator),
            asset_exts: ManagedVec<[]const u8>.init(allocator),
            main_fields: ManagedVec<[]const u8>.init(allocator),
            platforms: ManagedVec<[]const u8>.init(allocator),
            node_modules_paths: ManagedVec<[]const u8>.init(allocator),
            files: ManagedStringMap<VirtualFileRecord>.init(allocator),
            haste_map: ManagedStringMap<[]const u8>.init(allocator),
            package_cache: PackageCache.init(),
            tree_fs: try TreeFS.init(allocator, stripTrailingSlash(project_root)),
            has_tree_fs: true,
            file_change_count: 0,
        };
        for (ext of SOURCE_EXTS) {
            try dg.source_exts.push(ext);
        }
        for (ext of ASSET_EXTS) {
            try dg.asset_exts.push(ext);
        }
        try dg.main_fields.push("react-native");
        try dg.main_fields.push("browser");
        try dg.main_fields.push("main");
        try dg.platforms.push("ios");
        try dg.platforms.push("android");
        try dg.platforms.push("native");
        try dg.platforms.push("web");
        return dg;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.source_exts.deinit();
        _.asset_exts.deinit();
        _.main_fields.deinit();
        _.platforms.deinit();
        _.node_modules_paths.deinit();
        _.files.deinit();
        _.haste_map.deinit();
        _.package_cache.deinit(allocator);
        if (_.has_tree_fs) {
            _.tree_fs.deinit();
            _.has_tree_fs = false;
        }
    }

    /// Add or update a file in the DependencyGraph (updates TreeFS, SHA1, Haste map, and PackageCache).
    pub fn addFile(*_, allocator: std.mem.Allocator, raw_path: []const u8, content: []const u8): !void {
        const abs_path = try cleanPosixPath(allocator, raw_path);
        const sha1_hex = try computeContentSha1(allocator, content);
        const haste_id = try extractHasteIdFromContent(allocator, abs_path, content);

        try _.files.put(abs_path, VirtualFileRecord{
            path: abs_path,
            content: try unsafe { allocator.dupe(u8, content) },
            sha1: sha1_hex,
            haste_name: haste_id,
        });

        if (hid := haste_id) {
            try _.haste_map.put(hid, abs_path);
        }

        if (std.mem.endsWith(u8, abs_path, "/package.json")) {
            * = _.package_cache.registerPackageJson(allocator, abs_path, content) catch null;
        }

        _.file_change_count += 1;
    }

    /// Remove a file from the DependencyGraph.
    pub fn removeFile(*_, allocator: std.mem.Allocator, raw_path: []const u8): !bool {
        const abs_path = try cleanPosixPath(allocator, raw_path);
        defer { unsafe { allocator.free(abs_path); } }

        if (rec := _.files.fetchRemove(abs_path)) {
            if (hid := rec.haste_name) {
                * = _.haste_map.remove(hid);
            }
            if (std.mem.endsWith(u8, abs_path, "/package.json")) {
                _.package_cache.invalidate(allocator, abs_path);
            }
            _.file_change_count += 1;
            return true;
        }
        return false;
    }

    pub fn hasFile(abs_path: []const u8): bool {
        return _.files.contains(abs_path);
    }

    pub fn getFileContent(abs_path: []const u8): ([]const u8)? {
        if (rec := _.files.get(abs_path)) {
            return rec.content;
        }
        return null;
    }

    pub fn getSha1(abs_path: []const u8): ([]const u8)? {
        if (rec := _.files.get(abs_path)) {
            return rec.sha1;
        }
        return null;
    }

    pub fn getAllFiles(allocator: std.mem.Allocator): !ManagedVec<[]const u8> {
        let out = ManagedVec<[]const u8>.init(allocator);
        let slot: usize = 0;
        while (slot < _.files.slotCount()) : (slot += 1) {
            if (_.files.isOccupied(slot)) {
                try out.push(_.files.keyAt(slot));
            }
        }
        return out;
    }

    pub fn isAssetFile(file_path: []const u8): bool {
        const dot = std.mem.lastIndexOfScalar(u8, file_path, '.') ?? return false;
        const ext = file_path[dot + 1 ..];
        for (ae of _.asset_exts.items) {
            if (std.ascii.eqlIgnoreCase(ae, ext)) {
                return true;
            }
        }
        return false;
    }

    /// Try resolving a base file path against platform-specific and generic source extensions.
    fn tryResolveFileWithExts(
        allocator: std.mem.Allocator,
        base_path: []const u8,
        platform: ([]const u8)?,
    ): !([]u8)? {
        // 1. Exact path match
        if (_.files.contains(base_path)) {
            return try unsafe { allocator.dupe(u8, base_path) };
        }

        // 2. Platform-specific extensions: `<base>.<platform>.<ext>`
        if (plat := platform) {
            for (ext of _.source_exts.items) {
                const cand = try std.fmt.allocPrint(allocator, "{s}.{s}.{s}", .{ base_path, plat, ext });
                if (_.files.contains(cand)) { return cand; }
                unsafe { allocator.free(cand); }
            }
            // Also try `.native.<ext>` for ios/android
            if (strEq(plat, "ios") || strEq(plat, "android")) {
                for (ext of _.source_exts.items) {
                    const cand = try std.fmt.allocPrint(allocator, "{s}.native.{s}", .{ base_path, ext });
                    if (_.files.contains(cand)) { return cand; }
                    unsafe { allocator.free(cand); }
                }
            }
        }

        // 3. Generic source extensions: `<base>.<ext>`
        for (ext of _.source_exts.items) {
            const cand = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ base_path, ext });
            if (_.files.contains(cand)) { return cand; }
            unsafe { allocator.free(cand); }
        }

        // 4. Asset resolution (e.g., `logo.png` -> `logo@2x.png` or `logo.ios.png`)
        if (dot := std.mem.lastIndexOfScalar(u8, base_path, '.')) {
            const stem = base_path[0..dot];
            const ext = base_path[dot + 1 ..];
            if (_.isAssetFile(base_path)) {
                if (plat := platform) {
                    const p_cand = try std.fmt.allocPrint(allocator, "{s}.{s}.{s}", .{ stem, plat, ext });
                    if (_.files.contains(p_cand)) { return p_cand; }
                    unsafe { allocator.free(p_cand); }
                }
                const scales: [4][]const u8 = .{ "@1x", "@1.5x", "@2x", "@3x" };
                for (sc of scales) {
                    const s_cand = try std.fmt.allocPrint(allocator, "{s}{s}.{s}", .{ stem, sc, ext });
                    if (_.files.contains(s_cand)) { return s_cand; }
                    unsafe { allocator.free(s_cand); }
                }
            }
        }

        return null;
    }

    /// Try resolving a directory (via package.json main field or `index.<ext>`).
    fn tryResolveDirectory(
        allocator: std.mem.Allocator,
        dir_path: []const u8,
        platform: ([]const u8)?,
    ): !([]u8)? {
        const clean_dir = stripTrailingSlash(dir_path);
        const pkg_json_path = try std.fmt.allocPrint(allocator, "{s}/package.json", .{clean_dir});
        defer { unsafe { allocator.free(pkg_json_path); } }

        if (pkg := _.package_cache.getPackage(pkg_json_path)) {
            const main_entry = pkg.getMain(_.main_fields.items);
            const main_abs = try joinPosixPath(allocator, clean_dir, main_entry);
            defer { unsafe { allocator.free(main_abs); } }
            if (hit := try _.tryResolveFileWithExts(allocator, main_abs, platform)) {
                return hit;
            }
            const main_idx = try std.fmt.allocPrint(allocator, "{s}/index", .{stripTrailingSlash(main_abs)});
            defer { unsafe { allocator.free(main_idx); } }
            if (hit := try _.tryResolveFileWithExts(allocator, main_idx, platform)) {
                return hit;
            }
        }

        const idx_base = try std.fmt.allocPrint(allocator, "{s}/index", .{clean_dir});
        defer { unsafe { allocator.free(idx_base); } }
        return try _.tryResolveFileWithExts(allocator, idx_base, platform);
    }

    /// Resolve a dependency specifier from `from_file` (port of `DependencyGraph.resolveDependency`).
    pub fn resolveDependency(
        allocator: std.mem.Allocator,
        from_file: []const u8,
        to_specifier: []const u8,
        platform: ([]const u8)?,
    ): !ResolutionResult {
        // 1. Check Metro built-in scheme & inline virtual modules
        const scheme_res = try resolveMetroScheme(allocator, to_specifier);
        if (scheme_res.matched) {
            return ResolutionResult{
                kind: ResolutionKind.VirtualModule,
                file_path: scheme_res.resolved_path,
                virtual_code: scheme_res.virtual_code,
            };
        }
        const inline_res = try resolveInlineModule(allocator, to_specifier);
        if (inline_res.matched) {
            return ResolutionResult{
                kind: ResolutionKind.VirtualModule,
                file_path: inline_res.resolved_path,
                virtual_code: inline_res.virtual_code,
            };
        }

        // 2. Check package.json browser/react-native redirects for the enclosing package
        let specifier = to_specifier;
        if (enclosing_pkg := try _.package_cache.getPackageForModule(allocator, from_file)) {
            const redir = enclosing_pkg.redirectRequire(specifier);
            if (redir.redirected) {
                if (repl := redir.replacement) {
                    specifier = repl;
                } else {
                    return ResolutionResult{
                        kind: ResolutionKind.EmptyModule,
                        file_path: "metro-runtime/src/modules/empty-module.js",
                        virtual_code: "module.exports = {};",
                    };
                }
            }
        }

        // 3. Relative or absolute path resolution
        if (std.mem.startsWith(u8, specifier, "./") ||
            std.mem.startsWith(u8, specifier, "../") ||
            strEq(specifier, ".") ||
            strEq(specifier, "..") ||
            std.mem.startsWith(u8, specifier, "/"))
        {
            let from_dir: []const u8 = _.project_root;
            if (slash := std.mem.lastIndexOfScalar(u8, from_file, '/')) {
                from_dir = if (slash == 0) "/" else from_file[0..slash];
            }
            const target_base = try joinPosixPath(allocator, from_dir, specifier);
            defer { unsafe { allocator.free(target_base); } }

            if (hit := try _.tryResolveFileWithExts(allocator, target_base, platform)) {
                return ResolutionResult{
                    kind: if (_.isAssetFile(hit)) ResolutionKind.AssetFiles else ResolutionKind.SourceFile,
                    file_path: hit,
                };
            }
            if (dir_hit := try _.tryResolveDirectory(allocator, target_base, platform)) {
                return ResolutionResult{
                    kind: ResolutionKind.SourceFile,
                    file_path: dir_hit,
                };
            }
            return MetroError.UnableToResolve;
        }

        // 4. Haste module resolution (`@providesModule`)
        if (haste_path := _.haste_map.get(specifier)) {
            return ResolutionResult{
                kind: ResolutionKind.SourceFile,
                file_path: haste_path,
            };
        }

        // 5. Hierarchical `node_modules` lookup walking up from `from_file`
        let search_dir: []const u8 = _.project_root;
        if (slash := std.mem.lastIndexOfScalar(u8, from_file, '/')) {
            search_dir = if (slash == 0) "/" else from_file[0..slash];
        }
        while (true) {
            const nm_base = if (strEq(search_dir, "/"))
                try std.fmt.allocPrint(allocator, "/node_modules/{s}", .{specifier})
            else
                try std.fmt.allocPrint(allocator, "{s}/node_modules/{s}", .{ search_dir, specifier });
            defer { unsafe { allocator.free(nm_base); } }

            if (hit := try _.tryResolveFileWithExts(allocator, nm_base, platform)) {
                return ResolutionResult{
                    kind: if (_.isAssetFile(hit)) ResolutionKind.AssetFiles else ResolutionKind.SourceFile,
                    file_path: hit,
                };
            }
            if (dir_hit := try _.tryResolveDirectory(allocator, nm_base, platform)) {
                return ResolutionResult{
                    kind: ResolutionKind.SourceFile,
                    file_path: dir_hit,
                };
            }

            if (strEq(search_dir, "/") || search_dir.len == 0) {
                break;
            }
            if (slash := std.mem.lastIndexOfScalar(u8, search_dir, '/')) {
                search_dir = if (slash == 0) "/" else search_dir[0..slash];
            } else {
                break;
            }
        }

        // 6. Extra `node_modules_paths`
        for (extra_nm of _.node_modules_paths.items) {
            const nm_base = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ stripTrailingSlash(extra_nm), specifier });
            defer { unsafe { allocator.free(nm_base); } }
            if (hit := try _.tryResolveFileWithExts(allocator, nm_base, platform)) {
                return ResolutionResult{ kind: ResolutionKind.SourceFile, file_path: hit };
            }
            if (dir_hit := try _.tryResolveDirectory(allocator, nm_base, platform)) {
                return ResolutionResult{ kind: ResolutionKind.SourceFile, file_path: dir_hit };
            }
        }

        // 7. Fallback: relative to project_root (for Metro bundle URLs like `/index.bundle` -> `index`)
        const root_target = try joinPosixPath(allocator, _.project_root, specifier);
        defer { unsafe { allocator.free(root_target); } }
        if (hit := try _.tryResolveFileWithExts(allocator, root_target, platform)) {
            return ResolutionResult{
                kind: if (_.isAssetFile(hit)) ResolutionKind.AssetFiles else ResolutionKind.SourceFile,
                file_path: hit,
            };
        }
        if (dir_hit := try _.tryResolveDirectory(allocator, root_target, platform)) {
            return ResolutionResult{ kind: ResolutionKind.SourceFile, file_path: dir_hit };
        }

        return MetroError.UnableToResolve;
    }

    /// Match files inside `dir_path` for `require.context(...)`.
    pub fn matchFilesWithContext(
        allocator: std.mem.Allocator,
        dir_path: []const u8,
        context: RequireContextParams,
    ): !ManagedVec<[]const u8> {
        let matched = ManagedVec<[]const u8>.init(allocator);

        const clean_dir = stripTrailingSlash(dir_path);
        let slot: usize = 0;
        while (slot < _.files.slotCount()) : (slot += 1) {
            if (!_.files.isOccupied(slot)) { continue; }
            const fp = _.files.keyAt(slot);
            if (!isWithinDirectory(clean_dir, fp) || strEq(fp, clean_dir)) {
                continue;
            }
            const rel = fp[clean_dir.len + 1 ..];
            if (!context.recursive && std.mem.indexOfScalar(u8, rel, '/') != null) {
                continue;
            }
            if (fileMatchesContextFilter(rel, context.filter_pattern)) {
                try matched.push(fp);
            }
        }

        // Deterministic lexicographic sort
        let i: usize = 1;
        while (i < matched.items.len) : (i += 1) {
            const key = matched.items[i];
            let j = i;
            while (j > 0 && std.mem.order(u8, matched.items[j - 1], key) == .gt) : (j -= 1) {
                matched.items[j] = matched.items[j - 1];
            }
            matched.items[j] = key;
        }

        return matched;
    }
}
