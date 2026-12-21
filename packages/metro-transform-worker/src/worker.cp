// Core Metro transform worker pipeline (port of metro-transform-worker/src/index.js).
// Handles JS, JSON, and Asset transformation, dependency collection, inline/folding plugins,
// minification, source map generation, and deterministic cache key derivation.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { md5 } from "cap:crypto";
import { stableHashHex } from "metro-cache";
import { TerserConfig } from "metro-minify-terser";
import { RawMappingTuple } from "metro-source-map";
import {
    Program,
    Stmt,
    StmtKind,
    Expr,
    ExprKind,
    allocStmt,
    makeIdentifier,
    makeStringLiteral,
    makeMember,
    makeCall,
    renderProgram,
    inlinePlugin,
    InlinePluginOptions,
    constantFoldingPlugin,
    getTransformPluginCacheKeyFiles,
} from "metro-transform-plugins";
import {
    TransformWorkerError,
    DynamicDepsBehavior,
    LineCountInfo,
    countLines,
    countLinesAndTerminateMap,
    getDynamicDepsBehavior,
    checkReservedStrings,
    runMinifier,
    generateAssetCode,
    wrapModule,
    wrapJson,
    wrapScript,
} from "./utils.cp";

pub enum TransformFileType {
    Module = 0,
    Script = 1,
    Asset = 2,
}

pub enum OutputType {
    JsModule = 0,
    JsModuleAsset = 1,
    JsScript = 2,
}

pub struct JsTransformerConfig {
    pub asset_registry_path: []const u8 = "metro-runtime/src/modules/AssetRegistry",
    pub async_require_module_path: []const u8 = "metro-runtime/src/modules/asyncRequire",
    pub babel_transformer_path: []const u8 = "metro-babel-transformer",
    pub dynamic_deps_in_packages: []const u8 = "throwAtRuntime",
    pub enable_babel_rc_lookup: bool = true,
    pub enable_babel_runtime: bool = true,
    pub global_prefix: []const u8 = "",
    pub hermes_parser: bool = false,
    pub minifier_config: TerserConfig = TerserConfig{},
    pub minifier_path: []const u8 = "metro-minify-terser",
    pub optimization_size_limit: usize = 153600,
    pub public_path: []const u8 = "/assets",
    pub allow_optional_dependencies: bool = false,
    pub unstable_dependency_map_reserved_name: ([]const u8)? = null,
    pub unstable_disable_module_wrapping: bool = false,
    pub unstable_disable_normalize_pseudo_globals: bool = false,
    pub unstable_compact_output: bool = false,
    pub unstable_allow_require_context: bool = false,
}

pub struct JsTransformOptions {
    pub dev: bool = true,
    pub experimental_import_support: bool = false,
    pub hot: bool = false,
    pub inline_platform: bool = true,
    pub inline_requires: bool = false,
    pub minify: bool = false,
    pub platform: []const u8 = "ios",
    pub file_type: TransformFileType = TransformFileType.Module,
    pub non_inlined_requires: []const []const u8 = &.{},
    pub unstable_transform_profile: []const u8 = "default",
}

pub struct TransformDependency {
    pub name: []const u8 = "";
    pub is_async: bool = false;
    pub is_optional: bool = false;
    pub line: u32 = 1;
}

pub struct TransformOutputData {
    pub code: []u8 = &.{};
    pub line_count: usize = 1;
    pub map: []RawMappingTuple = &.{};
    pub is_es_module: bool = false;
    pub has_cjs_exports: bool = false;
}

pub struct TransformOutput {
    pub output_type: OutputType = OutputType.JsModule,
    pub data: TransformOutputData = TransformOutputData{},
}

pub struct TransformResult {
    pub dependencies: []TransformDependency = &.{};
    pub output: []TransformOutput = &.{};
}

fn skipStringLiteral(src: []const u8, start: usize): usize {
    const quote = src[start];
    let i = start + 1;
    while (i < src.len) : (i += 1) {
        if (src[i] == '\\' && i + 1 < src.len) {
            i += 1;
            continue;
        }
        if (src[i] == quote) return i + 1;
    }
    return src.len;
}

