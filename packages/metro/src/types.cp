// packages/metro/src/types.cp — Core Metro bundler types, errors, options, graph, and server structures
const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import { strEq } from "cap:ascii";
import { RawMappingTuple, BasicSourceMap, MixedSourceMap } from "../../metro-source-map/src/index.cp";
import { MetroConfig } from "../../metro-config/src/index.cp";
import { TransformDependency, TransformOutput, TransformResult } from "../../metro-transform-worker/src/index.cp";

pub err MetroError {
    OutOfMemory,
    InvalidConfig,
    InvalidUrl,
    InvalidOption,
    InvalidJson,
    InvalidRequireCall,
    InvalidRamBundle,
    InvalidImage,
    UnsupportedImageFormat,
    GraphNotFound,
    RevisionNotFound,
    ResourceNotFound,
    UnableToResolve,
    AmbiguousModuleResolution,
    PackageResolutionError,
    TransformFailed,
    BundlingFailed,
    SerializationFailed,
    SymbolicationFailed,
    AssetNotFound,
    IoFailure,
    ClientNotFound,
    ReservedStringFound,
    CircularDependency,
    MethodNotAllowed,
    BadRequest,
    InternalError,
}

/// Represents a Metro GraphNotFoundError (src/IncrementalBundler/GraphNotFoundError.js).
pub struct GraphNotFoundError {
    pub graph_id: []const u8,
    pub message: []u8,

    pub static fn init(allocator: std.mem.Allocator, graph_id: []const u8): !GraphNotFoundError {
        const msg = try std.fmt.allocPrint(allocator, "The graph `{s}` was not found.", .{graph_id});
        return GraphNotFoundError{
            graph_id: try unsafe { allocator.dupe(u8, graph_id) },
            message: msg,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.message.len > 0) {
            unsafe { allocator.free(_.message); }
            _.message = &.{};
        }
        if (_.graph_id.len > 0) {
            unsafe { allocator.free(_.graph_id); }
            _.graph_id = "";
        }
    }
}

/// Represents a Metro RevisionNotFoundError (src/IncrementalBundler/RevisionNotFoundError.js).
pub struct RevisionNotFoundError {
    pub revision_id: []const u8,
    pub message: []u8,

    pub static fn init(allocator: std.mem.Allocator, revision_id: []const u8): !RevisionNotFoundError {
        const msg = try std.fmt.allocPrint(allocator, "The revision `{s}` was not found.", .{revision_id});
        return RevisionNotFoundError{
            revision_id: try unsafe { allocator.dupe(u8, revision_id) },
            message: msg,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.message.len > 0) {
            unsafe { allocator.free(_.message); }
            _.message = &.{};
        }
        if (_.revision_id.len > 0) {
            unsafe { allocator.free(_.revision_id); }
            _.revision_id = "";
        }
    }
}

/// Represents a Metro ResourceNotFoundError (src/IncrementalBundler/ResourceNotFoundError.js).
pub struct ResourceNotFoundError {
    pub resource_path: []const u8,
    pub status: u16 = 404,
    pub message: []u8,

    pub static fn init(allocator: std.mem.Allocator, resource_path: []const u8): !ResourceNotFoundError {
        const msg = try std.fmt.allocPrint(allocator, "The resource `{s}` was not found.", .{resource_path});
        return ResourceNotFoundError{
            resource_path: try unsafe { allocator.dupe(u8, resource_path) },
            status: 404,
            message: msg,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.message.len > 0) {
            unsafe { allocator.free(_.message); }
            _.message = &.{};
        }
        if (_.resource_path.len > 0) {
            unsafe { allocator.free(_.resource_path); }
            _.resource_path = "";
        }
    }
}

/// Key-value pair used for custom transform/resolver options and HTTP headers.
pub struct KeyValue {
    pub key: []const u8 = "",
    pub value: []const u8 = "",

    pub static fn init(key: []const u8, value: []const u8): KeyValue {
        return KeyValue{ key: key, value: value };
    }
}

/// Source code location (1-based line, 0-based column).
pub struct SourceLocation {
    pub start_line: u32 = 1,
    pub start_column: u32 = 0,
    pub end_line: u32 = 1,
    pub end_column: u32 = 0,
}

/// Metro bundle request type (src/shared/types.js).
pub enum BundleType {
    Bundle = 0,
    Map = 1,
    Delta = 2,
    Assets = 3,
    Source = 4,
    Include = 5,
    RamBundle = 6,
    ExplodedSourceMap = 7,
}

