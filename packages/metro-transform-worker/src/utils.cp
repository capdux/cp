// Utility helpers for metro-transform-worker: assetTransformer, getMinifier, countLines,
// reserved string checking, dynamic deps behavior, and JS/JSON/script wrapping.

const std = @import("std");
import { sha256 } from "cap:crypto";
import { minify, MinifierOptions, MinifierResult, TerserConfig } from "metro-minify-terser";
import { RawMappingTuple } from "metro-source-map";
import { appendQuotedString } from "metro-transform-plugins";

pub const RESERVED_STRING: []const u8 = "_$$_METRO_MODULE_ID";

pub err TransformWorkerError {
    ReservedStringFound,
    InvalidDynamicDepsBehavior,
    MinifierLoadFailed,
    InvalidRequireCall,
    InvalidJson,
    OutOfMemory,
}

pub enum DynamicDepsBehavior {
    Reject = 0,
    ThrowAtRuntime = 1,
}

pub struct LineCountInfo {
    pub line_count: usize = 1;
    pub last_line_column: usize = 0;
}

/// Count lines and column offset of the final line supporting LF, CRLF, CR, LS (U+2028), PS (U+2029).
pub fn countLines(code: []const u8): LineCountInfo {
    let line_count: usize = 1;
    let last_line_start: usize = 0;
    let i: usize = 0;
    while (i < code.len) {
        const b = code[i];
        if (b == '\r') {
            line_count += 1;
            if (i + 1 < code.len && code[i + 1] == '\n') {
                i += 2;
            } else {
                i += 1;
            }
            last_line_start = i;
        } else if (b == '\n') {
            line_count += 1;
            i += 1;
            last_line_start = i;
        } else if (b == 0xE2 && i + 2 < code.len && code[i + 1] == 0x80 && (code[i + 2] == 0xA8 || code[i + 2] == 0xA9)) {
            line_count += 1;
            i += 3;
            last_line_start = i;
        } else {
            i += 1;
        }
    }
    return LineCountInfo{
        line_count: line_count,
        last_line_column: code.len - last_line_start,
    };
}

pub struct TerminatedMapResult {
    pub line_count: usize = 1;
    pub map: []RawMappingTuple = &.{};
}

/// Append a terminating mapping `[lineCount, lastLineColumn]` if not already present.
pub fn countLinesAndTerminateMap(
    allocator: std.mem.Allocator,
    code: []const u8,
    mappings: []const RawMappingTuple,
): TerminatedMapResult! {
    const info = countLines(code);
    const term = RawMappingTuple{
        generated_line: @intCast(info.line_count),
        generated_column: @intCast(info.last_line_column),
    };
    let out = std.ArrayList(RawMappingTuple).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, mappings);
    let need_append = true;
    if (mappings.len > 0) {
        const last = mappings[mappings.len - 1];
        if (last.generated_line == term.generated_line && last.generated_column == term.generated_column) {
            need_append = false;
        }
    }
    if (need_append) {
        try out.append(allocator, term);
    }
    return TerminatedMapResult{
        line_count: info.line_count,
        map: try out.toOwnedSlice(allocator),
    };
}

/// Determine dynamic require behavior for a filename ("reject" or "throwAtRuntime" in node_modules).
pub fn getDynamicDepsBehavior(in_packages: []const u8, filename: []const u8): DynamicDepsBehavior! {
    if (std.mem.eql(u8, in_packages, "reject")) {
        return DynamicDepsBehavior.Reject;
    }
    if (std.mem.eql(u8, in_packages, "throwAtRuntime")) {
        const is_pkg = std.mem.indexOf(u8, filename, "/node_modules/") != null ||
            std.mem.indexOf(u8, filename, "\\node_modules\\") != null ||
            std.mem.startsWith(u8, filename, "node_modules/") ||
            std.mem.startsWith(u8, filename, "node_modules\\");
        return if (is_pkg) DynamicDepsBehavior.ThrowAtRuntime else DynamicDepsBehavior.Reject;
    }
    return TransformWorkerError.InvalidDynamicDepsBehavior;
}

/// Verify source code does not contain any reserved Metro internal strings.
pub fn checkReservedStrings(source_code: []const u8, custom_dep_map_name: ([]const u8)?): void! {
    if (std.mem.indexOf(u8, source_code, RESERVED_STRING) != null) {
        return TransformWorkerError.ReservedStringFound;
    }
    if (custom := custom_dep_map_name) {
        if (custom.len > 0 && std.mem.indexOf(u8, source_code, custom) != null) {
            return TransformWorkerError.ReservedStringFound;
        }
    }
}

pub enum MinifierKind {
    Terser = 0,
    Passthrough = 1,
}

