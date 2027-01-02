// packages/metro/src/server.cp — Metro HTTP Server, MultipartResponse, Symbolication, and HmrServer
// Ports:
//   - src/Server/MultipartResponse.js
//   - src/Server/symbolicate.js
//   - src/Server.js
//   - src/HmrServer.js
const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedAutoMap } from "cap:col";

import { strEq } from "cap:ascii";
import { ModuleIdFactory } from "../../metro-config/src/index.cp";
import {
    BasicSourceMap,
    MixedSourceMap,
    Consumer,
    createConsumer,
    parseBasicSourceMapJson,
} from "../../metro-source-map/src/index.cp";
import {
    SymbolicationOptions,
    createContext,
} from "../../metro-symbolicate/src/index.cp";
import {
    MetroError,
    KeyValue,
    BundleType,
    BundleOptions,
    SerializerOptions,
    MetroHttpRequest,
    MetroHttpResponse,
    InputStackFrame,
    SymbolicatedStackFrame,
    ReportEventType,
    ReportableEvent,
    RamBundleInfo,
    GraphTraversalOptions,
    appendJsonEscaped,
} from "./types.cp";
import { IncrementalBundler } from "./bundler.cp";
import {
    baseJSBundle,
    plainJSBundle,
    sourceMapString,
    hmrJSBundle,
    serializeHmrUpdateJson,
    getAllFiles,
    getGraphAssetPaths,
    getRamBundleInfo as serializeRamBundleInfo,
} from "./deltaBundler/serializers.cp";
import {
    splitBundleOptions,
    getGraphId,
    formatBundlingError,
    formatBundlingErrorJson,
    parseJsonBody,
    DEFAULT_MAX_JSON_BODY_BYTES,
} from "./lib/utils.cp";
import {
    parseRequestUrl,
    parseBundleOptionsFromBundleRequestUrl,
    RootUrlMap,
} from "./lib/urlAndRootMap.cp";
import { TerminalReporter } from "./lib/reporters.cp";
import { getAssetMimeType } from "./assets.cp";

// ---------------------------------------------------------------------------
// Server/MultipartResponse.js — HTTP multipart/mixed streaming response builder
// ---------------------------------------------------------------------------

pub const MULTIPART_BOUNDARY: []const u8 = "3beqjf3apnqeu3h5jqorms4i";

pub struct MultipartResponse {
    pub boundary: []const u8 = MULTIPART_BOUNDARY,
    pub buffer: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    pub ended: bool = false,

    pub static fn init(): MultipartResponse {
        return MultipartResponse{
            boundary: MULTIPART_BOUNDARY,
            buffer: OwnedBytes.init(std.heap.page_allocator),
            ended: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.buffer.deinit();
    }

    pub fn contentTypeHeader(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "multipart/mixed; boundary=\"{s}\"", .{_.boundary});
    }

    pub fn writeChunk(
        *_,
        allocator: std.mem.Allocator,
        headers: []const KeyValue,
        data: []const u8,
        is_last: bool,
    ): !void {
        if (_.buffer.capacity() == 0) { _.buffer.alloc = allocator; }
        const delim = try std.fmt.allocPrint(allocator, "\r\n--{s}\r\n", .{_.boundary});
        defer { unsafe { allocator.free(delim); } }
        try _.buffer.appendSlice(delim);

        for (h of headers) {
            const line = try std.fmt.allocPrint(allocator, "{s}: {s}\r\n", .{ h.key, h.value });
            defer { unsafe { allocator.free(line); } }
            try _.buffer.appendSlice(line);
        }
        try _.buffer.appendSlice("\r\n");
        try _.buffer.appendSlice(data);

        if (is_last) {
            const end_delim = try std.fmt.allocPrint(allocator, "\r\n--{s}--\r\n", .{_.boundary});
            defer { unsafe { allocator.free(end_delim); } }
            try _.buffer.appendSlice(end_delim);
            _.ended = true;
        }
    }

    pub fn writeProgressChunk(*_, allocator: std.mem.Allocator, done: usize, total: usize): !void {
        const json = try std.fmt.allocPrint(allocator, "{{\"done\":{d},\"total\":{d}}}", .{ done, total });
        defer { unsafe { allocator.free(json); } }
        const hdrs: [1]KeyValue = .{
            KeyValue.init("Content-Type", "application/json"),
        };
        try _.writeChunk(allocator, &hdrs, json, false);
    }
}

