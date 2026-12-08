// packages/metro/src/deltaBundler/serializers.cp — DeltaBundler Serializers & Helpers
// Ports:
//   - src/DeltaBundler/Serializers/helpers/js.js
//   - src/DeltaBundler/Serializers/helpers/processModules.js
//   - src/DeltaBundler/Serializers/helpers/getSourceMapInfo.js
//   - src/DeltaBundler/Serializers/helpers/getTransitiveDependencies.js
//   - src/DeltaBundler/Serializers/helpers/getInlineSourceMappingURL.js
//   - src/DeltaBundler/Serializers/helpers/lazyModuleSwitch.js
//   - src/DeltaBundler/Serializers/baseJSBundle.js
//   - src/DeltaBundler/Serializers/baseJSBundleWithLazyModuleDefinition.js
//   - src/DeltaBundler/Serializers/hmrJSBundle.js
//   - src/DeltaBundler/Serializers/getAllFiles.js
//   - src/DeltaBundler/Serializers/getAssets.js
//   - src/DeltaBundler/Serializers/getExplodedSourceMap.js
//   - src/DeltaBundler/Serializers/getRamBundleInfo.js
//   - src/DeltaBundler/Serializers/sourceMapGenerator.js
//   - src/DeltaBundler/Serializers/sourceMapObject.js
//   - src/DeltaBundler/Serializers/sourceMapString.js
const std = @import("std");
import { strEq } from "cap:ascii";
import { ModuleIdFactory } from "../../../metro-config/src/index.cp";
import {
    RawMappingTuple,
    BasicSourceMap,
    Generator,
    GeneratorFlags,
    ToMapOptions,
    appendJsonString,
    fromRawMappings,
    serializeBasicSourceMapJson,
} from "../../../metro-source-map/src/index.cp";
import {
    MetroError,
    GraphModule,
    GraphTraversalOptions,
    MixedOutput,
    ModuleOutputType,
    isJsModuleType,
    isJsScriptType,
    SerializerOptions,
    SerializedBundle,
    SerializedModuleEntry,
    DeltaResult,
    RamModuleEntry,
    RamModuleGroup,
    RamBundleInfo,
    HmrModulePayload,
    HmrUpdatePayload,
} from "../types.cp";
import { Graph } from "./graph.cp";
import {
    countLines,
    bundleToString,
    getAppendScripts,
    AppendScriptsOptions,
    relativePosixPath,
} from "../lib/utils.cp";

// ---------------------------------------------------------------------------
// helpers/js.js — wrapModule, getModuleParams, getJsOutput, isJsModule
// ---------------------------------------------------------------------------

pub fn isJsModule(mod: GraphModule): bool {
    for (out of mod.output.items) {
        if (isJsModuleType(out.output_type) || isJsScriptType(out.output_type)) {
            return true;
        }
    }
    return false;
}

pub fn getJsOutput(mod: GraphModule): !MixedOutput {
    if (out := mod.getJsOutput()) {
        return out;
    }
    return MetroError.SerializationFailed;
}

/// Inject moduleId, dependencyMap array, and optional dev path into a `__d(function(...) { ... });` call.
pub fn injectDefineParams(
    allocator: std.mem.Allocator,
    code: []const u8,
    module_id: i64,
    dep_ids: []const i64,
    dev_path: ([]const u8)?,
): ![]u8 {
    // Build params suffix: `,<id>,[d0,d1,...]` + optional `,"path"`
    let params = std.ArrayListUnmanaged(u8).empty;
    defer params.deinit(allocator);

    const id_str = try std.fmt.allocPrint(allocator, ",{d},[", .{module_id});
    defer allocator.free(id_str);
    try params.appendSlice(allocator, id_str);

    let idx: usize = 0;
    for (did of dep_ids) {
        if (idx > 0) { try params.append(allocator, ','); }
        const ds = try std.fmt.allocPrint(allocator, "{d}", .{did});
        defer allocator.free(ds);
        try params.appendSlice(allocator, ds);
        idx += 1;
    }
    try params.append(allocator, ']');

    if (dp := dev_path) {
        try params.append(allocator, ',');
        try appendJsonString(allocator, &params, dp);
    }

    // Find closing `);` of `__d(...);`
    const trimmed = std.mem.trimEnd(u8, code, " \t\r\n");
    if (std.mem.endsWith(u8, trimmed, ");")) {
        const prefix = trimmed[0 .. trimmed.len - 2];
        return try std.fmt.allocPrint(allocator, "{s}{s});", .{ prefix, params.items });
    }
    if (std.mem.endsWith(u8, trimmed, ")")) {
        const prefix = trimmed[0 .. trimmed.len - 1];
        return try std.fmt.allocPrint(allocator, "{s}{s})", .{ prefix, params.items });
    }
    return try allocator.dupe(u8, code);
}

