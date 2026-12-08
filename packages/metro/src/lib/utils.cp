// packages/metro/src/lib/utils.cp — Core Metro lib utilities:
// CountingSet, BatchProcessor, countLines, bundleToString, getGraphId, getPreludeCode,
// getPrependedScripts, getAppendScripts, splitBundleOptions, parseCustomResolverOptions,
// parseCustomTransformOptions, parseKeyValueParamArray, parseJsonBody, pathUtils,
// modulePath, relativizeSourceMap, bundleProgressUtils, debounceAsyncQueue, dynamicRoots,
// reservedString, isResolvedDependency, metroRuntime, metroBabelRuntime, getSchemeResolvers,
// metroSchemeResolver, resolveInlineModule, formatBundlingError.
const std = @import("std");
import { strEq } from "cap:ascii";
import { RESERVED_STRING, countLines as workerCountLines } from "../../../metro-transform-worker/src/index.cp";
import { BasicSourceMap, appendJsonString } from "../../../metro-source-map/src/index.cp";
import { getRunModuleStatement } from "../../../metro-config/src/index.cp";
import {
    MetroError,
    KeyValue,
    BundleOptions,
    SplitBundleOptions,
    BundleSerializerOptions,
    MetroResolverOptions,
    MetroTransformOptions,
    GraphTraversalOptions,
    GraphDependency,
    GraphModule,
    MixedOutput,
    ModuleOutputType,
    SerializedBundle,
    FormattedBundlingError,
} from "../types.cp";

// ---------------------------------------------------------------------------
// reservedString.js
// ---------------------------------------------------------------------------

pub const METRO_RESERVED_STRING: []const u8 = RESERVED_STRING;

pub fn getReservedString(): []const u8 {
    return METRO_RESERVED_STRING;
}

// ---------------------------------------------------------------------------
// countLines.js
// ---------------------------------------------------------------------------

pub fn countLines(text: []const u8): usize {
    return workerCountLines(text).line_count;
}

// ---------------------------------------------------------------------------
// isResolvedDependency.js
// ---------------------------------------------------------------------------

pub fn isResolvedDependency(dep: GraphDependency): bool {
    return dep.is_resolved && dep.absolute_path.len > 0;
}

// ---------------------------------------------------------------------------
// CountingSet.js — Multiset backed by StringHashMap<usize>
// ---------------------------------------------------------------------------

pub struct CountingSet {
    pub map: std.StringHashMapUnmanaged(usize) = std.StringHashMapUnmanaged(usize).empty,

    pub static fn init(): CountingSet {
        return CountingSet{
            map: std.StringHashMapUnmanaged(usize).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.map.deinit(allocator);
    }

    pub fn add(*_, allocator: std.mem.Allocator, item: []const u8): !void {
        if (ptr := _.map.getPtr(item)) {
            ptr.* += 1;
        } else {
            try _.map.put(allocator, item, 1);
        }
    }

    pub fn delete(*_, item: []const u8): bool {
        if (ptr := _.map.getPtr(item)) {
            if (ptr.* <= 1) {
                * = _.map.remove(item);
            } else {
                ptr.* -= 1;
            }
            return true;
        }
        return false;
    }

    pub fn has(item: []const u8): bool {
        return _.map.contains(item);
    }

    pub fn countOf(item: []const u8): usize {
        return _.map.get(item) ?? 0;
    }

    pub fn size(): usize {
        return _.map.count();
    }

    pub fn clear(*_) {
        _.map.clearRetainingCapacity();
    }

    pub fn keys(allocator: std.mem.Allocator): !std.ArrayListUnmanaged([]const u8) {
        let out = std.ArrayListUnmanaged([]const u8).empty;
        let it = _.map.keyIterator();
        while (k := it.next()) {
            try out.append(allocator, k.*);
        }
        return out;
    }
}

// ---------------------------------------------------------------------------
// BatchProcessor.js — Batches queued items up to maximumItems
// ---------------------------------------------------------------------------

pub struct BatchProcessorOptions {
    pub maximum_delay_ms: u64 = 50,
    pub maximum_items: usize = 100,
    pub concurrency: usize = 4,
}

pub struct BatchItem {
    pub key: []const u8 = "",
    pub payload: []const u8 = "",
}

pub struct BatchProcessor {
    pub options: BatchProcessorOptions = BatchProcessorOptions{},
    pub queue: std.ArrayListUnmanaged(BatchItem) = std.ArrayListUnmanaged(BatchItem).empty,
    pub processed_batches: usize = 0,
    pub processed_items: usize = 0,