// ---------------------------------------------------------------------------
// Server/symbolicate.js — Stack trace symbolication via metro-source-map & metro-symbolicate
// ---------------------------------------------------------------------------

pub struct SymbolicationResult {
    pub stack: ManagedVec<SymbolicatedStackFrame> = ManagedVec<SymbolicatedStackFrame>.init(std.heap.page_allocator),
    pub code_frame: ([]u8)? = null,

    pub static fn init(): SymbolicationResult {
        return SymbolicationResult{
            stack: ManagedVec<SymbolicatedStackFrame>.init(std.heap.page_allocator),
            code_frame: null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.stack.deinit();
        if (cf := _.code_frame) {
            unsafe { allocator.free(cf); }
            _.code_frame = null;
        }
    }
}

/// Symbolicate stack frames against a BasicSourceMap JSON string.
pub fn symbolicateStack(
    allocator: std.mem.Allocator,
    frames: []const InputStackFrame,
    source_map_json: []const u8,
): !SymbolicationResult {
    let result = SymbolicationResult.init();
    result.stack.alloc = allocator;
    errdefer result.deinit(allocator);

    const parsed_map = parseBasicSourceMapJson(allocator, source_map_json) catch {
        // Fallback: return original frames unchanged if map fails to parse
        for (f of frames) {
            try result.stack.push(SymbolicatedStackFrame{
                file: f.file,
                method_name: f.method_name,
                line_number: f.line_number,
                column: f.column,
                collapse: f.collapse,
            });
        }
        return result;
    };

    let ctx = try createContext(allocator, MixedSourceMap.fromBasic(parsed_map), SymbolicationOptions{});
    defer ctx.deinit();

    for (f of frames) {
        if (f.line_number != null && f.column != null) {
            const orig_opt = ctx.getOriginalPositionDetailsFor(
                @as(i32, @intCast(f.line_number.?)),
                @as(i32, @intCast(f.column.?)),
                null,
            ) catch null;
            if (orig := orig_opt) {
                if (orig.source != null) {
                    try result.stack.push(SymbolicatedStackFrame{
                        file: orig.source,
                        method_name: orig.name ?? f.method_name,
                        line_number: if (l := orig.line) @as(u32, @intCast(l)) else f.line_number,
                        column: if (c := orig.column) @as(u32, @intCast(c)) else f.column,
                        collapse: f.collapse,
                    });
                    continue;
                }
            }
        }
        try result.stack.push(SymbolicatedStackFrame{
            file: f.file,
            method_name: f.method_name,
            line_number: f.line_number,
            column: f.column,
            collapse: f.collapse,
        });
    }

    return result;
}

pub fn serializeSymbolicationResultJson(allocator: std.mem.Allocator, res: SymbolicationResult): ![]u8 {
    let out = OwnedBytes.init(allocator);

    try out.appendSlice("{\"stack\":[");
    let i: usize = 0;
    for (f of res.stack.items) {
        if (i > 0) { try out.appendByte(','); }
        try out.appendSlice("{\"file\":");
        if (fp := f.file) {
            try appendJsonEscaped(&out, fp);
        } else {
            try out.appendSlice("null");
        }
        try out.appendSlice(",\"methodName\":");
        try appendJsonEscaped(&out, f.method_name);
        try out.appendSlice(",\"lineNumber\":");
        if (ln := f.line_number) {
            const s = try std.fmt.allocPrint(allocator, "{d}", .{ln});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(s);
        } else {
            try out.appendSlice("null");
        }
        try out.appendSlice(",\"column\":");
        if (col := f.column) {
            const s = try std.fmt.allocPrint(allocator, "{d}", .{col});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(s);
        } else {
            try out.appendSlice("null");
        }
        try out.appendSlice(",\"collapse\":");
        try out.appendSlice(if (f.collapse) "true" else "false");
        try out.appendByte('}');
        i += 1;
    }
    try out.appendSlice("],\"codeFrame\":null}");
    return try out.toOwnedSlice();
}

// ---------------------------------------------------------------------------
// Server.js — Metro HTTP Bundle Server
// ---------------------------------------------------------------------------

pub const DELTA_ID_HEADER: []const u8 = "X-Metro-Delta-ID";
pub const FILES_CHANGED_COUNT_HEADER: []const u8 = "X-Metro-Files-Changed-Count";
pub const PACKAGER_STATUS_RUNNING: []const u8 = "packager-status:running";

pub const DEFAULT_BUNDLE_OPTIONS: BundleOptions = BundleOptions{
    bundle_type: BundleType.Bundle,
    dev: true,
    exclude_source: false,
    hot: false,
    inline_source_map: false,
    lazy: false,
    minify: false,
    modules_only: false,
    platform: null,
    run_module: true,
    shallow: false,
    source_paths: "absolute",
    unstable_transform_profile: "default",
};

pub struct MetroServer {
    pub project_root: []const u8 = "/",
    pub server_root: []const u8 = "/",
    pub incremental_bundler: *IncrementalBundler,
    pub id_factory: ModuleIdFactory,
    pub root_url_map: RootUrlMap,
    pub reporter: TerminalReporter = TerminalReporter.init(),
    pub platforms: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub next_build_id: u64 = 1,
    pub port: u16 = 8081,