pub fn bundleTypeToString(bt: BundleType): []const u8 {
    return switch (bt) {
        BundleType.Bundle => "bundle",
        BundleType.Map => "map",
        BundleType.Delta => "delta",
        BundleType.Assets => "assets",
        BundleType.Source => "source",
        BundleType.Include => "include",
        BundleType.RamBundle => "ram",
        BundleType.ExplodedSourceMap => "exploded",
    };
}

pub fn parseBundleType(s: []const u8): BundleType? {
    if (strEq(s, "bundle")) { return BundleType.Bundle; }
    if (strEq(s, "map")) { return BundleType.Map; }
    if (strEq(s, "delta")) { return BundleType.Delta; }
    if (strEq(s, "assets")) { return BundleType.Assets; }
    if (strEq(s, "source")) { return BundleType.Source; }
    if (strEq(s, "include")) { return BundleType.Include; }
    if (strEq(s, "ram")) { return BundleType.RamBundle; }
    return null;
}

/// Metro module output kind (JS module, JS script, JS asset, or virtual).
pub enum ModuleOutputType {
    JsModule = 0,
    JsModuleAsset = 1,
    JsScript = 2,
    JsScriptVirtual = 3,
    JsModuleVirtual = 4,
}

pub fn moduleOutputTypeToString(t: ModuleOutputType): []const u8 {
    return switch (t) {
        ModuleOutputType.JsModule => "js/module",
        ModuleOutputType.JsModuleAsset => "js/module/asset",
        ModuleOutputType.JsScript => "js/script",
        ModuleOutputType.JsScriptVirtual => "js/script/virtual",
        ModuleOutputType.JsModuleVirtual => "js/module/virtual",
    };
}

pub fn isJsModuleType(t: ModuleOutputType): bool {
    return t == ModuleOutputType.JsModule ||
        t == ModuleOutputType.JsModuleAsset ||
        t == ModuleOutputType.JsModuleVirtual;
}

pub fn isJsScriptType(t: ModuleOutputType): bool {
    return t == ModuleOutputType.JsScript || t == ModuleOutputType.JsScriptVirtual;
}

/// Async dependency kind matching Metro's collectDependencies asyncType.
pub enum AsyncDepType {
    None = 0,
    Async = 1,
    Prefetch = 2,
    Weak = 3,
}

pub fn asyncDepTypeToString(t: AsyncDepType): ([]const u8)? {
    return switch (t) {
        AsyncDepType.None => null,
        AsyncDepType.Async => "async",
        AsyncDepType.Prefetch => "prefetch",
        AsyncDepType.Weak => "weak",
    };
}

/// Require context mode for webpack-compatible require.context().
pub enum RequireContextMode {
    Sync = 0,
    Eager = 1,
    Lazy = 2,
    LazyOnce = 3,
}

pub fn requireContextModeToString(m: RequireContextMode): []const u8 {
    return switch (m) {
        RequireContextMode.Sync => "sync",
        RequireContextMode.Eager => "eager",
        RequireContextMode.Lazy => "lazy",
        RequireContextMode.LazyOnce => "lazy-once",
    };
}

pub fn parseRequireContextMode(s: []const u8): RequireContextMode? {
    if (strEq(s, "sync")) { return RequireContextMode.Sync; }
    if (strEq(s, "eager")) { return RequireContextMode.Eager; }
    if (strEq(s, "lazy")) { return RequireContextMode.Lazy; }
    if (strEq(s, "lazy-once")) { return RequireContextMode.LazyOnce; }
    return null;
}

/// Require context parameters attached to a dependency.
pub struct RequireContextParams {
    pub recursive: bool = true,
    pub filter_pattern: []const u8 = ".*",
    pub mode: RequireContextMode = RequireContextMode.Sync,
}

/// Detailed metadata for a single dependency edge discovered in a module.
pub struct DependencyEdgeData {
    pub key: []const u8 = "",
    pub async_type: AsyncDepType = AsyncDepType.None,
    pub is_esm_import: bool = false,
    pub is_optional: bool = false,
    pub context_params: RequireContextParams? = null,
    pub locs: []SourceLocation = &.{},
}

/// A resolved (or unresolved optional) dependency edge in the Metro Graph.
pub struct GraphDependency {
    pub absolute_path: []const u8 = "",
    pub name: []const u8 = "",
    pub is_resolved: bool = true,
    pub data: DependencyEdgeData = DependencyEdgeData{},
}

