// Metro Resolver bridge helpers over TreeFS and HastePlugin:
// - Platform-aware module candidate resolution (.ios.js, .native.js, .js, /index.js)
// - Scaled asset variant discovery (@1x, @2x, @3x, platform-specific assets)
// - Package.json `main` / `react-native` entry extraction over TreeFS.

const std = @import("std");
import { GENERIC_PLATFORM, NATIVE_PLATFORM } from "./constants.cp";
import { dirnamePosix, basenamePosix, cleanPosixPath, sortStrings } from "./pathUtils.cp";
import { TreeFS, LookupKind } from "./treeFs.cp";
import { HastePlugin } from "./hastePlugin.cp";

pub struct AssetVariant {
    pub path: []const u8 = "";
    pub scale: f64 = 1.0;
    pub platform: ([]const u8)? = null;
}

pub struct AssetResolutionResult {
    pub base_name: []const u8 = "";
    pub extension: []const u8 = "";
    pub variants: []AssetVariant = &.{};
}

/// Parse scale suffix from an asset stem (e.g. `icon@2x` -> stem=`icon`, scale=`2.0`, `icon@3.5x` -> `3.5`).
pub fn parseAssetScale(stem: []const u8): struct { base: []const u8, scale: f64 } {
    if (at_idx := std.mem.lastIndexOfScalar(u8, stem, '@')) {
        if (stem.len > at_idx + 2 && stem[stem.len - 1] == 'x') {
            const num_str = stem[at_idx + 1 .. stem.len - 1];
            if (sc := std.fmt.parseFloat(f64, num_str) catch null) {
                if (sc > 0.0) {
                    return .{ .base = stem[0..at_idx], .scale = sc };
                }
            }
        }
    }
    return .{ .base = stem, .scale = 1.0 };
}

/// Find all scaled and platform-specific asset variants in the same directory as `asset_path`
/// (e.g. `img/logo.png`, `img/logo@2x.png`, `img/logo@3x.ios.png`).
pub fn resolveAssetVariants(
    allocator: std.mem.Allocator,
    tfs: *const TreeFS,
    asset_path: []const u8,
    platform: ([]const u8)?,
): AssetResolutionResult! {
    const norm = try tfs.path_utils.relativeToNormal(allocator, asset_path);
    defer { unsafe { allocator.free(norm); } }
    const dir = dirnamePosix(norm);
    const base = basenamePosix(norm);
    const dot = std.mem.lastIndexOfScalar(u8, base, '.') orelse return AssetResolutionResult{ base_name: base };
    const ext = base[dot + 1 ..];
    const stem_raw = base[0..dot];
    const parsed_req = parseAssetScale(stem_raw);

    let variants = std.ArrayList(AssetVariant).empty;
    errdefer variants.deinit(allocator);

    let it = tfs.files.keyIterator();
    while (k := it.next()) {
        const p = k.*;
        if (!std.mem.eql(u8, dirnamePosix(p), dir)) continue;
        const fbase = basenamePosix(p);
        const fdot = std.mem.lastIndexOfScalar(u8, fbase, '.') orelse continue;
        if (!std.ascii.eqlIgnoreCase(fbase[fdot + 1 ..], ext)) continue;

        let fstem = fbase[0..fdot];
        let matched_plat: ([]const u8)? = null;

        // Check trailing `.platform` suffix before extension (e.g. `logo@2x.ios.png`)
        if (plat := platform) {
            if (pdot := std.mem.lastIndexOfScalar(u8, fstem, '.')) {
                const candidate_plat = fstem[pdot + 1 ..];
                if (std.mem.eql(u8, candidate_plat, plat)) {
                    matched_plat = plat;
                    fstem = fstem[0..pdot];
                } else if (std.mem.eql(u8, candidate_plat, NATIVE_PLATFORM)) {
                    matched_plat = NATIVE_PLATFORM;
                    fstem = fstem[0..pdot];
                }
            }
        }

        const parsed_cand = parseAssetScale(fstem);
        if (std.mem.eql(u8, parsed_cand.base, parsed_req.base)) {
            try variants.append(allocator, AssetVariant{
                path: p,
                scale: parsed_cand.scale,
                platform: matched_plat,
            });
        }
    }

    return AssetResolutionResult{
        base_name: parsed_req.base,
        extension: ext,
        variants: try variants.toOwnedSlice(allocator),
    };
}

pub struct ResolveModuleOptions {
    pub platform: ([]const u8)? = null,
    pub prefer_native_platform: bool = true,
    pub source_exts: []const []const u8 = &.{},
}

pub struct ResolvedModule {
    pub found: bool = false;
    pub normal_path: ([]u8)? = null;
    pub absolute_path: ([]u8)? = null;
    pub via_haste: bool = false;
}