    pub static fn init(
        allocator: std.mem.Allocator,
        project_root: []const u8,
        incremental_bundler: *IncrementalBundler,
        port: u16,
    ): !MetroServer {
        let srv = MetroServer{
            project_root: project_root,
            server_root: project_root,
            incremental_bundler: incremental_bundler,
            id_factory: ModuleIdFactory.init(allocator),
            root_url_map: RootUrlMap.init(project_root, project_root),
            reporter: TerminalReporter.init(),
            platforms: ManagedVec<[]const u8>.init(allocator),
            next_build_id: 1,
            port: port,
        };
        try srv.platforms.push("ios");
        try srv.platforms.push("android");
        try srv.platforms.push("web");
        try srv.platforms.push("native");
        return srv;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.id_factory.deinit();
        _.root_url_map.deinit(allocator);
        _.reporter.deinit(allocator);
        _.platforms.deinit();
    }

    pub fn getBundler(*_): *IncrementalBundler {
        return _.incremental_bundler;
    }

    /// Resolve an entry file path from bundle options using DependencyGraph.
    fn resolveEntryFile(*_, allocator: std.mem.Allocator, options: BundleOptions): ![]const u8 {
        const res = try _.incremental_bundler.bundler.dep_graph.resolveDependency(
            allocator,
            _.project_root,
            options.entry_file,
            options.platform,
        );
        return res.file_path;
    }

    /// Build or retrieve a cached GraphRevision for the given BundleOptions.
    pub fn getOrCreateRevision(
        *_,
        allocator: std.mem.Allocator,
        options: BundleOptions,
    ): ![]const u8 {
        const split = splitBundleOptions(options);
        const abs_entry = try _.resolveEntryFile(allocator, options);
        const graph_id = try getGraphId(
            allocator,
            abs_entry,
            split.transform_options,
            split.resolver_options,
            split.graph_options.shallow,
            split.graph_options.lazy,
        );
        defer { unsafe { allocator.free(graph_id); } }

        if (existing := _.incremental_bundler.getRevisionByGraphId(graph_id)) {
            const updated = try _.incremental_bundler.updateGraph(allocator, existing.id, false);
            return updated.revision_id;
        }

        const init_res = try _.incremental_bundler.initializeGraph(
            allocator,
            abs_entry,
            split.transform_options,
            split.resolver_options,
            split.graph_options,
        );
        return init_res.revision_id;
    }