/// Single output artifact produced by transforming a module.
pub struct MixedOutput {
    pub output_type: ModuleOutputType = ModuleOutputType.JsModule,
    pub code: []const u8 = "",
    pub line_count: usize = 1,
    pub map: []RawMappingTuple = &.{},
    pub function_map_json: ([]const u8)? = null,
    pub is_es_module: bool = false,
    pub has_cjs_exports: bool = false,
}

/// A node in Metro's DeltaBundler Graph.
pub struct GraphModule {
    pub path: []const u8 = "",
    pub dependencies: ManagedStringMap<GraphDependency> = ManagedStringMap<GraphDependency>.init(std.heap.page_allocator),
    pub dependency_order: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub inverse_dependencies: ManagedStringMap<usize> = ManagedStringMap<usize>.init(std.heap.page_allocator),
    pub output: ManagedVec<MixedOutput> = ManagedVec<MixedOutput>.init(std.heap.page_allocator),
    pub sha1: ([]const u8)? = null,
    pub is_virtual: bool = false,

    pub static fn init(path: []const u8): GraphModule {
        return GraphModule{
            path: path,
            dependencies: ManagedStringMap<GraphDependency>.init(std.heap.page_allocator),
            dependency_order: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            inverse_dependencies: ManagedStringMap<usize>.init(std.heap.page_allocator),
            output: ManagedVec<MixedOutput>.init(std.heap.page_allocator),
            sha1: null,
            is_virtual: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.dependencies.deinit();
        _.dependency_order.deinit();
        _.inverse_dependencies.deinit();
        _.output.deinit();
    }

    pub fn addDependency(*_, allocator: std.mem.Allocator, dep: GraphDependency): !void {
        const key = if (dep.data.key.len > 0) dep.data.key else dep.name;
        if (_.dependencies.capacity() == 0) { _.dependencies.alloc = allocator; }
        if (_.dependency_order.capacity() == 0) { _.dependency_order.alloc = allocator; }
        if (!_.dependencies.contains(key)) {
            try _.dependency_order.push(key);
        }
        try _.dependencies.put(key, dep);
    }

    pub fn addInverseDependency(*_, allocator: std.mem.Allocator, parent_path: []const u8): !void {
        if (_.inverse_dependencies.capacity() == 0) { _.inverse_dependencies.alloc = allocator; }
        if (existing := _.inverse_dependencies.getPtr(parent_path)) {
            existing.* += 1;
        } else {
            try _.inverse_dependencies.put(parent_path, 1);
        }
    }

    pub fn removeInverseDependency(*_, parent_path: []const u8): bool {
        if (existing := _.inverse_dependencies.getPtr(parent_path)) {
            if (existing.* <= 1) {
                * = _.inverse_dependencies.remove(parent_path);
                return true;
            }
            existing.* -= 1;
            return false;
        }
        return false;
    }

    pub fn inverseDependencyCount(): usize {
        return _.inverse_dependencies.count();
    }

    pub fn getJsOutput(): MixedOutput? {
        for (out of _.output.items) {
            if (isJsModuleType(out.output_type) || isJsScriptType(out.output_type)) {
                return out;
            }
        }
        return null;
    }
}

/// Transform options passed through Metro's bundler pipeline.
pub struct MetroTransformOptions {
    pub custom_transform_options: []const KeyValue = &.{},
    pub dev: bool = true,
    pub experimental_import_support: bool = false,
    pub hot: bool = false,
    pub inline_platform: bool = true,
    pub inline_requires: bool = false,
    pub minify: bool = false,
    pub platform: ([]const u8)? = null,
    pub type_kind: []const u8 = "module",
    pub unstable_transform_profile: []const u8 = "default",
}

/// Resolver options passed through Metro's bundler pipeline.
pub struct MetroResolverOptions {
    pub custom_resolver_options: []const KeyValue = &.{},
    pub dev: bool = true,
}

/// Graph traversal options.
pub struct GraphTraversalOptions {
    pub lazy: bool = false,
    pub shallow: bool = false,
}

/// Complete bundle request options (parsed from URL or passed to Server.build).
pub struct BundleOptions {
    pub bundle_type: BundleType = BundleType.Bundle,
    pub custom_resolver_options: []const KeyValue = &.{},
    pub custom_transform_options: []const KeyValue = &.{},
    pub dev: bool = true,
    pub entry_file: []const u8 = "",
    pub exclude_source: bool = false,
    pub hot: bool = false,
    pub inline_source_map: bool = false,
    pub lazy: bool = false,
    pub minify: bool = false,
    pub modules_only: bool = false,
    pub platform: ([]const u8)? = null,
    pub run_module: bool = true,
    pub shallow: bool = false,
    pub source_map_url: ([]const u8)? = null,
    pub source_url: ([]const u8)? = null,
    pub source_paths: []const u8 = "absolute",
    pub unstable_transform_profile: []const u8 = "default",
    pub serializer_options_include_async_paths: bool = false,
}

/// Split bundle options (output of splitBundleOptions).
pub struct SplitBundleOptions {
    pub entry_file: []const u8 = "",
    pub resolver_options: MetroResolverOptions = MetroResolverOptions{},
    pub transform_options: MetroTransformOptions = MetroTransformOptions{},
    pub serializer_options: BundleSerializerOptions = BundleSerializerOptions{},
    pub graph_options: GraphTraversalOptions = GraphTraversalOptions{},
    pub shallow: bool = false,
}

/// Serializer-specific subset of bundle options.
pub struct BundleSerializerOptions {
    pub exclude_source: bool = false,
    pub inline_source_map: bool = false,
    pub modules_only: bool = false,
    pub run_module: bool = true,
    pub source_map_url: ([]const u8)? = null,
    pub source_url: ([]const u8)? = null,
    pub source_paths: []const u8 = "absolute",
    pub include_async_paths: bool = false,
}

/// Options passed to DeltaBundler Serializers (baseJSBundle, sourceMapString, etc.).
pub struct SerializerOptions {
    pub async_require_module_path: []const u8 = "metro-runtime/src/modules/asyncRequire",
    pub dev: bool = true,
    pub exclude_source: bool = false,
    pub inline_source_map: bool = false,
    pub modules_only: bool = false,
    pub project_root: []const u8 = "/",
    pub server_root: []const u8 = "/",
    pub run_before_main_module: []const []const u8 = &.{},
    pub run_module: bool = true,
    pub source_map_url: ([]const u8)? = null,
    pub source_url: ([]const u8)? = null,
    pub get_run_module_statement: bool = true,
    pub global_prefix: []const u8 = "",
    pub should_add_to_ignore_list: bool = false,
    pub lazy_module_definition: bool = false,
}

/// Result of a delta computation in DeltaBundler.
pub struct DeltaResult {
    pub added: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub modified: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub deleted: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub reset: bool = false,