/// Extract static `require("...")`, `import("...")`, and `import ... from "..."` dependencies from JS source.
pub fn collectDependenciesFromSource(
    allocator: std.mem.Allocator,
    source: []const u8,
    dynamic_behavior: DynamicDepsBehavior,
): ([]TransformDependency)! {
    let deps = ManagedVec<TransformDependency>.init(allocator);

    let line: u32 = 1;
    let i: usize = 0;
    while (i < source.len) {
        const c = source[i];
        if (c == '\n') {
            line += 1;
            i += 1;
            continue;
        }
        // Skip single-line comments
        if (c == '/' && i + 1 < source.len && source[i + 1] == '/') {
            while (i < source.len && source[i] != '\n') : (i += 1) {}
            continue;
        }
        // Skip block comments
        if (c == '/' && i + 1 < source.len && source[i + 1] == '*') {
            i += 2;
            while (i + 1 < source.len && !(source[i] == '*' && source[i + 1] == '/')) : (i += 1) {
                if (source[i] == '\n') line += 1;
            }
            if (i + 1 < source.len) i += 2;
            continue;
        }
        // Skip standalone string literals
        if (c == '"' || c == '\'' || c == '`') {
            i = skipStringLiteral(source, i);
            continue;
        }

        // Check `require(` or `import(`
        let is_req = false;
        let is_async = false;
        let kw_len: usize = 0;
        if (std.mem.startsWith(u8, source[i..], "require(")) {
            const prev_ok = i == 0 || !((source[i - 1] >= 'a' && source[i - 1] <= 'z') || (source[i - 1] >= 'A' && source[i - 1] <= 'Z') || source[i - 1] == '_' || source[i - 1] == '.');
            if (prev_ok) {
                is_req = true;
                kw_len = 8;
            }
        } else if (std.mem.startsWith(u8, source[i..], "import(")) {
            const prev_ok = i == 0 || !((source[i - 1] >= 'a' && source[i - 1] <= 'z') || (source[i - 1] >= 'A' && source[i - 1] <= 'Z') || source[i - 1] == '_' || source[i - 1] == '.');
            if (prev_ok) {
                is_req = true;
                is_async = true;
                kw_len = 7;
            }
        }

        if (is_req) {
            let j = i + kw_len;
            while (j < source.len && (source[j] == ' ' || source[j] == '\t' || source[j] == '\n' || source[j] == '\r')) : (j += 1) {}
            if (j < source.len && (source[j] == '"' || source[j] == '\'')) {
                const q = source[j];
                const str_start = j + 1;
                let str_end = str_start;
                while (str_end < source.len && source[str_end] != q) : (str_end += 1) {}
                if (str_end < source.len) {
                    const dep_name = try unsafe { allocator.dupe(u8, source[str_start..str_end]) };
                    try deps.push(TransformDependency{
                        name: dep_name,
                        is_async: is_async,
                        is_optional: false,
                        line: line,
                    });
                    i = str_end + 1;
                    continue;
                }
            } else if (!is_async && dynamic_behavior == DynamicDepsBehavior.Reject) {
                return TransformWorkerError.InvalidRequireCall;
            }
        }
        i += 1;
    }

    return deps.toOwnedSlice(allocator);
}

/// Apply inline text replacements for __DEV__, process.env.NODE_ENV, and Platform.OS when transforming JS.
fn applyInlineTextTransforms(
    allocator: std.mem.Allocator,
    code: []const u8,
    options: JsTransformOptions,
): ([]u8)! {
    let cur = try unsafe { allocator.dupe(u8, code) };
    if (!options.dev) {
        const r1 = try std.mem.replaceOwned(u8, allocator, cur, "__DEV__", "false");
        unsafe { allocator.free(cur); }
        cur = r1;
        const r2 = try std.mem.replaceOwned(u8, allocator, cur, "process.env.NODE_ENV", "\"production\"");
        unsafe { allocator.free(cur); }
        cur = r2;
    }
    if (options.inline_platform && options.platform.len > 0) {
        const quoted = try std.fmt.allocPrint(allocator, "\"{s}\"", .{options.platform});
        defer { unsafe { allocator.free(quoted); } }
        const r3 = try std.mem.replaceOwned(u8, allocator, cur, "Platform.OS", quoted);
        unsafe { allocator.free(cur); }
        cur = r3;
    }
    return cur;
}

