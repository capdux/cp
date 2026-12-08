// packages/metro/src/assets.cp — Asset path parsing, platform resolution, scale selection, and AssetData
// Ports:
//   - src/node-haste/lib/AssetPaths.js
//   - src/node-haste/lib/parsePlatformFilePath.js
//   - src/Assets.js
const std = @import("std");
import { strEq } from "cap:ascii";
import { md5 } from "cap:crypto";
import { MetroError, MetroAssetData } from "./types.cp";
import { imageSize } from "./lib/imageSize.cp";
import { cleanPosixPath, relativePosixPath, stripTrailingSlash } from "./lib/utils.cp";

// ---------------------------------------------------------------------------
// parsePlatformFilePath.js
// ---------------------------------------------------------------------------

pub struct ParsedPlatformPath {
    pub dir_path: []const u8 = "",
    pub base_name: []const u8 = "",
    pub platform: ([]const u8)? = null,
    pub extension: ([]const u8)? = null,
}

/// Parse `/path/to/foo.ios.png` into dir_path, base_name (`foo`), platform (`ios`), extension (`png`).
pub fn parsePlatformFilePath(
    file_path: []const u8,
    platforms: []const []const u8,
): ParsedPlatformPath {
    let dir_path: []const u8 = "";
    let file_name = file_path;
    if (slash := std.mem.lastIndexOfScalar(u8, file_path, '/')) {
        dir_path = file_path[0..slash];
        file_name = file_path[slash + 1 ..];
    }

    const last_dot = std.mem.lastIndexOfScalar(u8, file_name, '.');
    if (last_dot == null || last_dot.? == 0) {
        return ParsedPlatformPath{
            dir_path: dir_path,
            base_name: file_name,
            platform: null,
            extension: null,
        };
    }

    const ext = file_name[last_dot.? + 1 ..];
    const stem = file_name[0..last_dot.?];

    if (plat_dot := std.mem.lastIndexOfScalar(u8, stem, '.')) {
        const candidate_plat = stem[plat_dot + 1 ..];
        for (p of platforms) {
            if (strEq(p, candidate_plat)) {
                return ParsedPlatformPath{
                    dir_path: dir_path,
                    base_name: stem[0..plat_dot],
                    platform: p,
                    extension: ext,
                };
            }
        }
    }

    return ParsedPlatformPath{
        dir_path: dir_path,
        base_name: stem,
        platform: null,
        extension: ext,
    };
}

// ---------------------------------------------------------------------------
// AssetPaths.js — Parses `@2x` / `@3.5x` resolution suffix and platform suffix
// ---------------------------------------------------------------------------

pub struct AssetPathData {
    pub asset_name: []const u8 = "",
    pub name: []const u8 = "",
    pub platform: ([]const u8)? = null,
    pub resolution: f64 = 1.0,
    pub asset_type: []const u8 = "",
}

pub fn parseAssetResolutionSuffix(base_name: []const u8): struct { name: []const u8, resolution: f64 } {
    if (at_idx := std.mem.lastIndexOfScalar(u8, base_name, '@')) {
        const suffix = base_name[at_idx + 1 ..];
        if (suffix.len >= 2 && suffix[suffix.len - 1] == 'x') {
            const num_str = suffix[0 .. suffix.len - 1];
            const parsed = std.fmt.parseFloat(f64, num_str) catch null;
            if (res := parsed) {
                if (res > 0.0) {
                    return .{ .name = base_name[0..at_idx], .resolution = res };
                }
            }
        }
    }
    return .{ .name = base_name, .resolution = 1.0 };
}

pub fn tryParseAssetPath(
    allocator: std.mem.Allocator,
    file_path: []const u8,
    platforms: []const []const u8,
): !AssetPathData? {
    const parsed = parsePlatformFilePath(file_path, platforms);
    const ext = parsed.extension orelse return null;
    const res_info = parseAssetResolutionSuffix(parsed.base_name);

    const asset_name = if (parsed.dir_path.len > 0)
        try std.fmt.allocPrint(allocator, "{s}/{s}.{s}", .{ parsed.dir_path, res_info.name, ext })
    else
        try std.fmt.allocPrint(allocator, "{s}.{s}", .{ res_info.name, ext });

    return AssetPathData{
        asset_name: asset_name,
        name: res_info.name,
        platform: parsed.platform,
        resolution: res_info.resolution,
        asset_type: ext,
    };
}