    pub static fn init(reset: bool): DeltaResult {
        return DeltaResult{
            added: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            modified: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            deleted: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            reset: reset,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.added.deinit();
        _.modified.deinit();
        _.deleted.deinit();
    }

    pub fn isEmpty(): bool {
        return !_.reset && _.added.items.len == 0 && _.modified.items.len == 0 && _.deleted.items.len == 0;
    }

    pub fn totalChanges(): usize {
        return _.added.items.len + _.modified.items.len + _.deleted.items.len;
    }
}

/// Serialized plain JS bundle (pre, post, modules).
pub struct SerializedBundle {
    pub pre: []const u8 = "",
    pub post: []const u8 = "",
    pub modules: ManagedVec<SerializedModuleEntry> = ManagedVec<SerializedModuleEntry>.init(std.heap.page_allocator),

    pub static fn init(): SerializedBundle {
        return SerializedBundle{
            pre: "",
            post: "",
            modules: ManagedVec<SerializedModuleEntry>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.modules.deinit();
    }
}

pub struct SerializedModuleEntry {
    pub id: i64 = 0,
    pub code: []const u8 = "",
    pub path: []const u8 = "",
}

/// RAM bundle module entry.
pub struct RamModuleEntry {
    pub id: i64 = 0,
    pub code: []const u8 = "",
    pub source_path: []const u8 = "",
    pub map: []RawMappingTuple = &.{},
}

/// RAM bundle group (root module id + transitive dependency ids).
pub struct RamModuleGroup {
    pub root_id: i64 = 0,
    pub member_ids: ManagedVec<i64> = ManagedVec<i64>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.member_ids.deinit();
    }
}

/// Complete RAM bundle info returned by getRamBundleInfo.
pub struct RamBundleInfo {
    pub startup_modules: ManagedVec<RamModuleEntry> = ManagedVec<RamModuleEntry>.init(std.heap.page_allocator),
    pub lazy_modules: ManagedVec<RamModuleEntry> = ManagedVec<RamModuleEntry>.init(std.heap.page_allocator),
    pub pre: ManagedVec<RamModuleEntry> = ManagedVec<RamModuleEntry>.init(std.heap.page_allocator),
    pub post: ManagedVec<RamModuleEntry> = ManagedVec<RamModuleEntry>.init(std.heap.page_allocator),
    pub groups: ManagedVec<RamModuleGroup> = ManagedVec<RamModuleGroup>.init(std.heap.page_allocator),