/// Wrap a GraphModule for bundle serialization (port of `helpers/js.js:wrapModule`).
pub fn wrapModuleForBundle(
    allocator: std.mem.Allocator,
    mod: GraphModule,
    id_factory: *ModuleIdFactory,
    options: SerializerOptions,
): ![]u8 {
    const js_out = try getJsOutput(mod);
    if (isJsScriptType(js_out.output_type)) {
        return try allocator.dupe(u8, js_out.code);
    }

    const module_id: i64 = @intCast(try id_factory.getId(mod.path));
    let dep_ids = std.ArrayListUnmanaged(i64).empty;
    defer dep_ids.deinit(allocator);

    for (dep_key of mod.dependency_order.items) {
        if (dep := mod.dependencies.get(dep_key)) {
            if (dep.is_resolved && dep.absolute_path.len > 0) {
                const dep_id: i64 = @intCast(try id_factory.getId(dep.absolute_path));
                try dep_ids.append(allocator, dep_id);
            } else {
                try dep_ids.append(allocator, -1);
            }
        }
    }

    let dev_path: ([]const u8)? = null;
    if (options.dev) {
        dev_path = try relativePosixPath(allocator, options.project_root, mod.path);
    }

    return try injectDefineParams(allocator, js_out.code, module_id, dep_ids.items, dev_path);
}

// ---------------------------------------------------------------------------
// helpers/processModules.js
// ---------------------------------------------------------------------------

pub struct ProcessedModule {
    pub module_path: []const u8 = "",
    pub module_id: i64 = 0,
    pub code: []const u8 = "",
    pub output: MixedOutput = MixedOutput{},
}

pub fn processModules(
    allocator: std.mem.Allocator,
    modules: []const GraphModule,
    id_factory: *ModuleIdFactory,
    options: SerializerOptions,
): !std.ArrayListUnmanaged(ProcessedModule) {
    let out = std.ArrayListUnmanaged(ProcessedModule).empty;
    errdefer out.deinit(allocator);

    for (mod of modules) {
        if (!isJsModule(mod)) {
            continue;
        }
        const wrapped = try wrapModuleForBundle(allocator, mod, id_factory, options);
        const mod_id: i64 = @intCast(try id_factory.getId(mod.path));
        const js_out = try getJsOutput(mod);
        try out.append(allocator, ProcessedModule{
            module_path: mod.path,
            module_id: mod_id,
            code: wrapped,
            output: js_out,
        });
    }

    return out;
}

// ---------------------------------------------------------------------------
// helpers/getInlineSourceMappingURL.js
// ---------------------------------------------------------------------------

pub fn getInlineSourceMappingURL(allocator: std.mem.Allocator, source_map_json: []const u8): ![]u8 {
    const encoder = std.base64.standard.Encoder;
    const encoded_len = encoder.calcSize(source_map_json.len);
    const b64 = try allocator.alloc(u8, encoded_len);
    defer allocator.free(b64);
    * = encoder.encode(b64, source_map_json);
    return try std.fmt.allocPrint(allocator, "data:application/json;charset=utf-8;base64,{s}", .{b64});
}

// ---------------------------------------------------------------------------
// helpers/getTransitiveDependencies.js
// ---------------------------------------------------------------------------

