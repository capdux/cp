// packages/metro/src/nodeHaste/resolverDetails.cp — Detailed ModuleResolution diagnostics,
// UnableToResolveError formatting, candidate search path reporting, and multi-scale asset discovery.
// Ports:
//   - src/node-haste/DependencyGraph/ModuleResolution.js (error classes & diagnostics)
//   - src/node-haste/DependencyGraph/createFileMap.js
//   - src/node-haste/DependencyGraph/createModuleResolver.js
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { strEq } from "cap:ascii";
import { MetroError } from "../types.cp";
import { DependencyGraph } from "../nodeHaste.cp";
import { AssetVariant, parseAssetPath, tryParseAssetPath } from "../assets.cp";
import { cleanPosixPath, stripTrailingSlash, relativePosixPath } from "../lib/utils.cp";

// ---------------------------------------------------------------------------
// ModuleResolution error diagnostics (UnableToResolveError / FailedToResolve*)
// ---------------------------------------------------------------------------

pub enum ResolutionFailureKind {
    RelativeFileNotFound = 0,
    PackageNotFound = 1,
    HasteModuleNotFound = 2,
    AssetNotFound = 3,
    InvalidPackageJson = 4,
    BlockedByExclusionList = 5,
}

pub struct ResolutionDiagnostic {
    pub kind: ResolutionFailureKind = ResolutionFailureKind.RelativeFileNotFound,
    pub origin_module_path: []const u8 = "",
    pub target_module_name: []const u8 = "",
    pub platform: ([]const u8)? = null,
    pub candidate_paths: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    pub hint: []const u8 = "",

    pub static fn init(
        kind: ResolutionFailureKind,
        origin: []const u8,
        target: []const u8,
        platform: ([]const u8)?,
    ): ResolutionDiagnostic {
        return ResolutionDiagnostic{
            kind: kind,
            origin_module_path: origin,
            target_module_name: target,
            platform: platform,
            candidate_paths: ManagedVec<[]u8>.init(std.heap.page_allocator),
            hint: "",
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (p of _.candidate_paths.items) {
            unsafe { allocator.free(p); }
        }
        _.candidate_paths.deinit();
    }

    pub fn addCandidate(*_, allocator: std.mem.Allocator, candidate: []const u8): !void {
        if (_.candidate_paths.capacity() == 0) { _.candidate_paths.alloc = allocator; }
        try _.candidate_paths.push(try unsafe { allocator.dupe(u8, candidate) });
    }

    /// Format a human- and AI-friendly UnableToResolveError message matching Metro's exact style.
    pub fn formatMessage(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);

        const header = try std.fmt.allocPrint(
            allocator,
            "Unable to resolve module {s} from {s}: ",
            .{ _.target_module_name, _.origin_module_path },
        );
        defer { unsafe { allocator.free(header); } }
        try out.appendSlice(header);

        switch (_.kind) {
            ResolutionFailureKind.RelativeFileNotFound => {
                try out.appendSlice("None of these files exist:\n");
            },
            ResolutionFailureKind.PackageNotFound => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "{s} could not be found within the project or in these directories:\n",
                    .{_.target_module_name},
                );
                defer { unsafe { allocator.free(msg); } }
                try out.appendSlice(msg);
            },
            ResolutionFailureKind.HasteModuleNotFound => {
                try out.appendSlice("Haste module does not exist in the Haste map.\n");
            },
            ResolutionFailureKind.AssetNotFound => {
                try out.appendSlice("Asset could not be resolved for any scale or platform.\n");
            },
            ResolutionFailureKind.InvalidPackageJson => {
                try out.appendSlice("Enclosing package.json is malformed.\n");
            },
            ResolutionFailureKind.BlockedByExclusionList => {
                try out.appendSlice("Module path is excluded by resolver.blockList.\n");
            },
        }

        for (cand of _.candidate_paths.items) {
            const line = try std.fmt.allocPrint(allocator, "  * {s}\n", .{cand});
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(line);
        }

        if (_.hint.len > 0) {
            try out.appendSlice("\nHint: ");
            try out.appendSlice(_.hint);
            try out.appendByte('\n');
        }

        return try out.toOwnedSlice();
    }
}