    /// Programmatic bundle build (`Server.build`).
    pub fn build(
        *_,
        allocator: std.mem.Allocator,
        options: BundleOptions,
    ): !struct { code: []u8, map: []u8, revision_id: []const u8 } {
        const build_id = try std.fmt.allocPrint(allocator, "{d}", .{_.next_build_id});
        _.next_build_id += 1;

        try _.reporter.update(allocator, ReportableEvent{
            event_type: ReportEventType.BundleBuildStarted,
            build_id: build_id,
            bundle_entry_file: options.entry_file,
            bundle_platform: options.platform,
            bundle_dev: options.dev,
        });

        const rev_id = try _.getOrCreateRevision(allocator, options);
        const rev = _.incremental_bundler.getRevision(rev_id) ?? return MetroError.RevisionNotFound;
        const graph = try _.incremental_bundler.getGraphForRevision(rev_id);

        const ser_opts = SerializerOptions{
            dev: options.dev,
            exclude_source: options.exclude_source,
            inline_source_map: options.inline_source_map,
            modules_only: options.modules_only,
            project_root: _.project_root,
            server_root: _.server_root,
            run_module: options.run_module,
            source_map_url: options.source_map_url,
            source_url: options.source_url,
            global_prefix: _.incremental_bundler.global_prefix,
        };

        const code = try plainJSBundle(allocator, rev.entry_file, rev.pre.items, graph.*, &_.id_factory, ser_opts);
        const map = try sourceMapString(allocator, rev.pre.items, graph.*, &_.id_factory, ser_opts);

        try _.reporter.update(allocator, ReportableEvent{
            event_type: ReportEventType.BundleBuildDone,
            build_id: build_id,
            bundle_entry_file: options.entry_file,
            bundle_platform: options.platform,
            bundle_dev: options.dev,
        });

        return .{ .code = code, .map = map, .revision_id = rev_id };
    }

    /// Return ordered list of all dependency file paths (`Server.getOrderedDependencyPaths`).
    pub fn getOrderedDependencyPaths(
        *_,
        allocator: std.mem.Allocator,
        options: BundleOptions,
    ): !ManagedVec<[]const u8> {
        const rev_id = try _.getOrCreateRevision(allocator, options);
        const rev = _.incremental_bundler.getRevision(rev_id) ?? return MetroError.RevisionNotFound;
        const graph = try _.incremental_bundler.getGraphForRevision(rev_id);
        return try getAllFiles(allocator, rev.pre.items, graph.*);
    }

    /// Return RAM bundle info (`Server.getRamBundleInfo`).
    pub fn getRamBundleInfo(
        *_,
        allocator: std.mem.Allocator,
        options: BundleOptions,
        preloaded_paths: []const []const u8,
        ram_group_heads: []const []const u8,
    ): !RamBundleInfo {
        const rev_id = try _.getOrCreateRevision(allocator, options);
        const rev = _.incremental_bundler.getRevision(rev_id) ?? return MetroError.RevisionNotFound;
        const graph = try _.incremental_bundler.getGraphForRevision(rev_id);

        const ser_opts = SerializerOptions{
            dev: options.dev,
            exclude_source: options.exclude_source,
            inline_source_map: false,
            modules_only: options.modules_only,
            project_root: _.project_root,
            server_root: _.server_root,
            run_module: options.run_module,
            source_map_url: options.source_map_url,
            source_url: options.source_url,
            global_prefix: _.incremental_bundler.global_prefix,
        };

        return try serializeRamBundleInfo(
            allocator,
            rev.entry_file,
            rev.pre.items,
            graph.*,
            &_.id_factory,
            preloaded_paths,
            ram_group_heads,
            ser_opts,
        );
    }