pub fn getTransitiveDependencies(
    allocator: std.mem.Allocator,
    root_path: []const u8,
    graph: Graph,
): !std.ArrayListUnmanaged([]const u8) {
    let result = std.ArrayListUnmanaged([]const u8).empty;
    errdefer result.deinit(allocator);

    let visited = std.StringHashMapUnmanaged(bool).empty;
    defer visited.deinit(allocator);

    let stack = std.ArrayListUnmanaged([]const u8).empty;
    defer stack.deinit(allocator);

    try visited.put(allocator, root_path, true);
    try stack.append(allocator, root_path);

    while (stack.items.len > 0) {
        const cur = stack.pop().?;
        if (mod := graph.dependencies.get(cur)) {
            for (dep_key of mod.dependency_order.items) {
                if (dep := mod.dependencies.get(dep_key)) {
                    if (dep.is_resolved && dep.absolute_path.len > 0 && !visited.contains(dep.absolute_path)) {
                        try visited.put(allocator, dep.absolute_path, true);
                        try result.append(allocator, dep.absolute_path);
                        try stack.append(allocator, dep.absolute_path);
                    }
                }
            }
        }
    }

    return result;
}

// ---------------------------------------------------------------------------
// helpers/getSourceMapInfo.js & sourceMapGenerator.js / sourceMapObject.js / sourceMapString.js
// ---------------------------------------------------------------------------

pub struct SourceMapModuleInfo {
    pub code: []const u8 = "",
    pub path: []const u8 = "",
    pub source: []const u8 = "",
    pub map: []RawMappingTuple = &.{},
    pub line_count: usize = 1,
    pub is_ignored: bool = false,
}

pub fn getSourceMapInfo(
    mod: GraphModule,
    wrapped_code: []const u8,
    original_source: []const u8,
    exclude_source: bool,
    should_ignore: bool,
): SourceMapModuleInfo {
    const js_out = mod.getJsOutput() ?? MixedOutput{};
    return SourceMapModuleInfo{
        code: wrapped_code,
        path: mod.path,
        source: if (exclude_source) "" else original_source,
        map: js_out.map,
        line_count: countLines(wrapped_code),
        is_ignored: should_ignore,
    };
}

/// Generate a BasicSourceMap from an ordered list of SourceMapModuleInfo entries.
pub fn sourceMapObjectFromInfos(
    allocator: std.mem.Allocator,
    infos: []const SourceMapModuleInfo,
): !BasicSourceMap {
    let gen = Generator.init(allocator);
    defer gen.deinit();

    let line_offset: i32 = 0;
    for (info of infos) {
        const src_opt: ([]const u8)? = if (info.source.len > 0) info.source else null;
        try gen.startFile(info.path, src_opt, null, GeneratorFlags{ add_to_ignore_list: info.is_ignored });

        if (info.map.len > 0) {
            for (m of info.map) {
                const gen_line: i32 = m.generated_line + line_offset;
                if (sl := m.source_line) {
                    const sc: i32 = m.source_column ?? 0;
                    try gen.addSourceMapping(gen_line, m.generated_column, sl, sc);
                } else {
                    try gen.addSimpleMapping(gen_line, m.generated_column);
                }
            }
        } else {
            // Emit 1-to-1 line mappings when raw tuples are empty
            let ln: i32 = 1;
            const lc: i32 = @intCast(info.line_count);
            while (ln <= lc) : (ln += 1) {
                try gen.addSourceMapping(line_offset + ln, 0, ln, 0);
            }
        }
        gen.endFile();
        line_offset += @as(i32, @intCast(info.line_count));
    }

    return try gen.toMap(allocator, null, ToMapOptions{});
}

/// Serialize a Metro Graph + prepended/appended scripts to a Source Map JSON string.
pub fn sourceMapString(
    allocator: std.mem.Allocator,
    pre: []const GraphModule,
    graph: Graph,
    id_factory: *ModuleIdFactory,
    options: SerializerOptions,
): ![]u8 {
    let infos = std.ArrayListUnmanaged(SourceMapModuleInfo).empty;
    defer infos.deinit(allocator);

    if (!options.modules_only) {
        for (p of pre) {
            if (out := p.getJsOutput()) {
                try infos.append(allocator, getSourceMapInfo(p, out.code, out.code, options.exclude_source, false));
            }
        }
    }

    let ordered = try graph.reorderGraph(allocator, GraphTraversalOptions{});
    defer ordered.deinit(allocator);

    for (path of ordered.items) {
        if (mod := graph.dependencies.get(path)) {
            if (!isJsModule(mod)) { continue; }
            const wrapped = try wrapModuleForBundle(allocator, mod, id_factory, options);
            const raw_src = if (o := mod.getJsOutput()) o.code else "";
            try infos.append(allocator, getSourceMapInfo(mod, wrapped, raw_src, options.exclude_source, options.should_add_to_ignore_list));
        }
    }

    const sm = try sourceMapObjectFromInfos(allocator, infos.items);
    return try serializeBasicSourceMapJson(allocator, sm);
}