    pub static fn init(options: BatchProcessorOptions): BatchProcessor {
        return BatchProcessor{
            options: options,
            queue: std.ArrayListUnmanaged(BatchItem).empty,
            processed_batches: 0,
            processed_items: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.queue.deinit(allocator);
    }

    pub fn enqueue(*_, allocator: std.mem.Allocator, item: BatchItem): !void {
        try _.queue.append(allocator, item);
    }

    pub fn pendingCount(): usize {
        return _.queue.items.len;
    }

    pub fn drainNextBatch(*_, allocator: std.mem.Allocator): !std.ArrayListUnmanaged(BatchItem) {
        let batch = std.ArrayListUnmanaged(BatchItem).empty;
        if (_.queue.items.len == 0) {
            return batch;
        }
        const max_n = if (_.options.maximum_items == 0) 1 else _.options.maximum_items;
        const take = @min(max_n, _.queue.items.len);
        try batch.appendSlice(allocator, _.queue.items[0..take]);
        const rem = _.queue.items.len - take;
        if (rem > 0) {
            std.mem.copyForwards(BatchItem, _.queue.items[0..rem], _.queue.items[take..]);
        }
        _.queue.items.len = rem;
        _.processed_batches += 1;
        _.processed_items += take;
        return batch;
    }
}

// ---------------------------------------------------------------------------
// debounceAsyncQueue.js — Coalesces queued invalidation requests
// ---------------------------------------------------------------------------

pub struct DebounceAsyncQueue {
    pub delay_ms: u64 = 50,
    pub pending_calls: usize = 0,
    pub executed_runs: usize = 0,
    pub is_scheduled: bool = false,

    pub static fn init(delay_ms: u64): DebounceAsyncQueue {
        return DebounceAsyncQueue{
            delay_ms: delay_ms,
            pending_calls: 0,
            executed_runs: 0,
            is_scheduled: false,
        };
    }

    pub fn schedule(*_) {
        _.pending_calls += 1;
        _.is_scheduled = true;
    }

    pub fn flush(*_): bool {
        if (!_.is_scheduled) {
            return false;
        }
        _.is_scheduled = false;
        _.pending_calls = 0;
        _.executed_runs += 1;
        return true;
    }
}

// ---------------------------------------------------------------------------
// bundleProgressUtils.js
// ---------------------------------------------------------------------------

pub fn computeBundleProgressRatio(transformed: usize, total: usize): f64 {
    if (total == 0) {
        return 0.0;
    }
    const clamped = @min(transformed, total);
    return @as(f64, @floatFromInt(clamped)) / @as(f64, @floatFromInt(total));
}

pub fn formatBundleProgressPercent(allocator: std.mem.Allocator, transformed: usize, total: usize): ![]u8 {
    const ratio = computeBundleProgressRatio(transformed, total);
    const pct = ratio * 100.0;
    return try std.fmt.allocPrint(allocator, "{d:.1}% ({d}/{d})", .{ pct, transformed, total });
}

// ---------------------------------------------------------------------------
// bundleToString.js
// ---------------------------------------------------------------------------

pub struct BundleStringResult {
    pub code: []u8 = &.{},
    pub line_count: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.code.len > 0) {
            allocator.free(_.code);
            _.code = &.{};
        }
    }
}

pub fn bundleToString(allocator: std.mem.Allocator, bundle: SerializedBundle): !BundleStringResult {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let line_count: usize = 0;
    if (bundle.pre.len > 0) {
        try out.appendSlice(allocator, bundle.pre);
        line_count += countLines(bundle.pre);
    }

    for (mod of bundle.modules.items) {
        if (mod.code.len == 0) {
            continue;
        }
        if (out.items.len > 0) {
            try out.append(allocator, '\n');
        }
        try out.appendSlice(allocator, mod.code);
        line_count += countLines(mod.code);
    }

    if (bundle.post.len > 0) {
        if (out.items.len > 0) {
            try out.append(allocator, '\n');
        }
        try out.appendSlice(allocator, bundle.post);
        line_count += countLines(bundle.post);
    }

    return BundleStringResult{
        code: try out.toOwnedSlice(allocator),
        line_count: line_count,
    };
}

// ---------------------------------------------------------------------------
// getGraphId.js — Deterministic canonical JSON key identifying a Graph
// ---------------------------------------------------------------------------