/// Resolve a minifier implementation by path (metro-minify-terser or passthrough).
pub fn getMinifier(minifier_path: []const u8): MinifierKind! {
    if (minifier_path.len == 0 ||
        std.mem.indexOf(u8, minifier_path, "metro-minify-terser") != null ||
        std.mem.indexOf(u8, minifier_path, "terser") != null)
    {
        return MinifierKind.Terser;
    }
    if (std.mem.eql(u8, minifier_path, "passthrough") || std.mem.eql(u8, minifier_path, "noop")) {
        return MinifierKind.Passthrough;
    }
    return TransformWorkerError.MinifierLoadFailed;
}

pub fn runMinifier(
    allocator: std.mem.Allocator,
    minifier_path: []const u8,
    code: []const u8,
    filename: []const u8,
    config: TerserConfig,
): MinifierResult! {
    const kind = try getMinifier(minifier_path);
    switch (kind) {
        MinifierKind.Terser => {
            return minify(allocator, MinifierOptions{
                code: code,
                filename: filename,
                config: config,
            });
        },
        MinifierKind.Passthrough => {
            return MinifierResult{
                code: try unsafe { allocator.dupe(u8, code) },
            };
        },
    }
}

pub struct AssetData {
    pub name: []const u8 = "";
    pub type_ext: []const u8 = "";
    pub http_server_location: []const u8 = "/assets";
    pub hash: []const u8 = "";
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub scales: []const f64 = &.{};
}

/// Build asset metadata and generate `module.exports = require(<assetRegistryPath>).registerAsset({...});`.
pub fn generateAssetCode(
    allocator: std.mem.Allocator,
    filename: []const u8,
    src_bytes: []const u8,
    asset_registry_path: []const u8,
    public_path: []const u8,
    url_path: ([]const u8)?,
): ([]u8)! {
    const effective = url_path ?? filename;
    let base_start: usize = 0;
    if (idx := std.mem.lastIndexOfAny(u8, effective, "/\\")) {
        base_start = idx + 1;
    }
    const base = effective[base_start..];
    let name: []const u8 = base;
    let ext: []const u8 = "";
    if (di := std.mem.lastIndexOfScalar(u8, base, '.')) {
        name = base[0..di];
        ext = base[di + 1 ..];
    }
    const digest = sha256(src_bytes);
    const dir_prefix = if (base_start > 0) effective[0 .. base_start - 1] else "";
    const loc = if (dir_prefix.len > 0)
        try std.fmt.allocPrint(allocator, "{s}/{s}", .{ public_path, dir_prefix })
    else
        try unsafe { allocator.dupe(u8, public_path) };
    defer { unsafe { allocator.free(loc); } }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "module.exports = require(");
    try appendQuotedString(allocator, &out, asset_registry_path);
    try out.appendSlice(allocator, ").registerAsset({\"__packager_asset\":true,\"httpServerLocation\":");
    try appendQuotedString(allocator, &out, loc);
    try out.appendSlice(allocator, ",\"hash\":");
    try appendQuotedString(allocator, &out, digest[0..32]);
    try out.appendSlice(allocator, ",\"name\":");
    try appendQuotedString(allocator, &out, name);
    try out.appendSlice(allocator, ",\"scales\":[1],\"type\":");
    try appendQuotedString(allocator, &out, ext);
    try out.appendSlice(allocator, "});");
    return out.toOwnedSlice(allocator);
}

/// Wrap module code in Metro's `__d(function(global, _$$_REQUIRE, _$$_IMPORT_DEFAULT, _$$_IMPORT_ALL, module, exports, _dependencyMap) { ... });`.
pub fn wrapModule(
    allocator: std.mem.Allocator,
    code: []const u8,
    global_prefix: []const u8,
    import_default: []const u8,
    import_all: []const u8,
    dep_map_name: []const u8,
): ([]u8)! {
    return std.fmt.allocPrint(
        allocator,
        "{s}__d(function (global, _$$_REQUIRE, {s}, {s}, module, exports, {s}) {{\n{s}\n}});",
        .{ global_prefix, import_default, import_all, dep_map_name, code },
    );
}

/// Wrap JSON source into a Metro `__d(...)` module exporting the parsed JSON literal.
pub fn wrapJson(allocator: std.mem.Allocator, json_code: []const u8, global_prefix: []const u8): ([]u8)! {
    const trimmed = std.mem.trim(u8, json_code, " \t\r\n");
    return std.fmt.allocPrint(
        allocator,
        "{s}__d(function(global, require, _importDefault, _importAll, module, exports, _dependencyMap) {{\n  module.exports = {s};\n}});",
        .{ global_prefix, trimmed },
    );
}

/// Wrap script code in an IIFE `(function (global) { ... })(typeof globalThis !== 'undefined' ? globalThis : this);`.
pub fn wrapScript(allocator: std.mem.Allocator, code: []const u8): ([]u8)! {
    return std.fmt.allocPrint(
        allocator,
        "(function (global) {{\n{s}\n}})(typeof globalThis !== 'undefined' ? globalThis : typeof global !== 'undefined' ? global : typeof window !== 'undefined' ? window : this);",
        .{code},
    );
}