/// Probe a candidate stem against platform-specific and generic extensions in TreeFS.
fn probeStemWithExtensions(
    allocator: std.mem.Allocator,
    tfs: *const TreeFS,
    stem_normal: []const u8,
    opts: ResolveModuleOptions,
): ([]u8)?! {
    // 1. Exact file match
    if (tfs.files.contains(stem_normal)) {
        return try unsafe { allocator.dupe(u8, stem_normal) };
    }

    const default_exts: [4][]const u8 = ["js", "ts", "tsx", "json"];
    const exts = if (opts.source_exts.len > 0) opts.source_exts else default_exts[0..];

    // 2. Platform-specific extension (e.g. `foo.ios.js`)
    if (plat := opts.platform) {
        for (ext of exts) {
            const cand = try std.fmt.allocPrint(allocator, "{s}.{s}.{s}", .{ stem_normal, plat, ext });
            if (tfs.files.contains(cand)) return cand;
            unsafe { allocator.free(cand); }
        }
    }

    // 3. `.native.<ext>` fallback
    if (opts.prefer_native_platform) {
        for (ext of exts) {
            const cand = try std.fmt.allocPrint(allocator, "{s}.{s}.{s}", .{ stem_normal, NATIVE_PLATFORM, ext });
            if (tfs.files.contains(cand)) return cand;
            unsafe { allocator.free(cand); }
        }
    }

    // 4. Generic `.<ext>`
    for (ext of exts) {
        const cand = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ stem_normal, ext });
        if (tfs.files.contains(cand)) return cand;
        unsafe { allocator.free(cand); }
    }

    // 5. Directory `/index` resolution
    const idx_stem = if (stem_normal.len == 0)
        try unsafe { allocator.dupe(u8, "index") }
    else
        try std.fmt.allocPrint(allocator, "{s}/index", .{stem_normal});
    defer { unsafe { allocator.free(idx_stem); } }

    if (plat := opts.platform) {
        for (ext of exts) {
            const cand = try std.fmt.allocPrint(allocator, "{s}.{s}.{s}", .{ idx_stem, plat, ext });
            if (tfs.files.contains(cand)) return cand;
            unsafe { allocator.free(cand); }
        }
    }
    if (opts.prefer_native_platform) {
        for (ext of exts) {
            const cand = try std.fmt.allocPrint(allocator, "{s}.{s}.{s}", .{ idx_stem, NATIVE_PLATFORM, ext });
            if (tfs.files.contains(cand)) return cand;
            unsafe { allocator.free(cand); }
        }
    }
    for (ext of exts) {
        const cand = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ idx_stem, ext });
        if (tfs.files.contains(cand)) return cand;
        unsafe { allocator.free(cand); }
    }
    return null;
}

/// Resolve a module specifier from `origin_file` using HastePlugin first (for bare names)
/// and TreeFS relative / node_modules lookup with platform extensions.
pub fn resolveModule(
    allocator: std.mem.Allocator,
    tfs: *const TreeFS,
    haste: *const HastePlugin,
    origin_file: []const u8,
    specifier: []const u8,
    opts: ResolveModuleOptions,
): ResolvedModule! {
    if (specifier.len == 0) return ResolvedModule{};

    // Relative specifier: `./...` or `../...`
    if (std.mem.startsWith(u8, specifier, "./") || std.mem.startsWith(u8, specifier, "../") || std.mem.eql(u8, specifier, ".")) {
        const origin_norm = try tfs.path_utils.relativeToNormal(allocator, origin_file);
        defer { unsafe { allocator.free(origin_norm); } }
        const dir = dirnamePosix(origin_norm);
        const joined = if (dir.len == 0)
            try unsafe { allocator.dupe(u8, specifier) }
        else
            try std.fmt.allocPrint(allocator, "{s}/{s}", .{ dir, specifier });
        defer { unsafe { allocator.free(joined); } }
        const cleaned = try cleanPosixPath(allocator, joined);
        defer { unsafe { allocator.free(cleaned); } }

        if (hit := try probeStemWithExtensions(allocator, tfs, cleaned, opts)) {
            return ResolvedModule{
                found: true,
                normal_path: hit,
                absolute_path: try tfs.path_utils.normalToAbsolute(allocator, hit),
                via_haste: false,
            };
        }
        return ResolvedModule{};
    }

    // Bare specifier: try Haste module map first
    if (haste_hit := try haste.getModule(specifier, opts.platform, opts.prefer_native_platform, null)) {
        const dup = try unsafe { allocator.dupe(u8, haste_hit) };
        return ResolvedModule{
            found: true,
            normal_path: dup,
            absolute_path: try tfs.path_utils.normalToAbsolute(allocator, dup),
            via_haste: true,
        };
    }

    // Fall back to hierarchical `node_modules/<specifier>` walk
    const origin_norm = try tfs.path_utils.relativeToNormal(allocator, origin_file);
    defer { unsafe { allocator.free(origin_norm); } }
    let cur_dir = try unsafe { allocator.dupe(u8, dirnamePosix(origin_norm)) };
    defer { unsafe { allocator.free(cur_dir); } }

    while (true) {
        const nm_stem = if (cur_dir.len == 0)
            try std.fmt.allocPrint(allocator, "node_modules/{s}", .{specifier})
        else
            try std.fmt.allocPrint(allocator, "{s}/node_modules/{s}", .{ cur_dir, specifier });
        defer { unsafe { allocator.free(nm_stem); } }

        if (hit := try probeStemWithExtensions(allocator, tfs, nm_stem, opts)) {
            return ResolvedModule{
                found: true,
                normal_path: hit,
                absolute_path: try tfs.path_utils.normalToAbsolute(allocator, hit),
                via_haste: false,
            };
        }

        if (cur_dir.len == 0 || std.mem.eql(u8, cur_dir, "/")) break;
        const parent = dirnamePosix(cur_dir);
        if (std.mem.eql(u8, parent, cur_dir)) break;
        const next_dir = try unsafe { allocator.dupe(u8, parent) };
        unsafe { allocator.free(cur_dir); }
        cur_dir = next_dir;
    }

    return ResolvedModule{};
}