// ---------------------------------------------------------------------------
// baseJSBundle.js & baseJSBundleWithLazyModuleDefinition.js & lazyModuleSwitch.js
// ---------------------------------------------------------------------------

pub fn baseJSBundle(
    allocator: std.mem.Allocator,
    entry_point: []const u8,
    pre: []const GraphModule,
    graph: Graph,
    id_factory: *ModuleIdFactory,
    options: SerializerOptions,
): !SerializedBundle {
    let bundle = SerializedBundle.init();
    errdefer bundle.deinit(allocator);

    // 1. Pre section (prelude + require polyfill + user polyfills)
    if (!options.modules_only) {
        let pre_buf = std.ArrayListUnmanaged(u8).empty;
        errdefer pre_buf.deinit(allocator);
        let idx: usize = 0;
        for (p of pre) {
            if (out := p.getJsOutput()) {
                if (idx > 0 && pre_buf.items.len > 0) {
                    try pre_buf.append(allocator, '\n');
                }
                try pre_buf.appendSlice(allocator, out.code);
            }
            idx += 1;
        }
        bundle.pre = try pre_buf.toOwnedSlice(allocator);
    }

    // 2. Modules in deterministic DFS order
    let ordered = try graph.reorderGraph(allocator, GraphTraversalOptions{});
    defer ordered.deinit(allocator);

    for (path of ordered.items) {
        if (mod := graph.dependencies.get(path)) {
            if (!isJsModule(mod)) { continue; }
            const mod_id: i64 = @intCast(try id_factory.getId(path));
            const wrapped = try wrapModuleForBundle(allocator, mod, id_factory, options);
            try bundle.modules.append(allocator, SerializedModuleEntry{
                id: mod_id,
                code: wrapped,
                path: path,
            });
        }
    }

    // 3. Post section (runModule statements + sourceMappingURL + sourceURL)
    let entry_id_opt: i64? = null;
    if (graph.dependencies.contains(entry_point)) {
        entry_id_opt = @intCast(try id_factory.getId(entry_point));
    }

    let run_before_ids = std.ArrayListUnmanaged(i64).empty;
    defer run_before_ids.deinit(allocator);
    for (rb of options.run_before_main_module) {
        if (graph.dependencies.contains(rb)) {
            try run_before_ids.append(allocator, @intCast(try id_factory.getId(rb)));
        }
    }

    let inline_b64: ([]const u8)? = null;
    if (options.inline_source_map) {
        const sm_json = try sourceMapString(allocator, pre, graph, id_factory, options);
        defer allocator.free(sm_json);
        const enc = std.base64.standard.Encoder;
        const b64 = try allocator.alloc(u8, enc.calcSize(sm_json.len));
        * = enc.encode(b64, sm_json);
        inline_b64 = b64;
    }

    let append_mods = try getAppendScripts(allocator, AppendScriptsOptions{
        async_require_module_path: options.async_require_module_path,
        entry_point_id: entry_id_opt,
        run_before_main_ids: run_before_ids.items,
        run_module: options.run_module,
        source_map_url: options.source_map_url,
        source_url: options.source_url,
        inline_source_map: options.inline_source_map,
        inline_source_map_b64: inline_b64,
        global_prefix: options.global_prefix,
    });
    defer append_mods.deinit(allocator);

    let post_buf = std.ArrayListUnmanaged(u8).empty;
    errdefer post_buf.deinit(allocator);
    let post_idx: usize = 0;
    for (am of append_mods.items) {
        if (out := am.getJsOutput()) {
            if (post_idx > 0 && post_buf.items.len > 0) {
                try post_buf.append(allocator, '\n');
            }
            try post_buf.appendSlice(allocator, out.code);
        }
        post_idx += 1;
    }
    bundle.post = try post_buf.toOwnedSlice(allocator);

    return bundle;
}