pub fn parseAssetPath(
    allocator: std.mem.Allocator,
    file_path: []const u8,
    platforms: []const []const u8,
): !AssetPathData {
    if (res := try tryParseAssetPath(allocator, file_path, platforms)) {
        return res;
    }
    return MetroError.AssetNotFound;
}

// ---------------------------------------------------------------------------
// Assets.js — Scale resolution, URL public path, hash, and AssetData assembly
// ---------------------------------------------------------------------------

pub struct AssetVariant {
    pub file_path: []const u8 = "",
    pub resolution: f64 = 1.0,
    pub platform: ([]const u8)? = null,
    pub content: []const u8 = "",
}

pub fn isImageExtension(ext: []const u8): bool {
    const image_exts: [15][]const u8 = .{
        "png", "jpg", "jpeg", "gif", "webp", "bmp", "ico", "cur", "tiff", "tif", "psd", "svg", "avif", "heif", "heic",
    };
    for (ie of image_exts) {
        if (std.ascii.eqlIgnoreCase(ie, ext)) {
            return true;
        }
    }
    return false;
}

/// Build the HTTP server location for an asset (matching Metro's `getAssetData`).
pub fn buildAssetHttpServerLocation(
    allocator: std.mem.Allocator,
    public_path: []const u8,
    project_root: []const u8,
    asset_dir: []const u8,
): ![]u8 {
    const rel = try relativePosixPath(allocator, project_root, asset_dir);
    defer allocator.free(rel);

    const clean_pub = stripTrailingSlash(public_path);
    if (rel.len == 0) {
        return try allocator.dupe(u8, clean_pub);
    }

    // Replace leading `../` segments with `/..` normalized URL prefix matching Metro's `..` handling
    if (rel[0] == '/') {
        return try std.fmt.allocPrint(allocator, "{s}{s}", .{ clean_pub, rel });
    }
    return try std.fmt.allocPrint(allocator, "{s}/{s}", .{ clean_pub, rel });
}

/// Compute MD5 hex hash across all variant file contents in scale order.
pub fn hashAssetContents(allocator: std.mem.Allocator, contents: []const []const u8): ![]u8 {
    let combined = std.ArrayListUnmanaged(u8).empty;
    defer combined.deinit(allocator);
    for (c of contents) {
        try combined.appendSlice(allocator, c);
    }
    const digest_hex = md5(combined.items);
    return try allocator.dupe(u8, digest_hex);
}

/// Select the best scale variant for a requested resolution (prefer exact or smallest >= target, else largest).
pub fn pickBestAssetScale(variants: []const AssetVariant, requested_scale: f64): usize? {
    if (variants.len == 0) {
        return null;
    }
    let best_ge_idx: usize? = null;
    let best_ge_scale: f64 = 1e9;
    let max_idx: usize = 0;
    let max_scale: f64 = variants[0].resolution;

    let i: usize = 0;
    for (v of variants) {
        if (v.resolution >= requested_scale && v.resolution < best_ge_scale) {
            best_ge_scale = v.resolution;
            best_ge_idx = i;
        }
        if (v.resolution > max_scale) {
            max_scale = v.resolution;
            max_idx = i;
        }
        i += 1;
    }
    return best_ge_idx ?? max_idx;
}

/// Filter and sort variants for a target platform (platform-specific overrides generic for same scale).
pub fn resolveAssetVariantsForPlatform(
    allocator: std.mem.Allocator,
    all_variants: []const AssetVariant,
    platform: ([]const u8)?,
): !std.ArrayListUnmanaged(AssetVariant) {
    let selected = std.ArrayListUnmanaged(AssetVariant).empty;
    errdefer selected.deinit(allocator);

    for (v of all_variants) {
        const matches_platform = if (vp := v.platform)
            (if (tp := platform) strEq(vp, tp) else false)
        else
            true;
        if (!matches_platform) {
            continue;
        }

        // Check if same scale already selected; platform-specific beats generic
        let replaced = false;
        let idx: usize = 0;
        for (existing of selected.items) {
            if (@abs(existing.resolution - v.resolution) < 0.0001) {
                if (v.platform != null && existing.platform == null) {
                    selected.items[idx] = v;
                }
                replaced = true;
                break;
            }
            idx += 1;
        }
        if (!replaced) {
            try selected.append(allocator, v);
        }
    }

    // Insertion sort by ascending resolution
    let i: usize = 1;
    while (i < selected.items.len) : (i += 1) {
        const key = selected.items[i];
        let j = i;
        while (j > 0 && selected.items[j - 1].resolution > key.resolution) : (j -= 1) {
            selected.items[j] = selected.items[j - 1];
        }
        selected.items[j] = key;
    }

    return selected;
}