pub fn getGraphId(
    allocator: std.mem.Allocator,
    entry_file: []const u8,
    transform_options: MetroTransformOptions,
    resolver_options: MetroResolverOptions,
    shallow: bool,
    lazy: bool,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "{\"entryFile\":");
    try appendJsonString(allocator, &out, entry_file);
    try out.appendSlice(allocator, ",\"dev\":");
    try out.appendSlice(allocator, if (transform_options.dev) "true" else "false");
    try out.appendSlice(allocator, ",\"hot\":");
    try out.appendSlice(allocator, if (transform_options.hot) "true" else "false");
    try out.appendSlice(allocator, ",\"minify\":");
    try out.appendSlice(allocator, if (transform_options.minify) "true" else "false");
    try out.appendSlice(allocator, ",\"platform\":");
    if (plat := transform_options.platform) {
        try appendJsonString(allocator, &out, plat);
    } else {
        try out.appendSlice(allocator, "null");
    }
    try out.appendSlice(allocator, ",\"unstable_transformProfile\":");
    try appendJsonString(allocator, &out, transform_options.unstable_transform_profile);
    try out.appendSlice(allocator, ",\"shallow\":");
    try out.appendSlice(allocator, if (shallow) "true" else "false");
    try out.appendSlice(allocator, ",\"lazy\":");
    try out.appendSlice(allocator, if (lazy) "true" else "false");

    try out.appendSlice(allocator, ",\"customTransformOptions\":{");
    let ti: usize = 0;
    for (kv of transform_options.custom_transform_options) {
        if (ti > 0) { try out.append(allocator, ','); }
        try appendJsonString(allocator, &out, kv.key);
        try out.append(allocator, ':');
        try appendJsonString(allocator, &out, kv.value);
        ti += 1;
    }
    try out.appendSlice(allocator, "},\"customResolverOptions\":{");
    let ri: usize = 0;
    for (kv of resolver_options.custom_resolver_options) {
        if (ri > 0) { try out.append(allocator, ','); }
        try appendJsonString(allocator, &out, kv.key);
        try out.append(allocator, ':');
        try appendJsonString(allocator, &out, kv.value);
        ri += 1;
    }
    try out.appendSlice(allocator, "}}");

    return try out.toOwnedSlice(allocator);
}

// ---------------------------------------------------------------------------
// getPreludeCode.js — Generates __BUNDLE_START_TIME__, __DEV__, process.env, __METRO_GLOBAL_PREFIX__
// ---------------------------------------------------------------------------

pub struct PreludeOptions {
    pub is_dev: bool = true,
    pub global_prefix: []const u8 = "",
    pub require_cycle_ignore_patterns: []const []const u8 = &.{},
    pub extra_vars: []const KeyValue = &.{},
}

pub fn getPreludeCode(allocator: std.mem.Allocator, options: PreludeOptions): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "var __BUNDLE_START_TIME__=globalThis.nativePerformanceNow?nativePerformanceNow():Date.now(),__DEV__=");
    try out.appendSlice(allocator, if (options.is_dev) "true" else "false");
    try out.appendSlice(allocator, ",process=globalThis.process||{},__METRO_GLOBAL_PREFIX__=");
    try appendJsonString(allocator, &out, options.global_prefix);

    if (options.is_dev && options.require_cycle_ignore_patterns.len > 0) {
        try out.appendSlice(allocator, ",__requireCycleIgnorePatterns=[");
        let pi: usize = 0;
        for (pat of options.require_cycle_ignore_patterns) {
            if (pi > 0) { try out.append(allocator, ','); }
            try out.append(allocator, '/');
            try out.appendSlice(allocator, pat);
            try out.append(allocator, '/');
            pi += 1;
        }
        try out.append(allocator, ']');
    }

    for (kv of options.extra_vars) {
        try out.append(allocator, ',');
        try out.appendSlice(allocator, kv.key);
        try out.append(allocator, '=');
        try out.appendSlice(allocator, kv.value);
    }

    try out.appendSlice(allocator, ";process.env=process.env||{};process.env.NODE_ENV=process.env.NODE_ENV||");
    try out.appendSlice(allocator, if (options.is_dev) "\"development\"" else "\"production\"");
    try out.append(allocator, ';');

    return try out.toOwnedSlice(allocator);
}

// ---------------------------------------------------------------------------
// getPrependedScripts.js — Virtual prelude + metro-runtime require + polyfills
// ---------------------------------------------------------------------------