    /// Process an incoming HTTP request (`Server.processRequest`).
    pub fn processRequest(
        *_,
        allocator: std.mem.Allocator,
        req: MetroHttpRequest,
    ): !MetroHttpResponse {
        let res = MetroHttpResponse.init();
        errdefer res.deinit(allocator);

        let parsed = try parseRequestUrl(allocator, req.url);
        defer parsed.deinit(allocator);

        // 1. Health check: `/status`
        if (strEq(parsed.pathname, "/status")) {
            res.status_code = 200;
            try res.setHeader(allocator, "Content-Type", "text/plain");
            try res.write(allocator, PACKAGER_STATUS_RUNNING);
            return res;
        }

        // 2. Symbolication endpoint: `POST /symbolicate`
        if (strEq(parsed.pathname, "/symbolicate")) {
            if (!strEq(req.method, "POST")) {
                res.status_code = 405;
                try res.write(allocator, "Method Not Allowed");
                return res;
            }
            return try _.handleSymbolicateRequest(allocator, req.body);
        }

        // 3. Static assets: `/assets/...`
        if (std.mem.startsWith(u8, parsed.pathname, "/assets/")) {
            return try _.handleAssetRequest(allocator, parsed.pathname);
        }

        // 4. Bundle / SourceMap / Assets list requests (`*.bundle`, `*.map`, `*.assets`)
        const opts = try parseBundleOptionsFromBundleRequestUrl(allocator, req.url, _.platforms.items);
        switch (opts.bundle_type) {
            BundleType.Bundle => {
                const built = _.build(allocator, opts) catch |e| {
                    return try _.buildErrorResponse(allocator, 500, "BundlingError", @errorName(e));
                };
                res.status_code = 200;
                try res.setHeader(allocator, "Content-Type", "application/javascript; charset=UTF-8");
                try res.setHeader(allocator, DELTA_ID_HEADER, built.revision_id);
                const chg_str = try std.fmt.allocPrint(allocator, "{d}", .{_.incremental_bundler.bundler.dep_graph.file_change_count});
                try res.setHeader(allocator, FILES_CHANGED_COUNT_HEADER, chg_str);
                try res.write(allocator, built.code);
                return res;
            },
            BundleType.Map => {
                const built = _.build(allocator, opts) catch |e| {
                    return try _.buildErrorResponse(allocator, 500, "SourceMapError", @errorName(e));
                };
                res.status_code = 200;
                try res.setHeader(allocator, "Content-Type", "application/json; charset=UTF-8");
                try res.write(allocator, built.map);
                return res;
            },
            BundleType.Assets => {
                const rev_id = _.getOrCreateRevision(allocator, opts) catch |e| {
                    return try _.buildErrorResponse(allocator, 500, "AssetsError", @errorName(e));
                };
                const graph = try _.incremental_bundler.getGraphForRevision(rev_id);
                let assets = try getGraphAssetPaths(allocator, graph.*);
                defer assets.deinit();

                let json = OwnedBytes.init(allocator);
                try json.appendByte('[');
                let ai: usize = 0;
                for (a of assets.items) {
                    if (ai > 0) { try json.appendByte(','); }
                    try appendJsonEscaped(&json, a);
                    ai += 1;
                }
                try json.appendByte(']');
                res.status_code = 200;
                try res.setHeader(allocator, "Content-Type", "application/json");
                try res.write(allocator, json.items);
                return res;
            },
            else => {
                return try _.buildErrorResponse(allocator, 404, "NotFoundError", "Unsupported bundle request type");
            },
        }
    }

    fn handleAssetRequest(*_, allocator: std.mem.Allocator, pathname: []const u8): !MetroHttpResponse {
        let res = MetroHttpResponse.init();
        errdefer res.deinit(allocator);

        const rel = pathname["/assets/".len..];
        const abs = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ _.project_root, rel });
        defer { unsafe { allocator.free(abs); } }