/// Generate a lazy module switch wrapper (port of `helpers/lazyModuleSwitch.js` + `baseJSBundleWithLazyModuleDefinition.js`).
pub fn buildLazyModuleSwitchBundle(
    allocator: std.mem.Allocator,
    entry_point: []const u8,
    pre: []const GraphModule,
    graph: Graph,
    id_factory: *ModuleIdFactory,
    options: SerializerOptions,
): ![]u8 {
    let base = try baseJSBundle(allocator, entry_point, pre, graph, id_factory, options);
    defer base.deinit(allocator);

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    if (base.pre.len > 0) {
        try out.appendSlice(allocator, base.pre);
        try out.append(allocator, '\n');
    }

    try out.appendSlice(allocator, "var __metroLazyModules = function(id) {\n  switch (id) {\n");
    for (m of base.modules.items) {
        const header = try std.fmt.allocPrint(allocator, "    case {d}: return {s}\n", .{ m.id, m.code });
        defer allocator.free(header);
        try out.appendSlice(allocator, header);
    }
    try out.appendSlice(allocator, "    default: return null;\n  }\n};\n");

    if (base.post.len > 0) {
        try out.appendSlice(allocator, base.post);
    }
    return try out.toOwnedSlice(allocator);
}

/// Convenience helper producing a single plain JS bundle string (like `plainJSBundle`).
pub fn plainJSBundle(
    allocator: std.mem.Allocator,
    entry_point: []const u8,
    pre: []const GraphModule,
    graph: Graph,
    id_factory: *ModuleIdFactory,
    options: SerializerOptions,
): ![]u8 {
    let b = try baseJSBundle(allocator, entry_point, pre, graph, id_factory, options);
    defer b.deinit(allocator);
    const res = try bundleToString(allocator, b);
    return res.code;
}

// ---------------------------------------------------------------------------
// hmrJSBundle.js — Serializes DeltaResult into HMR update payload + JSON
// ---------------------------------------------------------------------------

pub fn hmrJSBundle(
    allocator: std.mem.Allocator,
    delta: DeltaResult,
    graph: Graph,
    id_factory: *ModuleIdFactory,
    revision_id: []const u8,
    is_initial: bool,
    options: SerializerOptions,
): !HmrUpdatePayload {
    let payload = HmrUpdatePayload.init(revision_id, is_initial);
    errdefer payload.deinit(allocator);

    for (path of delta.added.items) {
        if (mod := graph.dependencies.get(path)) {
            if (!isJsModule(mod)) { continue; }
            const mod_id: i64 = @intCast(try id_factory.getId(path));
            const wrapped = try wrapModuleForBundle(allocator, mod, id_factory, options);
            let inv_ids = std.ArrayListUnmanaged(i64).empty;
            let it = mod.inverse_dependencies.keyIterator();
            while (parent := it.next()) {
                try inv_ids.append(allocator, @intCast(try id_factory.getId(parent.*)));
            }
            try payload.added.append(allocator, HmrModulePayload{
                module_id: mod_id,
                code: wrapped,
                source_url: path,
                source_mapping_url: "",
                inverse_dependencies: inv_ids,
            });
        }
    }

    for (path of delta.modified.items) {
        if (mod := graph.dependencies.get(path)) {
            if (!isJsModule(mod)) { continue; }
            const mod_id: i64 = @intCast(try id_factory.getId(path));
            const wrapped = try wrapModuleForBundle(allocator, mod, id_factory, options);
            let inv_ids = std.ArrayListUnmanaged(i64).empty;
            let it = mod.inverse_dependencies.keyIterator();
            while (parent := it.next()) {
                try inv_ids.append(allocator, @intCast(try id_factory.getId(parent.*)));
            }
            try payload.modified.append(allocator, HmrModulePayload{
                module_id: mod_id,
                code: wrapped,
                source_url: path,
                source_mapping_url: "",
                inverse_dependencies: inv_ids,
            });
        }
    }

    for (path of delta.deleted.items) {
        const mod_id: i64 = @intCast(try id_factory.getId(path));
        try payload.deleted.append(allocator, mod_id);
    }

    return payload;
}