pub fn getPrependedScripts(
    allocator: std.mem.Allocator,
    is_dev: bool,
    global_prefix: []const u8,
    polyfill_codes: []const []const u8,
    include_require_polyfill: bool,
): !std.ArrayListUnmanaged(GraphModule) {
    let modules = std.ArrayListUnmanaged(GraphModule).empty;
    errdefer modules.deinit(allocator);

    const prelude_code = try getPreludeCode(allocator, PreludeOptions{
        is_dev: is_dev,
        global_prefix: global_prefix,
    });
    let prelude_mod = GraphModule.init("__prelude__");
    prelude_mod.is_virtual = true;
    try prelude_mod.output.append(allocator, MixedOutput{
        output_type: ModuleOutputType.JsScriptVirtual,
        code: prelude_code,
        line_count: countLines(prelude_code),
    });
    try modules.append(allocator, prelude_mod);

    if (include_require_polyfill) {
        let req_mod = GraphModule.init("metro-runtime/src/polyfills/require.js");
        const req_code = try std.fmt.allocPrint(
            allocator,
            "(function(global){{var __d=global.{s}__d=function(factory,moduleId,dependencyMap){{if(modules[moduleId]!=null){{return;}}modules[moduleId]={{dependencyMap:dependencyMap,factory:factory,hasError:false,importedAll:EMPTY,importedDefault:EMPTY,isInitialized:false,publicModule:{{exports:{{}}}}}};}};var __r=global.{s}__r=function(moduleId){{var mod=modules[moduleId];if(!mod){{throw new Error('Requiring unknown module \"'+moduleId+'\"');}}if(!mod.isInitialized){{mod.isInitialized=true;mod.factory(global,__r,__r,__r,mod.publicModule,mod.publicModule.exports,mod.dependencyMap);}}return mod.publicModule.exports;}};var modules=Object.create(null);var EMPTY={{}};}})(typeof globalThis!=='undefined'?globalThis:this);",
            .{ global_prefix, global_prefix },
        );
        try req_mod.output.append(allocator, MixedOutput{
            output_type: ModuleOutputType.JsScript,
            code: req_code,
            line_count: countLines(req_code),
        });
        try modules.append(allocator, req_mod);
    }

    let idx: usize = 0;
    for (code of polyfill_codes) {
        const poly_path = try std.fmt.allocPrint(allocator, "__polyfill_{d}__", .{idx});
        let poly_mod = GraphModule.init(poly_path);
        poly_mod.is_virtual = true;
        try poly_mod.output.append(allocator, MixedOutput{
            output_type: ModuleOutputType.JsScript,
            code: code,
            line_count: countLines(code),
        });
        try modules.append(allocator, poly_mod);
        idx += 1;
    }

    return modules;
}

// ---------------------------------------------------------------------------
// getAppendScripts.js — Run module statements + sourceMappingURL / sourceURL
// ---------------------------------------------------------------------------

pub struct AppendScriptsOptions {
    pub async_require_module_path: []const u8 = "metro-runtime/src/modules/asyncRequire",
    pub entry_point_id: i64? = null,
    pub run_before_main_ids: []const i64 = &.{},
    pub run_module: bool = true,
    pub source_map_url: ([]const u8)? = null,
    pub source_url: ([]const u8)? = null,
    pub inline_source_map: bool = false,
    pub inline_source_map_b64: ([]const u8)? = null,
    pub global_prefix: []const u8 = "",
}

pub fn getAppendScripts(
    allocator: std.mem.Allocator,
    options: AppendScriptsOptions,
): !std.ArrayListUnmanaged(GraphModule) {
    let output = std.ArrayListUnmanaged(GraphModule).empty;
    errdefer output.deinit(allocator);

    if (options.run_module) {
        for (pre_id of options.run_before_main_ids) {
            const stmt = try getRunModuleStatement(allocator, @as(u32, @intCast(pre_id)), options.global_prefix);
            const path = try std.fmt.allocPrint(allocator, "js-rk-pre-{d}", .{pre_id});
            let mod = GraphModule.init(path);
            mod.is_virtual = true;
            try mod.output.append(allocator, MixedOutput{
                output_type: ModuleOutputType.JsScriptVirtual,
                code: stmt,
                line_count: countLines(stmt),
            });
            try output.append(allocator, mod);
        }

        if (entry_id := options.entry_point_id) {
            const stmt = try getRunModuleStatement(allocator, @as(u32, @intCast(entry_id)), options.global_prefix);
            let mod = GraphModule.init("require-entry");
            mod.is_virtual = true;
            try mod.output.append(allocator, MixedOutput{
                output_type: ModuleOutputType.JsScriptVirtual,
                code: stmt,
                line_count: countLines(stmt),
            });
            try output.append(allocator, mod);
        }
    }

    if (options.inline_source_map) {
        if (b64 := options.inline_source_map_b64) {
            const comment = try std.fmt.allocPrint(
                allocator,
                "//# sourceMappingURL=data:application/json;charset=utf-8;base64,{s}",
                .{b64},
            );
            let mod = GraphModule.init("source-map");
            mod.is_virtual = true;
            try mod.output.append(allocator, MixedOutput{
                output_type: ModuleOutputType.JsScriptVirtual,
                code: comment,
                line_count: 1,
            });
            try output.append(allocator, mod);
        }
    } else if (sm_url := options.source_map_url) {
        const comment = try std.fmt.allocPrint(allocator, "//# sourceMappingURL={s}", .{sm_url});
        let mod = GraphModule.init("source-map");
        mod.is_virtual = true;
        try mod.output.append(allocator, MixedOutput{
            output_type: ModuleOutputType.JsScriptVirtual,
            code: comment,
            line_count: 1,
        });
        try output.append(allocator, mod);
    }

    if (s_url := options.source_url) {
        const comment = try std.fmt.allocPrint(allocator, "//# sourceURL={s}", .{s_url});
        let mod = GraphModule.init("source-url");
        mod.is_virtual = true;
        try mod.output.append(allocator, MixedOutput{
            output_type: ModuleOutputType.JsScriptVirtual,
            code: comment,
            line_count: 1,
        });
        try output.append(allocator, mod);
    }

    return output;
}