        if (content := _.incremental_bundler.bundler.dep_graph.getFileContent(abs)) {
            res.status_code = 200;
            let ext: []const u8 = "";
            if (dot := std.mem.lastIndexOfScalar(u8, rel, '.')) {
                ext = rel[dot + 1 ..];
            }
            try res.setHeader(allocator, "Content-Type", getAssetMimeType(ext));
            try res.write(allocator, content);
            return res;
        }
        res.status_code = 404;
        try res.setHeader(allocator, "Content-Type", "text/plain");
        try res.write(allocator, "Asset not found");
        return res;
    }

    fn handleSymbolicateRequest(*_, allocator: std.mem.Allocator, body: []const u8): !MetroHttpResponse {
        let res = MetroHttpResponse.init();
        errdefer res.deinit(allocator);

        let parsed = parseJsonBody(allocator, body, DEFAULT_MAX_JSON_BODY_BYTES) catch {
            return try _.buildErrorResponse(allocator, 400, "InvalidJson", "Invalid JSON body for /symbolicate");
        };
        defer parsed.deinit();

        let frames = ManagedVec<InputStackFrame>.init(allocator);

        if (parsed.value == .object) {
            if (stack_val := parsed.value.object.get("stack")) {
                if (stack_val == .array) {
                    for (item of stack_val.array.items) {
                        if (item != .object) { continue; }
                        let f = InputStackFrame{};
                        if (v := item.object.get("file")) {
                            if (v == .string) { f.file = v.string; }
                        }
                        if (v := item.object.get("methodName")) {
                            if (v == .string) { f.method_name = v.string; }
                        }
                        if (v := item.object.get("lineNumber")) {
                            if (v == .integer && v.integer >= 0) { f.line_number = @intCast(v.integer); }
                        }
                        if (v := item.object.get("column")) {
                            if (v == .integer && v.integer >= 0) { f.column = @intCast(v.integer); }
                        }
                        try frames.push(f);
                    }
                }
            }
        }

        // Use most recent revision's source map if available
        let sm_json: []const u8 = "{\"version\":3,\"sources\":[],\"names\":[],\"mappings\":\"\"}";
        let rev_slot: usize = 0;
        while (rev_slot < _.incremental_bundler.revisions_by_id.slotCount()) : (rev_slot += 1) {
            if (_.incremental_bundler.revisions_by_id.isOccupied(rev_slot)) {
                const rev = _.incremental_bundler.revisions_by_id.valueAt(rev_slot);
                if (graph := _.incremental_bundler.getGraphForRevision(rev.id) catch null) {
                    if (gen_sm := sourceMapString(allocator, rev.pre.items, graph.*, &_.id_factory, SerializerOptions{
                        project_root: _.project_root,
                        server_root: _.server_root,
                    }) catch null) {
                        sm_json = gen_sm;
                    }
                }
                break;
            }
        }

        let sym_res = try symbolicateStack(allocator, frames.items, sm_json);
        defer sym_res.deinit(allocator);
        const out_json = try serializeSymbolicationResultJson(allocator, sym_res);
        defer { unsafe { allocator.free(out_json); } }

        res.status_code = 200;
        try res.setHeader(allocator, "Content-Type", "application/json");
        try res.write(allocator, out_json);
        return res;
    }

    fn buildErrorResponse(
        allocator: std.mem.Allocator,
        status: u16,
        err_type: []const u8,
        msg: []const u8,
    ): !MetroHttpResponse {
        let res = MetroHttpResponse.init();
        errdefer res.deinit(allocator);
        res.status_code = status;
        const formatted = try formatBundlingError(allocator, err_type, msg, null, null, null, null);
        const json = try formatBundlingErrorJson(allocator, formatted);
        defer { unsafe { allocator.free(json); } }
        try res.setHeader(allocator, "Content-Type", "application/json");
        try res.write(allocator, json);
        return res;
    }
}

// ---------------------------------------------------------------------------
// HmrServer.js — Hot Module Replacement WebSocket coordinator
// ---------------------------------------------------------------------------

pub struct HmrClientState {
    pub id: u64 = 0,
    pub opted_into_hmr: bool = false,
    pub revision_ids: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub outbox: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub static fn init(id: u64): HmrClientState {
        return HmrClientState{
            id: id,
            opted_into_hmr: false,
            revision_ids: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            outbox: ManagedVec<[]u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.revision_ids.deinit();
        for (m of _.outbox.items) {
            unsafe { allocator.free(m); }
        }
        _.outbox.deinit();
    }

    pub fn pushMessage(*_, allocator: std.mem.Allocator, json_msg: []const u8): !void {
        if (_.outbox.capacity() == 0) { _.outbox.alloc = allocator; }
        try _.outbox.push(try unsafe { allocator.dupe(u8, json_msg) });
    }
}

pub struct HmrServer {
    pub project_root: []const u8 = "/",
    pub incremental_bundler: *IncrementalBundler,
    pub id_factory: *ModuleIdFactory,
    pub clients: ManagedAutoMap<u64, *HmrClientState> = ManagedAutoMap<u64, *HmrClientState>.init(std.heap.page_allocator),
    pub next_client_id: u64 = 1,
    pub platforms: []const []const u8 = &.{ "ios", "android", "web", "native" },