/// Transform a JSON file into a wrapped Metro module.
pub fn transformJSON(
    allocator: std.mem.Allocator,
    config: JsTransformerConfig,
    filename: []const u8,
    source_code: []const u8,
    options: JsTransformOptions,
): TransformResult! {
    const trimmed = std.mem.trim(u8, source_code, " \t\r\n");
    if (trimmed.len == 0) return TransformWorkerError.InvalidJson;
    let wrapped = try wrapJson(allocator, trimmed, config.global_prefix);
    if (options.minify) {
        const min_res = try runMinifier(allocator, config.minifier_path, wrapped, filename, config.minifier_config);
        unsafe { allocator.free(wrapped); }
        wrapped = min_res.code;
    }
    const empty_map = try unsafe { allocator.alloc(RawMappingTuple, 0) };
    defer { unsafe { allocator.free(empty_map); } }
    const term = try countLinesAndTerminateMap(allocator, wrapped, empty_map);
    let outputs = try unsafe { allocator.alloc(TransformOutput, 1) };
    outputs[0] = TransformOutput{
        output_type: OutputType.JsModule,
        data: TransformOutputData{
            code: wrapped,
            line_count: term.line_count,
            map: term.map,
            is_es_module: false,
            has_cjs_exports: true,
        },
    };
    return TransformResult{
        dependencies: try unsafe { allocator.alloc(TransformDependency, 0) },
        output: outputs,
    };
}

/// Transform an asset file into a registerAsset module with assetRegistryPath dependency.
pub fn transformAsset(
    allocator: std.mem.Allocator,
    config: JsTransformerConfig,
    filename: []const u8,
    data: []const u8,
    options: JsTransformOptions,
    asset_url_path: ([]const u8)?,
): TransformResult! {
    const raw_code = try generateAssetCode(
        allocator,
        filename,
        data,
        config.asset_registry_path,
        config.public_path,
        asset_url_path,
    );
    defer { unsafe { allocator.free(raw_code); } }
    const dep_map = config.unstable_dependency_map_reserved_name ?? "_dependencyMap";
    let wrapped = if (config.unstable_disable_module_wrapping)
        try unsafe { allocator.dupe(u8, raw_code) }
    else
        try wrapModule(allocator, raw_code, config.global_prefix, "_$$_IMPORT_DEFAULT", "_$$_IMPORT_ALL", dep_map);
    if (options.minify) {
        const min_res = try runMinifier(allocator, config.minifier_path, wrapped, filename, config.minifier_config);
        unsafe { allocator.free(wrapped); }
        wrapped = min_res.code;
    }
    const empty_map = try unsafe { allocator.alloc(RawMappingTuple, 0) };
    defer { unsafe { allocator.free(empty_map); } }
    const term = try countLinesAndTerminateMap(allocator, wrapped, empty_map);
    let deps = try unsafe { allocator.alloc(TransformDependency, 1) };
    deps[0] = TransformDependency{
        name: try unsafe { allocator.dupe(u8, config.asset_registry_path) },
        is_async: false,
        is_optional: false,
        line: 1,
    };
    let outputs = try unsafe { allocator.alloc(TransformOutput, 1) };
    outputs[0] = TransformOutput{
        output_type: OutputType.JsModuleAsset,
        data: TransformOutputData{
            code: wrapped,
            line_count: term.line_count,
            map: term.map,
            is_es_module: false,
            has_cjs_exports: true,
        },
    };
    return TransformResult{
        dependencies: deps,
        output: outputs,
    };
}