    pub static fn init(): RamBundleInfo {
        return RamBundleInfo{
            startup_modules: ManagedVec<RamModuleEntry>.init(std.heap.page_allocator),
            lazy_modules: ManagedVec<RamModuleEntry>.init(std.heap.page_allocator),
            pre: ManagedVec<RamModuleEntry>.init(std.heap.page_allocator),
            post: ManagedVec<RamModuleEntry>.init(std.heap.page_allocator),
            groups: ManagedVec<RamModuleGroup>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.startup_modules.deinit();
        _.lazy_modules.deinit();
        _.pre.deinit();
        _.post.deinit();
        let i: usize = 0;
        while (i < _.groups.items.len) : (i += 1) {
            _.groups.items[i].deinit(allocator);
        }
        _.groups.deinit();
    }
}

/// Asset metadata matching Metro's AssetData (src/Assets.js).
pub struct MetroAssetData {
    pub __packager_asset: bool = true,
    pub file_system_location: []const u8 = "",
    pub http_server_location: []const u8 = "",
    pub width: u32? = null,
    pub height: u32? = null,
    pub scales: ManagedVec<f64> = ManagedVec<f64>.init(std.heap.page_allocator),
    pub files: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),
    pub hash: []const u8 = "",
    pub name: []const u8 = "",
    pub asset_type: []const u8 = "",

    pub static fn init(): MetroAssetData {
        return MetroAssetData{
            __packager_asset: true,
            file_system_location: "",
            http_server_location: "",
            width: null,
            height: null,
            scales: ManagedVec<f64>.init(std.heap.page_allocator),
            files: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            hash: "",
            name: "",
            asset_type: "",
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.scales.deinit();
        _.files.deinit();
    }
}

/// Reporter event types matching Metro's TerminalReporter / JsonReporter.
pub enum ReportEventType {
    InitializeStarted = 0,
    InitializeDone = 1,
    InitializeFailed = 2,
    BundleBuildStarted = 3,
    BundleBuildDone = 4,
    BundleBuildFailed = 5,
    BundleTransformProgressed = 6,
    BundlingError = 7,
    DepGraphLoading = 8,
    DepGraphLoaded = 9,
    GlobalCacheError = 10,
    GlobalCacheDisabled = 11,
    HmrClientError = 12,
    TransformCacheReset = 13,
    WorkerStdoutChunk = 14,
    WorkerStderrChunk = 15,
    WatcherHealthCheckResult = 16,
    WatcherStatus = 17,
    ClientLog = 18,
    ServerListening = 19,
}

pub fn reportEventTypeToString(t: ReportEventType): []const u8 {
    return switch (t) {
        ReportEventType.InitializeStarted => "initialize_started",
        ReportEventType.InitializeDone => "initialize_done",
        ReportEventType.InitializeFailed => "initialize_failed",
        ReportEventType.BundleBuildStarted => "bundle_build_started",
        ReportEventType.BundleBuildDone => "bundle_build_done",
        ReportEventType.BundleBuildFailed => "bundle_build_failed",
        ReportEventType.BundleTransformProgressed => "bundle_transform_progressed",
        ReportEventType.BundlingError => "bundling_error",
        ReportEventType.DepGraphLoading => "dep_graph_loading",
        ReportEventType.DepGraphLoaded => "dep_graph_loaded",
        ReportEventType.GlobalCacheError => "global_cache_error",
        ReportEventType.GlobalCacheDisabled => "global_cache_disabled",
        ReportEventType.HmrClientError => "hmr_client_error",
        ReportEventType.TransformCacheReset => "transform_cache_reset",
        ReportEventType.WorkerStdoutChunk => "worker_stdout_chunk",
        ReportEventType.WorkerStderrChunk => "worker_stderr_chunk",
        ReportEventType.WatcherHealthCheckResult => "watcher_health_check_result",
        ReportEventType.WatcherStatus => "watcher_status",
        ReportEventType.ClientLog => "client_log",
        ReportEventType.ServerListening => "server_listening",
    };
}

/// Event payload dispatched to Metro reporters.
pub struct ReportableEvent {
    pub event_type: ReportEventType = ReportEventType.InitializeStarted,
    pub build_id: []const u8 = "",
    pub bundle_entry_file: []const u8 = "",
    pub bundle_platform: ([]const u8)? = null,
    pub bundle_dev: bool = true,
    pub transformed_file_count: usize = 0,
    pub total_file_count: usize = 0,
    pub port: u16 = 8081,
    pub has_reduced_performance: bool = false,
    pub message: []const u8 = "",
    pub error_message: ([]const u8)? = null,
    pub level: []const u8 = "log",
    pub reason: []const u8 = "",
}

/// HTTP request abstraction for Metro Server.
pub struct MetroHttpRequest {
    pub method: []const u8 = "GET",
    pub url: []const u8 = "/",
    pub headers: []const KeyValue = &.{},
    pub body: []const u8 = "",

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers) {
            if (std.ascii.eqlIgnoreCase(h.key, name)) {
                return h.value;
            }
        }
        return null;
    }
}

/// HTTP response abstraction returned by Metro Server.
pub struct MetroHttpResponse {
    pub status_code: u16 = 200,
    pub headers: ManagedVec<KeyValue> = ManagedVec<KeyValue>.init(std.heap.page_allocator),
    pub body: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),