/// Diagnose why a specifier failed to resolve in `dep_graph` and collect all searched candidate paths.
pub fn diagnoseResolutionFailure(
    allocator: std.mem.Allocator,
    dep_graph: DependencyGraph,
    from_file: []const u8,
    to_specifier: []const u8,
    platform: ([]const u8)?,
): !ResolutionDiagnostic {
    const is_relative = std.mem.startsWith(u8, to_specifier, "./") ||
        std.mem.startsWith(u8, to_specifier, "../") ||
        std.mem.startsWith(u8, to_specifier, "/");

    const kind = if (is_relative)
        ResolutionFailureKind.RelativeFileNotFound
    else
        ResolutionFailureKind.PackageNotFound;

    let diag = ResolutionDiagnostic.init(kind, from_file, to_specifier, platform);
    errdefer diag.deinit(allocator);

    if (is_relative) {
        let from_dir: []const u8 = dep_graph.project_root;
        if (slash := std.mem.lastIndexOfScalar(u8, from_file, '/')) {
            from_dir = if (slash == 0) "/" else from_file[0..slash];
        }
        for (ext of dep_graph.source_exts.items) {
            const cand = try std.fmt.allocPrint(allocator, "{s}/{s}.{s}", .{ from_dir, to_specifier, ext });
            defer { unsafe { allocator.free(cand); } }
            const cleaned = try cleanPosixPath(allocator, cand);
            defer { unsafe { allocator.free(cleaned); } }
            try diag.addCandidate(allocator, cleaned);
        }
        diag.hint = "Check the relative path and file extension, or verify the file exists.";
    } else {
        let search_dir: []const u8 = dep_graph.project_root;
        if (slash := std.mem.lastIndexOfScalar(u8, from_file, '/')) {
            search_dir = if (slash == 0) "/" else from_file[0..slash];
        }
        while (true) {
            const nm = if (strEq(search_dir, "/"))
                try std.fmt.allocPrint(allocator, "/node_modules/{s}", .{to_specifier})
            else
                try std.fmt.allocPrint(allocator, "{s}/node_modules/{s}", .{ search_dir, to_specifier });
            defer { unsafe { allocator.free(nm); } }
            try diag.addCandidate(allocator, nm);

            if (strEq(search_dir, "/") || search_dir.len == 0) { break; }
            if (slash := std.mem.lastIndexOfScalar(u8, search_dir, '/')) {
                search_dir = if (slash == 0) "/" else search_dir[0..slash];
            } else {
                break;
            }
        }
        diag.hint = "If you are sure the module exists, try clearing the Metro cache or reinstalling node_modules.";
    }

    return diag;
}

// ---------------------------------------------------------------------------
// Multi-scale asset discovery across DependencyGraph (`resolveAssetFiles`)
// ---------------------------------------------------------------------------

/// Discover all scale/platform AssetVariants in `dep_graph` matching `asset_path` (e.g. `icon.png`, `icon@2x.png`, `icon@3x.ios.png`).
pub fn discoverAssetVariantsInGraph(
    allocator: std.mem.Allocator,
    dep_graph: DependencyGraph,
    asset_path: []const u8,
): !ManagedVec<AssetVariant> {
    let variants = ManagedVec<AssetVariant>.init(allocator);

    const target = try parseAssetPath(allocator, asset_path, dep_graph.platforms.items);

    let slot: usize = 0;
    while (slot < dep_graph.files.slotCount()) : (slot += 1) {
        if (!dep_graph.files.isOccupied(slot)) { continue; }
        const fp = dep_graph.files.keyAt(slot);
        const rec = dep_graph.files.valueAt(slot);
        if (cand := try tryParseAssetPath(allocator, fp, dep_graph.platforms.items)) {
            if (strEq(cand.asset_name, target.asset_name)) {
                try variants.push(AssetVariant{
                    file_path: fp,
                    resolution: cand.resolution,
                    platform: cand.platform,
                    content: rec.content,
                });
            }
        }
    }

    return variants;
}

// ---------------------------------------------------------------------------
// createFileMap.js & createModuleResolver.js — Configuration descriptors
// ---------------------------------------------------------------------------

pub struct FileMapConfigSummary {
    pub project_root: []const u8 = "/",
    pub watch_folders_count: usize = 0,
    pub extensions_count: usize = 0,
    pub platforms_count: usize = 0,
    pub enable_symlinks: bool = false,
    pub use_watchman: bool = false,
}

pub fn summarizeFileMapConfig(
    dep_graph: DependencyGraph,
    watch_folders: []const []const u8,
    enable_symlinks: bool,
    use_watchman: bool,
): FileMapConfigSummary {
    return FileMapConfigSummary{
        project_root: dep_graph.project_root,
        watch_folders_count: watch_folders.len,
        extensions_count: dep_graph.source_exts.items.len + dep_graph.asset_exts.items.len,
        platforms_count: dep_graph.platforms.items.len,
        enable_symlinks: enable_symlinks,
        use_watchman: use_watchman,
    };
}