// ---------------------------------------------------------------------------
// splitBundleOptions.js
// ---------------------------------------------------------------------------

pub fn splitBundleOptions(options: BundleOptions): SplitBundleOptions {
    return SplitBundleOptions{
        entry_file: options.entry_file,
        resolver_options: MetroResolverOptions{
            custom_resolver_options: options.custom_resolver_options,
            dev: options.dev,
        },
        transform_options: MetroTransformOptions{
            custom_transform_options: options.custom_transform_options,
            dev: options.dev,
            hot: options.hot,
            minify: options.minify,
            platform: options.platform,
            type_kind: "module",
            unstable_transform_profile: options.unstable_transform_profile,
        },
        serializer_options: BundleSerializerOptions{
            exclude_source: options.exclude_source,
            inline_source_map: options.inline_source_map,
            modules_only: options.modules_only,
            run_module: options.run_module,
            source_map_url: options.source_map_url,
            source_url: options.source_url,
            source_paths: options.source_paths,
            include_async_paths: options.serializer_options_include_async_paths,
        },
        graph_options: GraphTraversalOptions{
            lazy: options.lazy,
            shallow: options.shallow,
        },
        shallow: options.shallow,
    };
}

// ---------------------------------------------------------------------------
// parseCustomResolverOptions.js / parseCustomTransformOptions.js / parseKeyValueParamArray.js
// ---------------------------------------------------------------------------