pub fn serializeHmrUpdateJson(allocator: std.mem.Allocator, payload: HmrUpdatePayload): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "{\"type\":\"update\",\"body\":{\"revisionId\":");
    try appendJsonString(allocator, &out, payload.revision_id);
    try out.appendSlice(allocator, ",\"isInitialUpdate\":");
    try out.appendSlice(allocator, if (payload.is_initial_update) "true" else "false");

    try out.appendSlice(allocator, ",\"added\":[");
    let ai: usize = 0;
    for (item of payload.added.items) {
        if (ai > 0) { try out.append(allocator, ','); }
        const id_s = try std.fmt.allocPrint(allocator, "{{\"module\":[{d},", .{item.module_id});
        defer allocator.free(id_s);
        try out.appendSlice(allocator, id_s);
        try appendJsonString(allocator, &out, item.code);
        try out.appendSlice(allocator, "],\"sourceURL\":");
        try appendJsonString(allocator, &out, item.source_url);
        try out.append(allocator, '}');
        ai += 1;
    }

    try out.appendSlice(allocator, "],\"modified\":[");
    let mi: usize = 0;
    for (item of payload.modified.items) {
        if (mi > 0) { try out.append(allocator, ','); }
        const id_s = try std.fmt.allocPrint(allocator, "{{\"module\":[{d},", .{item.module_id});
        defer allocator.free(id_s);
        try out.appendSlice(allocator, id_s);
        try appendJsonString(allocator, &out, item.code);
        try out.appendSlice(allocator, "],\"sourceURL\":");
        try appendJsonString(allocator, &out, item.source_url);
        try out.append(allocator, '}');
        mi += 1;
    }

    try out.appendSlice(allocator, "],\"deleted\":[");
    let di: usize = 0;
    for (did of payload.deleted.items) {
        if (di > 0) { try out.append(allocator, ','); }
        const ds = try std.fmt.allocPrint(allocator, "{d}", .{did});
        defer allocator.free(ds);
        try out.appendSlice(allocator, ds);
        di += 1;
    }
    try out.appendSlice(allocator, "]}}");

    return try out.toOwnedSlice(allocator);
}

// ---------------------------------------------------------------------------
// getAllFiles.js, getAssets.js, getExplodedSourceMap.js, getRamBundleInfo.js
// ---------------------------------------------------------------------------

pub fn getAllFiles(
    allocator: std.mem.Allocator,
    pre: []const GraphModule,
    graph: Graph,
): !std.ArrayListUnmanaged([]const u8) {
    let files = std.ArrayListUnmanaged([]const u8).empty;
    errdefer files.deinit(allocator);

    for (p of pre) {
        if (!p.is_virtual) {
            try files.append(allocator, p.path);
        }
    }
    let ordered = try graph.reorderGraph(allocator, GraphTraversalOptions{});
    defer ordered.deinit(allocator);
    for (fp of ordered.items) {
        try files.append(allocator, fp);
    }
    return files;
}

pub fn getGraphAssetPaths(
    allocator: std.mem.Allocator,
    graph: Graph,
): !std.ArrayListUnmanaged([]const u8) {
    let assets = std.ArrayListUnmanaged([]const u8).empty;
    errdefer assets.deinit(allocator);

    let ordered = try graph.reorderGraph(allocator, GraphTraversalOptions{});
    defer ordered.deinit(allocator);

    for (fp of ordered.items) {
        if (mod := graph.dependencies.get(fp)) {
            if (out := mod.getJsOutput()) {
                if (out.output_type == ModuleOutputType.JsModuleAsset) {
                    try assets.append(allocator, fp);
                }
            }
        }
    }
    return assets;
}

pub struct ExplodedSourceMapEntry {
    pub path: []const u8 = "",
    pub first_line_1based: usize = 1,
    pub map: []RawMappingTuple = &.{},
}