    pub static fn init(): MetroHttpResponse {
        return MetroHttpResponse{
            status_code: 200,
            headers: ManagedVec<KeyValue>.init(std.heap.page_allocator),
            body: OwnedBytes.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.headers.deinit();
        _.body.deinit();
    }

    pub fn setHeader(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        if (_.headers.capacity() == 0) { _.headers.alloc = allocator; }
        let i: usize = 0;
        while (i < _.headers.items.len) : (i += 1) {
            if (std.ascii.eqlIgnoreCase(_.headers.items[i].key, key)) {
                _.headers.items[i].value = value;
                return;
            }
        }
        try _.headers.push(KeyValue{ key: key, value: value });
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.key, name)) {
                return h.value;
            }
        }
        return null;
    }

    pub fn write(*_, allocator: std.mem.Allocator, chunk: []const u8): !void {
        if (_.body.capacity() == 0) { _.body.alloc = allocator; }
        try _.body.appendSlice(chunk);
    }
}

/// Stack frame used by Metro's `/symbolicate` endpoint.
pub struct InputStackFrame {
    pub file: ([]const u8)? = null,
    pub method_name: []const u8 = "<unknown>",
    pub line_number: u32? = null,
    pub column: u32? = null,
    pub collapse: bool = false,
}

/// Symbolicated stack frame returned by `/symbolicate`.
pub struct SymbolicatedStackFrame {
    pub file: ([]const u8)? = null,
    pub method_name: []const u8 = "<unknown>",
    pub line_number: u32? = null,
    pub column: u32? = null,
    pub collapse: bool = false,
}

/// Structured bundling error returned by formatBundlingError (src/lib/formatBundlingError.js).
pub struct FormattedBundlingError {
    pub error_type: []const u8 = "InternalError",
    pub message: []const u8 = "",
    pub filename: ([]const u8)? = null,
    pub line_number: u32? = null,
    pub column: u32? = null,
    pub snippet: []const u8 = "",
}

/// HMR module delta item serialized in HMR updates.
pub struct HmrModulePayload {
    pub module_id: i64 = 0,
    pub code: []const u8 = "",
    pub source_url: []const u8 = "",
    pub source_mapping_url: []const u8 = "",
    pub inverse_dependencies: ManagedVec<i64> = ManagedVec<i64>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.inverse_dependencies.deinit();
    }
}

/// HMR update payload body sent over WebSocket.
pub struct HmrUpdatePayload {
    pub revision_id: []const u8 = "",
    pub is_initial_update: bool = false,
    pub added: ManagedVec<HmrModulePayload> = ManagedVec<HmrModulePayload>.init(std.heap.page_allocator),
    pub modified: ManagedVec<HmrModulePayload> = ManagedVec<HmrModulePayload>.init(std.heap.page_allocator),
    pub deleted: ManagedVec<i64> = ManagedVec<i64>.init(std.heap.page_allocator),