/// Construct a complete MetroAssetData record from resolved asset variants (src/Assets.js).
pub fn getAssetData(
    allocator: std.mem.Allocator,
    asset_path: []const u8,
    project_root: []const u8,
    public_path: []const u8,
    platforms: []const []const u8,
    target_platform: ([]const u8)?,
    variants: []const AssetVariant,
): !MetroAssetData {
    const parsed = try parseAssetPath(allocator, asset_path, platforms);
    let resolved = try resolveAssetVariantsForPlatform(allocator, variants, target_platform);
    defer resolved.deinit(allocator);

    if (resolved.items.len == 0) {
        return MetroError.AssetNotFound;
    }

    let data = MetroAssetData.init();
    errdefer data.deinit(allocator);

    let dir_path: []const u8 = "";
    if (slash := std.mem.lastIndexOfScalar(u8, asset_path, '/')) {
        dir_path = asset_path[0..slash];
    }

    data.file_system_location = try cleanPosixPath(allocator, if (dir_path.len > 0) dir_path else project_root);
    data.http_server_location = try buildAssetHttpServerLocation(allocator, public_path, project_root, data.file_system_location);
    data.name = parsed.name;
    data.asset_type = parsed.asset_type;

    let content_slices = std.ArrayListUnmanaged([]const u8).empty;
    defer content_slices.deinit(allocator);

    for (v of resolved.items) {
        try data.scales.append(allocator, v.resolution);
        try data.files.append(allocator, v.file_path);
        try content_slices.append(allocator, v.content);
    }

    data.hash = try hashAssetContents(allocator, content_slices.items);

    // Extract logical dimensions from first variant if it is an image
    if (isImageExtension(parsed.asset_type) && resolved.items[0].content.len > 0) {
        if (dims := imageSize(resolved.items[0].content) catch null) {
            const scale = resolved.items[0].resolution;
            if (scale > 0.0) {
                data.width = @intFromFloat(@round(@as(f64, @floatFromInt(dims.width)) / scale));
                data.height = @intFromFloat(@round(@as(f64, @floatFromInt(dims.height)) / scale));
            } else {
                data.width = dims.width;
                data.height = dims.height;
            }
        }
    }

    return data;
}

/// Guess MIME type from asset extension for Metro Server `/assets/` responses.
pub fn getAssetMimeType(ext: []const u8): []const u8 {
    if (std.ascii.eqlIgnoreCase(ext, "png")) { return "image/png"; }
    if (std.ascii.eqlIgnoreCase(ext, "jpg") || std.ascii.eqlIgnoreCase(ext, "jpeg")) { return "image/jpeg"; }
    if (std.ascii.eqlIgnoreCase(ext, "gif")) { return "image/gif"; }
    if (std.ascii.eqlIgnoreCase(ext, "webp")) { return "image/webp"; }
    if (std.ascii.eqlIgnoreCase(ext, "svg")) { return "image/svg+xml"; }
    if (std.ascii.eqlIgnoreCase(ext, "bmp")) { return "image/bmp"; }
    if (std.ascii.eqlIgnoreCase(ext, "ico")) { return "image/x-icon"; }
    if (std.ascii.eqlIgnoreCase(ext, "ttf")) { return "font/ttf"; }
    if (std.ascii.eqlIgnoreCase(ext, "otf")) { return "font/otf"; }
    if (std.ascii.eqlIgnoreCase(ext, "woff")) { return "font/woff"; }
    if (std.ascii.eqlIgnoreCase(ext, "woff2")) { return "font/woff2"; }
    if (std.ascii.eqlIgnoreCase(ext, "mp4")) { return "video/mp4"; }
    if (std.ascii.eqlIgnoreCase(ext, "mp3")) { return "audio/mpeg"; }
    if (std.ascii.eqlIgnoreCase(ext, "wav")) { return "audio/wav"; }
    if (std.ascii.eqlIgnoreCase(ext, "json")) { return "application/json"; }
    return "application/octet-stream";
}