pub fn getExplodedSourceMap(
    allocator: std.mem.Allocator,
    pre: []const GraphModule,
    graph: Graph,
    id_factory: *ModuleIdFactory,
    options: SerializerOptions,
): !std.ArrayListUnmanaged(ExplodedSourceMapEntry) {
    let entries = std.ArrayListUnmanaged(ExplodedSourceMapEntry).empty;
    errdefer entries.deinit(allocator);

    let line_1based: usize = 1;
    for (p of pre) {
        if (out := p.getJsOutput()) {
            try entries.append(allocator, ExplodedSourceMapEntry{
                path: p.path,
                first_line_1based: line_1based,
                map: out.map,
            });
            line_1based += countLines(out.code);
        }
    }

    let ordered = try graph.reorderGraph(allocator, GraphTraversalOptions{});
    defer ordered.deinit(allocator);

    for (fp of ordered.items) {
        if (mod := graph.dependencies.get(fp)) {
            if (!isJsModule(mod)) { continue; }
            const wrapped = try wrapModuleForBundle(allocator, mod, id_factory, options);
            const js_out = try getJsOutput(mod);
            try entries.append(allocator, ExplodedSourceMapEntry{
                path: fp,
                first_line_1based: line_1based,
                map: js_out.map,
            });
            line_1based += countLines(wrapped);
        }
    }

    return entries;
}

/// Build RamBundleInfo splitting preloaded/startup modules vs lazy modules + groups.
pub fn getRamBundleInfo(
    allocator: std.mem.Allocator,
    entry_point: []const u8,
    pre: []const GraphModule,
    graph: Graph,
    id_factory: *ModuleIdFactory,
    preloaded_module_paths: []const []const u8,
    ram_group_heads: []const []const u8,
    options: SerializerOptions,
): !RamBundleInfo {
    let info = RamBundleInfo.init();
    errdefer info.deinit(allocator);

    // Pre modules
    for (p of pre) {
        if (out := p.getJsOutput()) {
            try info.pre.append(allocator, RamModuleEntry{
                id: -1,
                code: out.code,
                source_path: p.path,
                map: out.map,
            });
        }
    }

    let preloaded_set = std.StringHashMapUnmanaged(bool).empty;
    defer preloaded_set.deinit(allocator);
    try preloaded_set.put(allocator, entry_point, true);
    for (pp of preloaded_module_paths) {
        try preloaded_set.put(allocator, pp, true);
    }

    let ordered = try graph.reorderGraph(allocator, GraphTraversalOptions{});
    defer ordered.deinit(allocator);

    for (fp of ordered.items) {
        if (mod := graph.dependencies.get(fp)) {
            if (!isJsModule(mod)) { continue; }
            const mod_id: i64 = @intCast(try id_factory.getId(fp));
            const wrapped = try wrapModuleForBundle(allocator, mod, id_factory, options);
            const js_out = try getJsOutput(mod);
            const entry = RamModuleEntry{
                id: mod_id,
                code: wrapped,
                source_path: fp,
                map: js_out.map,
            };
            if (preloaded_set.contains(fp)) {
                try info.startup_modules.append(allocator, entry);
            } else {
                try info.lazy_modules.append(allocator, entry);
            }
        }
    }

    // Post scripts
    let entry_id_opt: i64? = null;
    if (graph.dependencies.contains(entry_point)) {
        entry_id_opt = @intCast(try id_factory.getId(entry_point));
    }
    let append_mods = try getAppendScripts(allocator, AppendScriptsOptions{
        entry_point_id: entry_id_opt,
        run_module: options.run_module,
        source_map_url: options.source_map_url,
        source_url: options.source_url,
        global_prefix: options.global_prefix,
    });
    defer append_mods.deinit(allocator);
    for (am of append_mods.items) {
        if (out := am.getJsOutput()) {
            try info.post.append(allocator, RamModuleEntry{
                id: -1,
                code: out.code,
                source_path: am.path,
                map: out.map,
            });
        }
    }

    // RAM groups: each group head gathers its transitive lazy dependencies
    for (head_path of ram_group_heads) {
        if (!graph.dependencies.contains(head_path)) { continue; }
        const root_id: i64 = @intCast(try id_factory.getId(head_path));
        let group = RamModuleGroup{
            root_id: root_id,
            member_ids: std.ArrayListUnmanaged(i64).empty,
        };
        let trans = try getTransitiveDependencies(allocator, head_path, graph);
        defer trans.deinit(allocator);
        for (tp of trans.items) {
            if (!preloaded_set.contains(tp)) {
                try group.member_ids.append(allocator, @intCast(try id_factory.getId(tp)));
            }
        }
        try info.groups.append(allocator, group);
    }

    return info;
}