    pub static fn init(
        project_root: []const u8,
        incremental_bundler: *IncrementalBundler,
        id_factory: *ModuleIdFactory,
    ): HmrServer {
        return HmrServer{
            project_root: project_root,
            incremental_bundler: incremental_bundler,
            id_factory: id_factory,
            clients: ManagedAutoMap<u64, *HmrClientState>.init(std.heap.page_allocator),
            next_client_id: 1,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let slot: usize = 0;
        while (slot < _.clients.slotCount()) : (slot += 1) {
            if (_.clients.isOccupied(slot)) {
                const c = _.clients.valueAt(slot);
                c.deinit(allocator);
                unsafe { allocator.destroy(c); }
            }
        }
        _.clients.deinit();
    }

    pub fn onClientConnect(*_, allocator: std.mem.Allocator): !u64 {
        const cid = _.next_client_id;
        _.next_client_id += 1;
        let client = try unsafe { allocator.create(HmrClientState) };
        client.* = HmrClientState.init(cid);
        if (_.clients.capacity() == 0) { _.clients.alloc = allocator; }
        try _.clients.put(cid, client);
        return cid;
    }

    pub fn onClientDisconnect(*_, allocator: std.mem.Allocator, client_id: u64) {
        if (client := _.clients.fetchRemove(client_id)) {
            client.deinit(allocator);
            unsafe { allocator.destroy(client); }
        }
    }

    /// Register a bundle entry point URL for an HMR client and send initial `bundle-registered` confirmation.
    pub fn registerEntryPoint(
        *_,
        allocator: std.mem.Allocator,
        client_id: u64,
        request_url: []const u8,
    ): ![]const u8 {
        let client = _.clients.get(client_id) ?? return MetroError.ClientNotFound;
        const opts = try parseBundleOptionsFromBundleRequestUrl(allocator, request_url, _.platforms);
        const split = splitBundleOptions(opts);
        const resolved = try _.incremental_bundler.bundler.dep_graph.resolveDependency(
            allocator,
            _.project_root,
            split.entry_file,
            split.transform_options.platform,
        );
        const graph_id = try getGraphId(
            allocator,
            resolved.file_path,
            split.transform_options,
            split.resolver_options,
            split.graph_options.shallow,
            split.graph_options.lazy,
        );
        defer { unsafe { allocator.free(graph_id); } }

        let rev_id: []const u8 = "";
        if (existing := _.incremental_bundler.getRevisionByGraphId(graph_id)) {
            rev_id = existing.id;
        } else {
            const init_res = try _.incremental_bundler.initializeGraph(
                allocator,
                resolved.file_path,
                split.transform_options,
                split.resolver_options,
                split.graph_options,
            );
            rev_id = init_res.revision_id;
        }

        if (client.revision_ids.capacity() == 0) { client.revision_ids.alloc = allocator; }
        try client.revision_ids.push(rev_id);
        client.opted_into_hmr = true;
        try client.pushMessage(allocator, "{\"type\":\"bundle-registered\"}");
        return rev_id;
    }

    /// Handle a file change event and broadcast HMR update-start / update / update-done messages to subscribed clients.
    pub fn onFileChange(*_, allocator: std.mem.Allocator, file_path: []const u8): !usize {
        try _.incremental_bundler.delta_bundler.notifyFileChanged(allocator, file_path);

        let notified_clients: usize = 0;
        let slot: usize = 0;
        while (slot < _.clients.slotCount()) : (slot += 1) {
            if (!_.clients.isOccupied(slot)) { continue; }
            let client = _.clients.valueAt(slot);
            if (!client.opted_into_hmr || client.revision_ids.items.len == 0) {
                continue;
            }
            let idx: usize = 0;
            for (rev_id of client.revision_ids.items) {
                const updated = try _.incremental_bundler.updateGraph(allocator, rev_id, false);
                if (updated.delta.isEmpty()) {
                    idx += 1;
                    continue;
                }
                client.revision_ids.items[idx] = updated.revision_id;
                idx += 1;

                const graph = try _.incremental_bundler.getGraphForRevision(updated.revision_id);
                let payload = try hmrJSBundle(
                    allocator,
                    updated.delta,
                    graph.*,
                    _.id_factory,
                    updated.revision_id,
                    false,
                    SerializerOptions{
                        dev: true,
                        project_root: _.project_root,
                        server_root: _.project_root,
                    },
                );
                defer payload.deinit(allocator);

                const update_json = try serializeHmrUpdateJson(allocator, payload);
                defer { unsafe { allocator.free(update_json); } }

                try client.pushMessage(allocator, "{\"type\":\"update-start\",\"body\":{\"isInitialUpdate\":false}}");
                try client.pushMessage(allocator, update_json);
                try client.pushMessage(allocator, "{\"type\":\"update-done\"}");
                notified_clients += 1;
            }
        }
        return notified_clients;
    }

    pub fn getClientOutbox(client_id: u64): ![]const []u8 {
        let client = _.clients.get(client_id) ?? return MetroError.ClientNotFound;
        return client.outbox.items;
    }
}