pub fn parsePrefixedQueryOptions(
    allocator: std.mem.Allocator,
    params: []const KeyValue,
    prefix: []const u8,
): ![]KeyValue {
    let out = std.ArrayListUnmanaged(KeyValue).empty;
    errdefer out.deinit(allocator);

    for (kv of params) {
        if (std.mem.startsWith(u8, kv.key, prefix) && kv.key.len > prefix.len) {
            try out.append(allocator, KeyValue{
                key: kv.key[prefix.len..],
                value: kv.value,
            });
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn parseCustomResolverOptions(allocator: std.mem.Allocator, params: []const KeyValue): ![]KeyValue {
    return try parsePrefixedQueryOptions(allocator, params, "resolver.");
}

pub fn parseCustomTransformOptions(allocator: std.mem.Allocator, params: []const KeyValue): ![]KeyValue {
    return try parsePrefixedQueryOptions(allocator, params, "transform.");
}

pub fn parseKeyValueParamArray(allocator: std.mem.Allocator, entries: []const []const u8): ![]KeyValue {
    let out = std.ArrayListUnmanaged(KeyValue).empty;
    errdefer out.deinit(allocator);

    for (entry of entries) {
        if (eq_idx := std.mem.indexOfScalar(u8, entry, '=')) {
            const k = entry[0..eq_idx];
            const v = entry[eq_idx + 1 ..];
            try out.append(allocator, KeyValue{ key: k, value: v });
        } else {
            return MetroError.InvalidOption;
        }
    }
    return try out.toOwnedSlice(allocator);
}

// ---------------------------------------------------------------------------
// parseJsonBody.js — Safe JSON body validation and size-bounded reader
// ---------------------------------------------------------------------------

pub const DEFAULT_MAX_JSON_BODY_BYTES: usize = 50 * 1024 * 1024;

pub fn parseJsonBody(
    allocator: std.mem.Allocator,
    body: []const u8,
    max_bytes: usize,
): !std.json.Parsed(std.json.Value) {
    if (body.len == 0 || body.len > max_bytes) {
        return MetroError.InvalidJson;
    }
    return std.json.parseFromSlice(std.json.Value, allocator, body, .{}) catch {
        return MetroError.InvalidJson;
    };
}

// ---------------------------------------------------------------------------
// pathUtils.js & modulePath.js
// ---------------------------------------------------------------------------

pub fn normalizePathToPosix(allocator: std.mem.Allocator, p: []const u8): ![]u8 {
    let out = try allocator.alloc(u8, p.len);
    let i: usize = 0;
    for (ch of p) {
        out[i] = if (ch == '\\') '/' else ch;
        i += 1;
    }
    return out;
}

pub fn stripLeadingSlash(p: []const u8): []const u8 {
    if (p.len > 0 && p[0] == '/') {
        return p[1..];
    }
    return p;
}

pub fn stripTrailingSlash(p: []const u8): []const u8 {
    let end = p.len;
    while (end > 1 && p[end - 1] == '/') {
        end -= 1;
    }
    return p[0..end];
}

pub fn joinPosixPath(allocator: std.mem.Allocator, base: []const u8, rel: []const u8): ![]u8 {
    if (rel.len == 0) {
        return try allocator.dupe(u8, base);
    }
    if (rel[0] == '/') {
        return try cleanPosixPath(allocator, rel);
    }
    const clean_base = stripTrailingSlash(base);
    const combined = if (clean_base.len == 0)
        try allocator.dupe(u8, rel)
    else if (strEq(clean_base, "/"))
        try std.fmt.allocPrint(allocator, "/{s}", .{rel})
    else
        try std.fmt.allocPrint(allocator, "{s}/{s}", .{ clean_base, rel });
    defer allocator.free(combined);
    return try cleanPosixPath(allocator, combined);
}

pub fn cleanPosixPath(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    const is_abs = raw.len > 0 && raw[0] == '/';
    let parts = std.ArrayListUnmanaged([]const u8).empty;
    defer parts.deinit(allocator);

    let it = std.mem.splitScalar(u8, raw, '/');
    while (seg := it.next()) {
        if (seg.len == 0 || strEq(seg, ".")) {
            continue;
        }
        if (strEq(seg, "..")) {
            if (parts.items.len > 0 && !strEq(parts.items[parts.items.len - 1], "..")) {
                * = parts.pop();
            } else if (!is_abs) {
                try parts.append(allocator, "..");
            }
        } else {
            try parts.append(allocator, seg);
        }
    }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    if (is_abs) {
        try out.append(allocator, '/');
    }
    let i: usize = 0;
    for (seg of parts.items) {
        if (i > 0) {
            try out.append(allocator, '/');
        }
        try out.appendSlice(allocator, seg);
        i += 1;
    }
    if (out.items.len == 0) {
        try out.append(allocator, '.');
    }
    return try out.toOwnedSlice(allocator);
}

pub fn relativePosixPath(allocator: std.mem.Allocator, from_dir: []const u8, to_path: []const u8): ![]u8 {
    const clean_from = try cleanPosixPath(allocator, from_dir);
    defer allocator.free(clean_from);
    const clean_to = try cleanPosixPath(allocator, to_path);
    defer allocator.free(clean_to);

    let from_segs = std.ArrayListUnmanaged([]const u8).empty;
    defer from_segs.deinit(allocator);
    let to_segs = std.ArrayListUnmanaged([]const u8).empty;
    defer to_segs.deinit(allocator);

    let it_f = std.mem.splitScalar(u8, clean_from, '/');
    while (s := it_f.next()) {
        if (s.len > 0) { try from_segs.append(allocator, s); }
    }
    let it_t = std.mem.splitScalar(u8, clean_to, '/');
    while (s := it_t.next()) {
        if (s.len > 0) { try to_segs.append(allocator, s); }
    }

    let common: usize = 0;
    while (common < from_segs.items.len && common < to_segs.items.len) : (common += 1) {
        if (!strEq(from_segs.items[common], to_segs.items[common])) {
            break;
        }
    }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let first = true;
    let i = common;
    while (i < from_segs.items.len) : (i += 1) {
        if (!first) { try out.append(allocator, '/'); }
        try out.appendSlice(allocator, "..");
        first = false;
    }
    let j = common;
    while (j < to_segs.items.len) : (j += 1) {
        if (!first) { try out.append(allocator, '/'); }
        try out.appendSlice(allocator, to_segs.items[j]);
        first = false;
    }
    if (out.items.len == 0) {
        return try allocator.dupe(u8, "");
    }
    return try out.toOwnedSlice(allocator);
}

pub fn isWithinDirectory(dir: []const u8, candidate: []const u8): bool {
    const clean_dir = stripTrailingSlash(dir);
    if (strEq(clean_dir, "/")) {
        return candidate.len > 0 && candidate[0] == '/';
    }
    if (!std.mem.startsWith(u8, candidate, clean_dir)) {
        return false;
    }
    return candidate.len == clean_dir.len || candidate[clean_dir.len] == '/';
}

/// Convert a file path to a Metro module URL path relative to serverRoot (src/lib/modulePath.js).
pub fn filePathToModuleUrlPath(
    allocator: std.mem.Allocator,
    server_root: []const u8,
    file_path: []const u8,
): ![]u8 {
    const rel = try relativePosixPath(allocator, server_root, file_path);
    defer allocator.free(rel);
    return try normalizePathToPosix(allocator, rel);
}

// ---------------------------------------------------------------------------
// relativizeSourceMap.js — Converts absolute source paths to projectRoot-relative
// ---------------------------------------------------------------------------

pub fn relativizeSourceMapInline(
    allocator: std.mem.Allocator,
    source_map: *BasicSourceMap,
    sources_root: []const u8,
): !void {
    let updated = try allocator.alloc([]const u8, source_map.sources.len);
    let i: usize = 0;
    while (i < source_map.sources.len) : (i += 1) {
        const src = source_map.sources[i];
        if (src.len > 0 && src[0] == '/') {
            updated[i] = try relativePosixPath(allocator, sources_root, src);
        } else {
            updated[i] = src;
        }
    }
    source_map.sources = updated;
}

// ---------------------------------------------------------------------------
// dynamicRoots.js — Dynamic root directories tracked by Bundler
// ---------------------------------------------------------------------------

pub struct DynamicRoots {
    pub roots: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,

    pub static fn init(): DynamicRoots {
        return DynamicRoots{
            roots: std.ArrayListUnmanaged([]const u8).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.roots.deinit(allocator);
    }

    pub fn addRoot(*_, allocator: std.mem.Allocator, root_path: []const u8): !void {
        const clean = stripTrailingSlash(root_path);
        for (existing of _.roots.items) {
            if (strEq(existing, clean)) {
                return;
            }
        }
        try _.roots.append(allocator, clean);
    }

    pub fn removeRoot(*_, root_path: []const u8): bool {
        const clean = stripTrailingSlash(root_path);
        let idx: usize = 0;
        for (existing of _.roots.items) {
            if (strEq(existing, clean)) {
                * = _.roots.orderedRemove(idx);
                return true;
            }
            idx += 1;
        }
        return false;
    }

    pub fn contains(file_path: []const u8): bool {
        for (r of _.roots.items) {
            if (isWithinDirectory(r, file_path)) {
                return true;
            }
        }
        return false;
    }
}

// ---------------------------------------------------------------------------
// metroRuntime.js, metroBabelRuntime.js, getSchemeResolvers.js,
// metroSchemeResolver.js, resolveInlineModule.js
// ---------------------------------------------------------------------------

pub const METRO_RUNTIME_SCHEME: []const u8 = "metro-runtime";
pub const METRO_BABEL_RUNTIME_SCHEME: []const u8 = "metro-babel-runtime";

pub struct SchemeResolutionResult {
    pub matched: bool = false,
    pub resolved_path: []const u8 = "",
    pub virtual_code: ([]const u8)? = null,
}

pub fn resolveMetroRuntimeModule(allocator: std.mem.Allocator, subpath: []const u8): !SchemeResolutionResult {
    if (strEq(subpath, "empty-module") || strEq(subpath, "src/modules/empty-module")) {
        return SchemeResolutionResult{
            matched: true,
            resolved_path: "metro-runtime/src/modules/empty-module.js",
            virtual_code: try allocator.dupe(u8, "module.exports = {};"),
        };
    }
    if (strEq(subpath, "asyncRequire") || strEq(subpath, "src/modules/asyncRequire")) {
        return SchemeResolutionResult{
            matched: true,
            resolved_path: "metro-runtime/src/modules/asyncRequire.js",
            virtual_code: try allocator.dupe(u8, "module.exports = function asyncRequire(moduleId) { return Promise.resolve(__r(moduleId)); };"),
        };
    }
    if (strEq(subpath, "AssetRegistry") || strEq(subpath, "src/modules/AssetRegistry")) {
        return SchemeResolutionResult{
            matched: true,
            resolved_path: "metro-runtime/src/modules/AssetRegistry.js",
            virtual_code: try allocator.dupe(u8, "var assets = []; exports.registerAsset = function(a) { return assets.push(a); }; exports.getAssetByID = function(id) { return assets[id - 1]; };"),
        };
    }
    return SchemeResolutionResult{ matched: false };
}

pub fn resolveMetroBabelRuntimeHelper(allocator: std.mem.Allocator, helper_name: []const u8): !SchemeResolutionResult {
    if (strEq(helper_name, "interopRequireDefault")) {
        return SchemeResolutionResult{
            matched: true,
            resolved_path: "metro-babel-runtime/helpers/interopRequireDefault.js",
            virtual_code: try allocator.dupe(u8, "module.exports = function _interopRequireDefault(obj) { return obj && obj.__esModule ? obj : { default: obj }; };"),
        };
    }
    if (strEq(helper_name, "interopRequireWildcard")) {
        return SchemeResolutionResult{
            matched: true,
            resolved_path: "metro-babel-runtime/helpers/interopRequireWildcard.js",
            virtual_code: try allocator.dupe(u8, "module.exports = function _interopRequireWildcard(obj) { return obj && obj.__esModule ? obj : { default: obj }; };"),
        };
    }
    return SchemeResolutionResult{ matched: false };
}

pub fn resolveMetroScheme(allocator: std.mem.Allocator, specifier: []const u8): !SchemeResolutionResult {
    if (std.mem.startsWith(u8, specifier, "metro-runtime/")) {
        return try resolveMetroRuntimeModule(allocator, specifier["metro-runtime/".len..]);
    }
    if (std.mem.startsWith(u8, specifier, "metro-babel-runtime/helpers/")) {
        return try resolveMetroBabelRuntimeHelper(allocator, specifier["metro-babel-runtime/helpers/".len..]);
    }
    return SchemeResolutionResult{ matched: false };
}

/// Resolves inline virtual module specifiers (e.g., `data:text/javascript,...`).
pub fn resolveInlineModule(allocator: std.mem.Allocator, specifier: []const u8): !SchemeResolutionResult {
    const prefix = "data:text/javascript,";
    if (std.mem.startsWith(u8, specifier, prefix)) {
        const raw = specifier[prefix.len..];
        const decoded = try percentDecode(allocator, raw);
        return SchemeResolutionResult{
            matched: true,
            resolved_path: specifier,
            virtual_code: decoded,
        };
    }
    return SchemeResolutionResult{ matched: false };
}

pub fn percentDecode(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len) {
            const hi = hexDigitValue(input[i + 1]);
            const lo = hexDigitValue(input[i + 2]);
            if (hi != null && lo != null) {
                try out.append(allocator, @as(u8, (hi.? << 4) | lo.?));
                i += 3;
                continue;
            }
        }
        if (input[i] == '+') {
            try out.append(allocator, ' ');
        } else {
            try out.append(allocator, input[i]);
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn percentEncode(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    const hex = "0123456789ABCDEF";
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    for (ch of input) {
        const safe = (ch >= 'A' && ch <= 'Z') ||
            (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '-' || ch == '_' || ch == '.' || ch == '~' || ch == '/';
        if (safe) {
            try out.append(allocator, ch);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, hex[(ch >> 4) & 0xF]);
            try out.append(allocator, hex[ch & 0xF]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn hexDigitValue(c: u8): u8? {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return null;
}

// ---------------------------------------------------------------------------
// formatBundlingError.js — Formats bundling errors with source code frame
// ---------------------------------------------------------------------------

pub fn formatBundlingError(
    allocator: std.mem.Allocator,
    error_type: []const u8,
    message: []const u8,
    filename: ([]const u8)?,
    line_number: u32?,
    column: u32?,
    source_code: ([]const u8)?,
): !FormattedBundlingError {
    let snippet: []const u8 = "";
    if (src := source_code) {
        if (ln := line_number) {
            snippet = try buildCodeFrame(allocator, src, ln, column ?? 1);
        }
    }
    return FormattedBundlingError{
        error_type: error_type,
        message: message,
        filename: filename,
        line_number: line_number,
        column: column,
        snippet: snippet,
    };
}

pub fn buildCodeFrame(
    allocator: std.mem.Allocator,
    source: []const u8,
    target_line: u32,
    target_col: u32,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    const start_line: u32 = if (target_line > 2) target_line - 2 else 1;
    const end_line: u32 = target_line + 2;

    let current_line: u32 = 1;
    let it = std.mem.splitScalar(u8, source, '\n');
    while (line_raw := it.next()) {
        if (current_line >= start_line && current_line <= end_line) {
            const line = std.mem.trimEnd(u8, line_raw, "\r");
            const marker: []const u8 = if (current_line == target_line) ">" else " ";
            const formatted = try std.fmt.allocPrint(allocator, "{s} {d: >4} | {s}\n", .{ marker, current_line, line });
            defer allocator.free(formatted);
            try out.appendSlice(allocator, formatted);

            if (current_line == target_line) {
                try out.appendSlice(allocator, "       | ");
                let c: u32 = 1;
                while (c < target_col) : (c += 1) {
                    try out.append(allocator, ' ');
                }
                try out.appendSlice(allocator, "^\n");
            }
        }
        current_line += 1;
        if (current_line > end_line) {
            break;
        }
    }

    return try out.toOwnedSlice(allocator);
}

pub fn formatBundlingErrorJson(allocator: std.mem.Allocator, err_info: FormattedBundlingError): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "{\"type\":");
    try appendJsonString(allocator, &out, err_info.error_type);
    try out.appendSlice(allocator, ",\"message\":");
    try appendJsonString(allocator, &out, err_info.message);
    if (fname := err_info.filename) {
        try out.appendSlice(allocator, ",\"filename\":");
        try appendJsonString(allocator, &out, fname);
    }
    if (ln := err_info.line_number) {
        const s = try std.fmt.allocPrint(allocator, ",\"lineNumber\":{d}", .{ln});
        defer allocator.free(s);
        try out.appendSlice(allocator, s);
    }
    if (col := err_info.column) {
        const s = try std.fmt.allocPrint(allocator, ",\"column\":{d}", .{col});
        defer allocator.free(s);
        try out.appendSlice(allocator, s);
    }
    if (err_info.snippet.len > 0) {
        try out.appendSlice(allocator, ",\"errors\":[{\"description\":");
        try appendJsonString(allocator, &out, err_info.snippet);
        try out.appendSlice(allocator, "}]");
    }
    try out.append(allocator, '}');
    return try out.toOwnedSlice(allocator);
}