    pub static fn init(revision_id: []const u8, is_initial: bool): HmrUpdatePayload {
        return HmrUpdatePayload{
            revision_id: revision_id,
            is_initial_update: is_initial,
            added: ManagedVec<HmrModulePayload>.init(std.heap.page_allocator),
            modified: ManagedVec<HmrModulePayload>.init(std.heap.page_allocator),
            deleted: ManagedVec<i64>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let ai: usize = 0;
        while (ai < _.added.items.len) : (ai += 1) {
            _.added.items[ai].deinit(allocator);
        }
        _.added.deinit();
        let mi: usize = 0;
        while (mi < _.modified.items.len) : (mi += 1) {
            _.modified.items[mi].deinit(allocator);
        }
        _.modified.deinit();
        _.deleted.deinit();
    }
}

/// RAII-backed list preserving `.items` and `.deinit(allocator)` API compatibility for callers.
pub struct ManagedList<T> {
    inner: ManagedVec<T>,
    pub items: []T = &.{},

    pub static fn init(alloc: std.mem.Allocator): ManagedList<T> {
        return ManagedList<T>{
            inner: ManagedVec<T>.init(alloc),
            items: &.{},
        };
    }

    pub fn push(*_, item: T): !void {
        try _.inner.push(item);
        _.items = _.inner.items;
    }

    pub fn appendSlice(*_, data: []const T): !void {
        try _.inner.appendSlice(data);
        _.items = _.inner.items;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.inner.deinit();
        _.items = &.{};
    }

    ~init() {
        _.inner.deinit();
        _.items = &.{};
    }
}

/// Appends a JSON-escaped quoted string to an `OwnedBytes` buffer (Safe CP RAII helper).
pub fn appendJsonEscaped(out: *OwnedBytes, s: []const u8): !void {
    try out.appendByte('"');
    for (c of s) {
        switch (c) {
            '"' => try out.appendSlice("\\\""),
            '\\' => try out.appendSlice("\\\\"),
            '\n' => try out.appendSlice("\\n"),
            '\r' => try out.appendSlice("\\r"),
            '\t' => try out.appendSlice("\\t"),
            0x08 => try out.appendSlice("\\b"),
            0x0C => try out.appendSlice("\\f"),
            else => {
                if (c < 0x20) {
                    const hex = "0123456789abcdef";
                    try out.appendSlice("\\u00");
                    try out.appendByte(hex[(c >> 4) & 0x0F]);
                    try out.appendByte(hex[c & 0x0F]);
                } else {
                    try out.appendByte(c);
                }
            },
        }
    }
    try out.appendByte('"');
}

/// CLI / programmatic build options (src/commands/build.js & src/index.flow.js).
pub struct RunBuildOptions {
    pub entry: []const u8 = "",
    pub out: ([]const u8)? = null,
    pub platform: []const u8 = "ios",
    pub dev: bool = false,
    pub minify: bool = true,
    pub source_map: bool = false,
    pub source_map_url: ([]const u8)? = null,
    pub inline_source_map: bool = false,
    pub optimize: bool = false,
    pub reset_cache: bool = false,
    pub max_workers: usize = 4,
    pub config_path: ([]const u8)? = null,
}

/// CLI / programmatic server options (src/commands/serve.js & src/index.flow.js).
pub struct RunServerOptions {
    pub host: []const u8 = "localhost",
    pub port: u16 = 8081,
    pub secure: bool = false,
    pub watch: bool = true,
    pub wait_for_bundler: bool = false,
    pub has_reduced_performance: bool = false,
    pub unstable_extra_bundles: usize = 0,
}

/// CLI dependencies command options (src/commands/dependencies.js).
pub struct DependenciesCommandOptions {
    pub entry_file: []const u8 = "",
    pub output: ([]const u8)? = null,
    pub platform: []const u8 = "ios",
    pub dev: bool = true,
    pub transformer: ([]const u8)? = null,
    pub max_workers: usize = 4,
    pub verbose: bool = false,
}

/// Output of `runBuild` (code + optional source map).
pub struct BuildOutput {
    pub code: []u8 = &.{},
    pub map: ([]u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.code.len > 0) {
            unsafe { allocator.free(_.code); }
            _.code = &.{};
        }
        if (m := _.map) {
            if (m.len > 0) {
                unsafe { allocator.free(m); }
            }
            _.map = null;
        }
    }
}