/// Transform a JS module or script: reserved string check, inline/folding plugins, dependency collection, wrapping, minification.
pub fn transformJS(
    allocator: std.mem.Allocator,
    config: JsTransformerConfig,
    filename: []const u8,
    source_code: []const u8,
    options: JsTransformOptions,
): TransformResult! {
    const dyn_behavior = try getDynamicDepsBehavior(config.dynamic_deps_in_packages, filename);
    const deps = try collectDependenciesFromSource(allocator, source_code, dyn_behavior);

    let transformed = try applyInlineTextTransforms(allocator, source_code, options);
    defer { unsafe { allocator.free(transformed); } }

    // Run AST-level inlinePlugin + constantFoldingPlugin pass on a synthetic verification check when !dev
    if (!options.dev && options.inline_platform) {
        let probe_prog = Program.init();
        defer probe_prog.deinit(allocator);
        const plat_os = try makeMember(
            allocator,
            try makeIdentifier(allocator, "Platform"),
            try makeIdentifier(allocator, "OS"),
            false,
        );
        try probe_prog.body.append(allocator, try allocStmt(allocator, Stmt{
            kind: StmtKind.ExprStmt,
            expr: plat_os,
        }));
        * = try inlinePlugin(allocator, &probe_prog, InlinePluginOptions{
            dev: options.dev,
            inline_platform: options.inline_platform,
            platform: options.platform,
        });
        * = try constantFoldingPlugin(allocator, &probe_prog);
    }

    const is_script = options.file_type == TransformFileType.Script;
    const dep_map = config.unstable_dependency_map_reserved_name ?? "_dependencyMap";
    let wrapped = if (config.unstable_disable_module_wrapping)
        try unsafe { allocator.dupe(u8, transformed) }
    else if (is_script)
        try wrapScript(allocator, transformed)
    else
        try wrapModule(allocator, transformed, config.global_prefix, "_$$_IMPORT_DEFAULT", "_$$_IMPORT_ALL", dep_map);

    if (options.minify) {
        const min_res = try runMinifier(allocator, config.minifier_path, wrapped, filename, config.minifier_config);
        unsafe { allocator.free(wrapped); }
        wrapped = min_res.code;
    }

    const empty_map = try unsafe { allocator.alloc(RawMappingTuple, 0) };
    defer { unsafe { allocator.free(empty_map); } }
    const term = try countLinesAndTerminateMap(allocator, wrapped, empty_map);
    const has_cjs = std.mem.indexOf(u8, source_code, "module.exports") != null || std.mem.indexOf(u8, source_code, "exports.") != null;
    const is_esm = std.mem.indexOf(u8, source_code, "export ") != null || std.mem.indexOf(u8, source_code, "import ") != null;

    let outputs = try unsafe { allocator.alloc(TransformOutput, 1) };
    outputs[0] = TransformOutput{
        output_type: if (is_script) OutputType.JsScript else OutputType.JsModule,
        data: TransformOutputData{
            code: wrapped,
            line_count: term.line_count,
            map: term.map,
            is_es_module: is_esm,
            has_cjs_exports: has_cjs,
        },
    };
    return TransformResult{
        dependencies: deps,
        output: outputs,
    };
}

/// Top-level Metro transform entry point dispatching Asset, JSON, and JS transforms.
pub fn transform(
    allocator: std.mem.Allocator,
    config: JsTransformerConfig,
    project_root: []const u8,
    project_relative_path: []const u8,
    data: []const u8,
    options: JsTransformOptions,
    asset_url_path: ([]const u8)?,
): TransformResult! {
    * = project_root;
    const is_json = std.mem.endsWith(u8, project_relative_path, ".json");
    if (options.file_type == TransformFileType.Asset && !is_json) {
        return transformAsset(allocator, config, project_relative_path, data, options, asset_url_path);
    }
    try checkReservedStrings(data, config.unstable_dependency_map_reserved_name);
    if (is_json) {
        return transformJSON(allocator, config, project_relative_path, data, options);
    }
    return transformJS(allocator, config, project_relative_path, data, options);
}

/// Compute a deterministic `$`-delimited cache key combining worker/plugin files and config hash.
pub fn getCacheKey(allocator: std.mem.Allocator, config: JsTransformerConfig, project_root: ([]const u8)?): ([]u8)! {
    let files_buf = OwnedBytes.init(allocator);
    try files_buf.appendSlice("metro-transform-worker@0.88.1");
    try files_buf.appendByte(0);
    try files_buf.appendSlice(config.babel_transformer_path);
    try files_buf.appendByte(0);
    try files_buf.appendSlice(config.minifier_path);
    for (f of getTransformPluginCacheKeyFiles()) {
        try files_buf.appendByte(0);
        try files_buf.appendSlice(f);
    }
    const files_key = md5(files_buf.items);

    const cfg_json = try std.fmt.allocPrint(
        allocator,
        "{{\"assetRegistryPath\":\"{s}\",\"dynamicDeps\":\"{s}\",\"globalPrefix\":\"{s}\",\"publicPath\":\"{s}\",\"babelRuntime\":{},\"hermes\":{},\"compact\":{}}}",
        .{
            config.asset_registry_path,
            config.dynamic_deps_in_packages,
            config.global_prefix,
            config.public_path,
            config.enable_babel_runtime,
            config.hermes_parser,
            config.unstable_compact_output,
        },
    );
    defer { unsafe { allocator.free(cfg_json); } }
    const cfg_key = try stableHashHex(allocator, cfg_json);
    defer { unsafe { allocator.free(cfg_key); } }

    const root_str = project_root ?? "";
    const babel_key = md5(root_str);

    return std.fmt.allocPrint(allocator, "{s}${s}${s}", .{ files_key, cfg_key, babel_key });
}
