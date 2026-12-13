// Type definitions for CP

export class MetroConfig {
    resolver: ResolverConfig,
    serializer: SerializerConfig,
    server: ServerConfig,
    symbolicator: SymbolicatorConfig,
    transformer: TransformerConfig,
    watcher: WatcherConfig,
    cache_version: &[]u8,
    project_root: &[]u8,
    sticky_workers: bool,
    watch_folders: &[]&[]u8,
    transformer_path: &[]u8,
    unstable_hedge_cache_reads_after_ms: u32?,
    max_workers: u32,
    reset_cache: bool,
    verbose: bool,
    fn clone(): MetroConfig;
}

export class MetroConfigOverrides {
    resolver: ResolverOverrides?,
    serializer: SerializerOverrides?,
    server: ServerOverrides?,
    transformer: TransformerOverrides?,
    watcher: WatcherOverrides?,
    cache_version: (&[]u8)?,
    project_root: (&[]u8)?,
    sticky_workers: bool?,
    watch_folders: (&[]&[]u8)?,
    transformer_path: (&[]u8)?,
    unstable_hedge_cache_reads_after_ms: u32?,
    max_workers: u32?,
    reset_cache: bool?,
    verbose: bool?,
}

export fn getDefaultConfig(root_path: &[]u8): MetroConfig;
export fn mergeConfig(allocator: std.mem.Allocator, base: MetroConfig, configs: &[]MetroConfigOverrides): !MetroConfig;
export fn resolveConfig(allocator: std.mem.Allocator, file_path: (&[]u8)?, cwd: (&[]u8)?): !ConfigResult;
export fn loadConfig(allocator: std.mem.Allocator, argv: ArgvInput, default_overrides: MetroConfigOverrides): !MetroConfig;
export error MetroError { OutOfMemory, InvalidConfig, InvalidUrl, InvalidOption, InvalidJson, InvalidRequireCall, InvalidRamBundle, InvalidImage, UnsupportedImageFormat, GraphNotFound, RevisionNotFound, ResourceNotFound, UnableToResolve, AmbiguousModuleResolution, PackageResolutionError, TransformFailed, BundlingFailed, SerializationFailed, SymbolicationFailed, AssetNotFound, IoFailure, ClientNotFound, ReservedStringFound, CircularDependency, MethodNotAllowed, BadRequest, InternalError }

export class GraphNotFoundError {
    graph_id: &[]u8,
    message: []u8,
    fn init(allocator: std.mem.Allocator, graph_id: &[]u8): !GraphNotFoundError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RevisionNotFoundError {
    revision_id: &[]u8,
    message: []u8,
    fn init(allocator: std.mem.Allocator, revision_id: &[]u8): !RevisionNotFoundError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ResourceNotFoundError {
    resource_path: &[]u8,
    status: u16,
    message: []u8,
    fn init(allocator: std.mem.Allocator, resource_path: &[]u8): !ResourceNotFoundError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class KeyValue {
    key: &[]u8,
    value: &[]u8,
    fn init(key: &[]u8, value: &[]u8): KeyValue;
}

export class SourceLocation {
    start_line: u32,
    start_column: u32,
    end_line: u32,
    end_column: u32,
}

export enum BundleType {
    Bundle = 0,
    Map = 1,
    Delta = 2,
    Assets = 3,
    Source = 4,
    Include = 5,
    RamBundle = 6,
    ExplodedSourceMap = 7
}

export fn bundleTypeToString(bt: BundleType): &[]u8;
export fn parseBundleType(s: &[]u8): BundleType?;
export enum ModuleOutputType {
    JsModule = 0,
    JsModuleAsset = 1,
    JsScript = 2,
    JsScriptVirtual = 3,
    JsModuleVirtual = 4
}

export fn moduleOutputTypeToString(t: ModuleOutputType): &[]u8;
export fn isJsModuleType(t: ModuleOutputType): bool;
export fn isJsScriptType(t: ModuleOutputType): bool;
export enum AsyncDepType {
    None = 0,
    Async = 1,
    Prefetch = 2,
    Weak = 3
}

export fn asyncDepTypeToString(t: AsyncDepType): (&[]u8)?;
export enum RequireContextMode {
    Sync = 0,
    Eager = 1,
    Lazy = 2,
    LazyOnce = 3
}

export fn requireContextModeToString(m: RequireContextMode): &[]u8;
export fn parseRequireContextMode(s: &[]u8): RequireContextMode?;
export class RequireContextParams {
    recursive: bool,
    filter_pattern: &[]u8,
    mode: RequireContextMode,
}

export class DependencyEdgeData {
    key: &[]u8,
    async_type: AsyncDepType,
    is_esm_import: bool,
    is_optional: bool,
    context_params: RequireContextParams?,
    locs: []SourceLocation,
}

export class GraphDependency {
    absolute_path: &[]u8,
    name: &[]u8,
    is_resolved: bool,
    data: DependencyEdgeData,
}

export class MixedOutput {
    output_type: ModuleOutputType,
    code: &[]u8,
    line_count: usize,
    map: []RawMappingTuple,
    function_map_json: (&[]u8)?,
    is_es_module: bool,
    has_cjs_exports: bool,
}

export class GraphModule {
    path: &[]u8,
    dependencies: std.StringHashMapUnmanaged(GraphDependency),
    dependency_order: std.ArrayListUnmanaged([]const u8),
    inverse_dependencies: std.StringHashMapUnmanaged(usize),
    output: std.ArrayListUnmanaged(MixedOutput),
    sha1: (&[]u8)?,
    is_virtual: bool,
    fn init(path: &[]u8): GraphModule;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addDependency(_: auto, allocator: std.mem.Allocator, dep: GraphDependency): !void;
    fn addInverseDependency(_: auto, allocator: std.mem.Allocator, parent_path: &[]u8): !void;
    fn removeInverseDependency(_: auto, parent_path: &[]u8): bool;
    fn inverseDependencyCount(): usize;
    fn getJsOutput(): MixedOutput?;
}

export class MetroTransformOptions {
    custom_transform_options: &[]KeyValue,
    dev: bool,
    experimental_import_support: bool,
    hot: bool,
    inline_platform: bool,
    inline_requires: bool,
    minify: bool,
    platform: (&[]u8)?,
    type_kind: &[]u8,
    unstable_transform_profile: &[]u8,
}

export class MetroResolverOptions {
    custom_resolver_options: &[]KeyValue,
    dev: bool,
}

export class GraphTraversalOptions {
    lazy: bool,
    shallow: bool,
}

export class BundleOptions {
    bundle_type: BundleType,
    custom_resolver_options: &[]KeyValue,
    custom_transform_options: &[]KeyValue,
    dev: bool,
    entry_file: &[]u8,
    exclude_source: bool,
    hot: bool,
    inline_source_map: bool,
    lazy: bool,
    minify: bool,
    modules_only: bool,
    platform: (&[]u8)?,
    run_module: bool,
    shallow: bool,
    source_map_url: (&[]u8)?,
    source_url: (&[]u8)?,
    source_paths: &[]u8,
    unstable_transform_profile: &[]u8,
    serializer_options_include_async_paths: bool,
}

export class SplitBundleOptions {
    entry_file: &[]u8,
    resolver_options: MetroResolverOptions,
    transform_options: MetroTransformOptions,
    serializer_options: BundleSerializerOptions,
    graph_options: GraphTraversalOptions,
    shallow: bool,
}

export class BundleSerializerOptions {
    exclude_source: bool,
    inline_source_map: bool,
    modules_only: bool,
    run_module: bool,
    source_map_url: (&[]u8)?,
    source_url: (&[]u8)?,
    source_paths: &[]u8,
    include_async_paths: bool,
}

export class SerializerOptions {
    async_require_module_path: &[]u8,
    dev: bool,
    exclude_source: bool,
    inline_source_map: bool,
    modules_only: bool,
    project_root: &[]u8,
    server_root: &[]u8,
    run_before_main_module: &[]&[]u8,
    run_module: bool,
    source_map_url: (&[]u8)?,
    source_url: (&[]u8)?,
    get_run_module_statement: bool,
    global_prefix: &[]u8,
    should_add_to_ignore_list: bool,
    lazy_module_definition: bool,
}

export class DeltaResult {
    added: std.ArrayListUnmanaged([]const u8),
    modified: std.ArrayListUnmanaged([]const u8),
    deleted: std.ArrayListUnmanaged([]const u8),
    reset: bool,
    fn init(reset: bool): DeltaResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isEmpty(): bool;
    fn totalChanges(): usize;
}

export class SerializedBundle {
    pre: &[]u8,
    post: &[]u8,
    modules: std.ArrayListUnmanaged(SerializedModuleEntry),
    fn init(): SerializedBundle;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SerializedModuleEntry {
    id: i64,
    code: &[]u8,
    path: &[]u8,
}

export class RamModuleEntry {
    id: i64,
    code: &[]u8,
    source_path: &[]u8,
    map: []RawMappingTuple,
}

export class RamModuleGroup {
    root_id: i64,
    member_ids: std.ArrayListUnmanaged(i64),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RamBundleInfo {
    startup_modules: std.ArrayListUnmanaged(RamModuleEntry),
    lazy_modules: std.ArrayListUnmanaged(RamModuleEntry),
    pre: std.ArrayListUnmanaged(RamModuleEntry),
    post: std.ArrayListUnmanaged(RamModuleEntry),
    groups: std.ArrayListUnmanaged(RamModuleGroup),
    fn init(): RamBundleInfo;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MetroAssetData {
    __packager_asset: bool,
    file_system_location: &[]u8,
    http_server_location: &[]u8,
    width: u32?,
    height: u32?,
    scales: std.ArrayListUnmanaged(f64),
    files: std.ArrayListUnmanaged([]const u8),
    hash: &[]u8,
    name: &[]u8,
    asset_type: &[]u8,
    fn init(): MetroAssetData;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum ReportEventType {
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
    ServerListening = 19
}

export fn reportEventTypeToString(t: ReportEventType): &[]u8;
export class ReportableEvent {
    event_type: ReportEventType,
    build_id: &[]u8,
    bundle_entry_file: &[]u8,
    bundle_platform: (&[]u8)?,
    bundle_dev: bool,
    transformed_file_count: usize,
    total_file_count: usize,
    port: u16,
    has_reduced_performance: bool,
    message: &[]u8,
    error_message: (&[]u8)?,
    level: &[]u8,
    reason: &[]u8,
}

export class MetroHttpRequest {
    method: &[]u8,
    url: &[]u8,
    headers: &[]KeyValue,
    body: &[]u8,
    fn getHeader(name: &[]u8): (&[]u8)?;
}

export class MetroHttpResponse {
    status_code: u16,
    headers: std.ArrayListUnmanaged(KeyValue),
    body: std.ArrayListUnmanaged(u8),
    fn init(): MetroHttpResponse;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setHeader(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn write(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): !void;
}

export class InputStackFrame {
    file: (&[]u8)?,
    method_name: &[]u8,
    line_number: u32?,
    column: u32?,
    collapse: bool,
}

export class SymbolicatedStackFrame {
    file: (&[]u8)?,
    method_name: &[]u8,
    line_number: u32?,
    column: u32?,
    collapse: bool,
}

export class FormattedBundlingError {
    error_type: &[]u8,
    message: &[]u8,
    filename: (&[]u8)?,
    line_number: u32?,
    column: u32?,
    snippet: &[]u8,
}

export class HmrModulePayload {
    module_id: i64,
    code: &[]u8,
    source_url: &[]u8,
    source_mapping_url: &[]u8,
    inverse_dependencies: std.ArrayListUnmanaged(i64),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class HmrUpdatePayload {
    revision_id: &[]u8,
    is_initial_update: bool,
    added: std.ArrayListUnmanaged(HmrModulePayload),
    modified: std.ArrayListUnmanaged(HmrModulePayload),
    deleted: std.ArrayListUnmanaged(i64),
    fn init(revision_id: &[]u8, is_initial: bool): HmrUpdatePayload;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RunBuildOptions {
    entry: &[]u8,
    out: (&[]u8)?,
    platform: &[]u8,
    dev: bool,
    minify: bool,
    source_map: bool,
    source_map_url: (&[]u8)?,
    inline_source_map: bool,
    optimize: bool,
    reset_cache: bool,
    max_workers: usize,
    config_path: (&[]u8)?,
}

export class RunServerOptions {
    host: &[]u8,
    port: u16,
    secure: bool,
    watch: bool,
    wait_for_bundler: bool,
    has_reduced_performance: bool,
    unstable_extra_bundles: usize,
}

export class DependenciesCommandOptions {
    entry_file: &[]u8,
    output: (&[]u8)?,
    platform: &[]u8,
    dev: bool,
    transformer: (&[]u8)?,
    max_workers: usize,
    verbose: bool,
}

export class BuildOutput {
    code: []u8,
    map: ([]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn getReservedString(): &[]u8;
export fn countLines(text: &[]u8): usize;
export fn isResolvedDependency(dep: GraphDependency): bool;
export class CountingSet {
    map: std.StringHashMapUnmanaged(usize),
    fn init(): CountingSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn add(_: auto, allocator: std.mem.Allocator, item: &[]u8): !void;
    fn delete(_: auto, item: &[]u8): bool;
    fn has(item: &[]u8): bool;
    fn countOf(item: &[]u8): usize;
    fn size(): usize;
    fn clear(_: auto);
    fn keys(allocator: std.mem.Allocator): !std.ArrayListUnmanaged([]const u8);
}

export class BatchProcessorOptions {
    maximum_delay_ms: u64,
    maximum_items: usize,
    concurrency: usize,
}

export class BatchItem {
    key: &[]u8,
    payload: &[]u8,
}

export class BatchProcessor {
    options: BatchProcessorOptions,
    queue: std.ArrayListUnmanaged(BatchItem),
    processed_batches: usize,
    processed_items: usize,
    fn init(options: BatchProcessorOptions): BatchProcessor;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn enqueue(_: auto, allocator: std.mem.Allocator, item: BatchItem): !void;
    fn pendingCount(): usize;
    fn drainNextBatch(_: auto, allocator: std.mem.Allocator): !std.ArrayListUnmanaged(BatchItem);
}

export class DebounceAsyncQueue {
    delay_ms: u64,
    pending_calls: usize,
    executed_runs: usize,
    is_scheduled: bool,
    fn init(delay_ms: u64): DebounceAsyncQueue;
    fn schedule(_: auto);
    fn flush(_: auto): bool;
}

export fn computeBundleProgressRatio(transformed: usize, total: usize): f64;
export fn formatBundleProgressPercent(allocator: std.mem.Allocator, transformed: usize, total: usize): ![]u8;
export class BundleStringResult {
    code: []u8,
    line_count: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn bundleToString(allocator: std.mem.Allocator, bundle: SerializedBundle): !BundleStringResult;
export fn getGraphId(allocator: std.mem.Allocator, entry_file: &[]u8, transform_options: MetroTransformOptions, resolver_options: MetroResolverOptions, shallow: bool, lazy: bool): ![]u8;
export class PreludeOptions {
    is_dev: bool,
    global_prefix: &[]u8,
    require_cycle_ignore_patterns: &[]&[]u8,
    extra_vars: &[]KeyValue,
}

export fn getPreludeCode(allocator: std.mem.Allocator, options: PreludeOptions): ![]u8;
export fn getPrependedScripts(allocator: std.mem.Allocator, is_dev: bool, global_prefix: &[]u8, polyfill_codes: &[]&[]u8, include_require_polyfill: bool): !std.ArrayListUnmanaged(GraphModule);
export class AppendScriptsOptions {
    async_require_module_path: &[]u8,
    entry_point_id: i64?,
    run_before_main_ids: &[]i64,
    run_module: bool,
    source_map_url: (&[]u8)?,
    source_url: (&[]u8)?,
    inline_source_map: bool,
    inline_source_map_b64: (&[]u8)?,
    global_prefix: &[]u8,
}

export fn getAppendScripts(allocator: std.mem.Allocator, options: AppendScriptsOptions): !std.ArrayListUnmanaged(GraphModule);
export fn splitBundleOptions(options: BundleOptions): SplitBundleOptions;
export fn parsePrefixedQueryOptions(allocator: std.mem.Allocator, params: &[]KeyValue, prefix: &[]u8): ![]KeyValue;
export fn parseCustomResolverOptions(allocator: std.mem.Allocator, params: &[]KeyValue): ![]KeyValue;
export fn parseCustomTransformOptions(allocator: std.mem.Allocator, params: &[]KeyValue): ![]KeyValue;
export fn parseKeyValueParamArray(allocator: std.mem.Allocator, entries: &[]&[]u8): ![]KeyValue;
export fn parseJsonBody(allocator: std.mem.Allocator, body: &[]u8, max_bytes: usize): !std.json.Parsed(std.json.Value);
export fn normalizePathToPosix(allocator: std.mem.Allocator, p: &[]u8): ![]u8;
export fn stripLeadingSlash(p: &[]u8): &[]u8;
export fn stripTrailingSlash(p: &[]u8): &[]u8;
export fn joinPosixPath(allocator: std.mem.Allocator, base: &[]u8, rel: &[]u8): ![]u8;
export fn cleanPosixPath(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn relativePosixPath(allocator: std.mem.Allocator, from_dir: &[]u8, to_path: &[]u8): ![]u8;
export fn isWithinDirectory(dir: &[]u8, candidate: &[]u8): bool;
export fn filePathToModuleUrlPath(allocator: std.mem.Allocator, server_root: &[]u8, file_path: &[]u8): ![]u8;
export fn relativizeSourceMapInline(allocator: std.mem.Allocator, source_map: &mut BasicSourceMap, sources_root: &[]u8): !void;
export class DynamicRoots {
    roots: std.ArrayListUnmanaged([]const u8),
    fn init(): DynamicRoots;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addRoot(_: auto, allocator: std.mem.Allocator, root_path: &[]u8): !void;
    fn removeRoot(_: auto, root_path: &[]u8): bool;
    fn contains(file_path: &[]u8): bool;
}

export class SchemeResolutionResult {
    matched: bool,
    resolved_path: &[]u8,
    virtual_code: (&[]u8)?,
}

export fn resolveMetroRuntimeModule(allocator: std.mem.Allocator, subpath: &[]u8): !SchemeResolutionResult;
export fn resolveMetroBabelRuntimeHelper(allocator: std.mem.Allocator, helper_name: &[]u8): !SchemeResolutionResult;
export fn resolveMetroScheme(allocator: std.mem.Allocator, specifier: &[]u8): !SchemeResolutionResult;
export fn resolveInlineModule(allocator: std.mem.Allocator, specifier: &[]u8): !SchemeResolutionResult;
export fn percentDecode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn percentEncode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn formatBundlingError(allocator: std.mem.Allocator, error_type: &[]u8, message: &[]u8, filename: (&[]u8)?, line_number: u32?, column: u32?, source_code: (&[]u8)?): !FormattedBundlingError;
export fn buildCodeFrame(allocator: std.mem.Allocator, source: &[]u8, target_line: u32, target_col: u32): ![]u8;
export fn formatBundlingErrorJson(allocator: std.mem.Allocator, err_info: FormattedBundlingError): ![]u8;
export class ParsedUrl {
    pathname: &[]u8,
    query: &[]u8,
    params: std.ArrayListUnmanaged(KeyValue),
    fn init(): ParsedUrl;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getParam(name: &[]u8): (&[]u8)?;
    fn getBoolParam(name: &[]u8, default_val: bool): bool;
}

export fn parseRequestUrl(allocator: std.mem.Allocator, raw_url: &[]u8): !ParsedUrl;
export fn extractPlatformFromPathname(pathname: &[]u8, known_platforms: &[]&[]u8): (&[]u8)?;
export fn parseBundleOptionsFromBundleRequestUrl(allocator: std.mem.Allocator, raw_url: &[]u8, known_platforms: &[]&[]u8): !BundleOptions;
export class RootUrlMap {
    project_root: &[]u8,
    server_root_dir: &[]u8,
    extra_roots: std.ArrayListUnmanaged([]const u8),
    fn init(project_root: &[]u8, server_root: (&[]u8)?): RootUrlMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addDynamicRoot(_: auto, allocator: std.mem.Allocator, root_dir: &[]u8): !void;
    fn urlPathnameOfFilePath(allocator: std.mem.Allocator, file_path: &[]u8): ![]u8;
    fn filePathOfUrlDecodedPathname(allocator: std.mem.Allocator, decoded_pathname: &[]u8): !([]u8)?;
}

export fn deriveAbsolutePathFromContext(allocator: std.mem.Allocator, from_dir: &[]u8, context: RequireContextParams): ![]u8;
export fn fileMatchesContextFilter(rel_path: &[]u8, filter_pattern: &[]u8): bool;
export class ContextModuleEntry {
    key: &[]u8,
    target_path: &[]u8,
}

export fn getContextModuleTemplate(allocator: std.mem.Allocator, mode: RequireContextMode, dir_path: &[]u8, entries: &[]ContextModuleEntry): ![]u8;
export enum ImageFormat {
    Png = 0,
    Jpeg = 1,
    Gif = 2,
    Bmp = 3,
    Webp = 4,
    Svg = 5,
    Ico = 6,
    Cur = 7,
    Tiff = 8,
    Psd = 9,
    Avif = 10,
    Heif = 11,
    Unknown = 12
}

export fn imageFormatToString(fmt: ImageFormat): &[]u8;
export class ImageDimensions {
    width: u32,
    height: u32,
    orientation: u16,
    format: ImageFormat,
}

export fn isPng(buf: &[]u8): bool;
export fn parsePngDimensions(buf: &[]u8): !ImageDimensions;
export fn isGif(buf: &[]u8): bool;
export fn parseGifDimensions(buf: &[]u8): !ImageDimensions;
export fn isBmp(buf: &[]u8): bool;
export fn parseBmpDimensions(buf: &[]u8): !ImageDimensions;
export fn isJpeg(buf: &[]u8): bool;
export fn parseJpegDimensions(buf: &[]u8): !ImageDimensions;
export fn isWebp(buf: &[]u8): bool;
export fn parseWebpDimensions(buf: &[]u8): !ImageDimensions;
export fn isIco(buf: &[]u8): bool;
export fn parseIcoDimensions(buf: &[]u8): !ImageDimensions;
export fn isPsd(buf: &[]u8): bool;
export fn parsePsdDimensions(buf: &[]u8): !ImageDimensions;
export fn isTiff(buf: &[]u8): bool;
export fn parseTiffDimensions(buf: &[]u8): !ImageDimensions;
export fn isSvg(buf: &[]u8): bool;
export fn parseSvgDimensions(buf: &[]u8): !ImageDimensions;
export fn isIsoBmffImage(buf: &[]u8): bool;
export fn parseIsoBmffDimensions(buf: &[]u8): !ImageDimensions;
export fn imageSize(buf: &[]u8): !ImageDimensions;
export class TerminalBuffer {
    lines: std.ArrayListUnmanaged([]u8),
    status_line: []u8,
    fn init(): TerminalBuffer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn log(_: auto, allocator: std.mem.Allocator, msg: &[]u8): !void;
    fn status(_: auto, allocator: std.mem.Allocator, msg: &[]u8): !void;
    fn persistStatus(_: auto, allocator: std.mem.Allocator): !void;
}

export fn logWarning(allocator: std.mem.Allocator, terminal: &mut TerminalBuffer, format_msg: &[]u8): !void;
export fn logError(allocator: std.mem.Allocator, terminal: &mut TerminalBuffer, format_msg: &[]u8): !void;
export fn logInfo(allocator: std.mem.Allocator, terminal: &mut TerminalBuffer, format_msg: &[]u8): !void;
export fn formatClientConsoleLog(allocator: std.mem.Allocator, level: &[]u8, args: &[]&[]u8): ![]u8;
export class JsonReporter {
    records: std.ArrayListUnmanaged([]u8),
    fn init(): JsonReporter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn update(_: auto, allocator: std.mem.Allocator, event: ReportableEvent): !void;
    fn count(): usize;
}

export class ActiveBuildProgress {
    build_id: &[]u8,
    entry_file: &[]u8,
    platform: (&[]u8)?,
    transformed_count: usize,
    total_count: usize,
    ratio: f64,
}

export class TerminalReporter {
    terminal: TerminalBuffer,
    active_builds: std.StringHashMapUnmanaged(ActiveBuildProgress),
    dep_graph_loaded: bool,
    server_port: u16,
    error_count: usize,
    completed_builds: usize,
    fn init(): TerminalReporter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn renderProgressBar(allocator: std.mem.Allocator, ratio: f64, width: usize): ![]u8;
    fn update(_: auto, allocator: std.mem.Allocator, event: ReportableEvent): !void;
}

export class RamBundleParser {
    buffer: &[]u8,
    num_modules: u32,
    startup_code_size: u32,
    start_offset: usize,
    fn init(buffer: &[]u8): !RamBundleParser;
    fn getStartupCode(): &[]u8;
    fn getModule(id: u32): (&[]u8)?;
}

export class ParsedPlatformPath {
    dir_path: &[]u8,
    base_name: &[]u8,
    platform: (&[]u8)?,
    extension: (&[]u8)?,
}

export fn parsePlatformFilePath(file_path: &[]u8, platforms: &[]&[]u8): ParsedPlatformPath;
export class AssetPathData {
    asset_name: &[]u8,
    name: &[]u8,
    platform: (&[]u8)?,
    resolution: f64,
    asset_type: &[]u8,
}

export fn parseAssetResolutionSuffix(base_name: &[]u8): struct { name: []const u8, resolution: f64 };
export fn tryParseAssetPath(allocator: std.mem.Allocator, file_path: &[]u8, platforms: &[]&[]u8): !AssetPathData?;
export fn parseAssetPath(allocator: std.mem.Allocator, file_path: &[]u8, platforms: &[]&[]u8): !AssetPathData;
export class AssetVariant {
    file_path: &[]u8,
    resolution: f64,
    platform: (&[]u8)?,
    content: &[]u8,
}

export fn isImageExtension(ext: &[]u8): bool;
export fn buildAssetHttpServerLocation(allocator: std.mem.Allocator, public_path: &[]u8, project_root: &[]u8, asset_dir: &[]u8): ![]u8;
export fn hashAssetContents(allocator: std.mem.Allocator, contents: &[]&[]u8): ![]u8;
export fn pickBestAssetScale(variants: &[]AssetVariant, requested_scale: f64): usize?;
export fn resolveAssetVariantsForPlatform(allocator: std.mem.Allocator, all_variants: &[]AssetVariant, platform: (&[]u8)?): !std.ArrayListUnmanaged(AssetVariant);
export fn getAssetData(allocator: std.mem.Allocator, asset_path: &[]u8, project_root: &[]u8, public_path: &[]u8, platforms: &[]&[]u8, target_platform: (&[]u8)?, variants: &[]AssetVariant): !MetroAssetData;
export fn getAssetMimeType(ext: &[]u8): &[]u8;
export class ImportNames {
    import_default: &[]u8,
    import_all: &[]u8,
}

export fn generateImportNames(allocator: std.mem.Allocator, source: &[]u8): !ImportNames;
export class ImportLocationRecord {
    specifier: &[]u8,
    line: u32,
    column: u32,
    is_export_from: bool,
}

export fn collectImportLocations(allocator: std.mem.Allocator, source: &[]u8): !std.ArrayListUnmanaged(ImportLocationRecord);
export class WrapModuleOptions {
    import_default_name: &[]u8,
    import_all_name: &[]u8,
    dependency_map_name: &[]u8,
    global_prefix: &[]u8,
    skip_wrapper: bool,
}

export class WrappedModuleResult {
    code: []u8,
    require_param: &[]u8,
    import_default_param: &[]u8,
    import_all_param: &[]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn wrapJsModule(allocator: std.mem.Allocator, body_code: &[]u8, options: WrapModuleOptions): !WrappedModuleResult;
export fn wrapJsPolyfill(allocator: std.mem.Allocator, body_code: &[]u8): ![]u8;
export fn wrapJsonModule(allocator: std.mem.Allocator, json_source: &[]u8, global_prefix: &[]u8): ![]u8;
export class CollectDependenciesOptions {
    async_require_module_path: &[]u8,
    dependency_map_name: &[]u8,
    allow_optional_dependencies: bool,
    unstable_allow_require_context: bool,
    keep_require_names: bool,
    inlineable_calls: &[]&[]u8,
    dynamic_requires_reject: bool,
}

export class CollectedDependency {
    name: &[]u8,
    key: &[]u8,
    index: usize,
    async_type: AsyncDepType,
    is_esm_import: bool,
    is_optional: bool,
    context_params: RequireContextParams?,
    locs: std.ArrayListUnmanaged(SourceLocation),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CollectDependenciesResult {
    code: []u8,
    dependencies: std.ArrayListUnmanaged(CollectedDependency),
    dependency_map_name: &[]u8,
    fn init(dep_map_name: &[]u8): CollectDependenciesResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn collectDependencies(allocator: std.mem.Allocator, source: &[]u8, options: CollectDependenciesOptions): !CollectDependenciesResult;
export class DependencyUsageInfo {
    local_binding: &[]u8,
    specifier: &[]u8,
    property_accesses: std.ArrayListUnmanaged([]const u8),
    escapes_scope: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn visitDependencyUses(allocator: std.mem.Allocator, source: &[]u8): !std.ArrayListUnmanaged(DependencyUsageInfo);
export class PackageRedirect {
    from: &[]u8,
    to: (&[]u8)?,
}

export class PackageRedirectResult {
    redirected: bool,
    replacement: (&[]u8)?,
}

export class PackageMetadata {
    package_json_path: &[]u8,
    root_dir: &[]u8,
    name: (&[]u8)?,
    main: &[]u8,
    module_entry: (&[]u8)?,
    react_native_entry: (&[]u8)?,
    browser_entry: (&[]u8)?,
    redirects: std.ArrayListUnmanaged(PackageRedirect),
    fn init(pkg_json_path: &[]u8): PackageMetadata;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getMain(main_fields: &[]&[]u8): &[]u8;
    fn redirectRequire(target: &[]u8): PackageRedirectResult;
}

export fn parsePackageJson(allocator: std.mem.Allocator, pkg_json_path: &[]u8, content: &[]u8): !PackageMetadata;
export class PackageCache {
    packages: std.StringHashMapUnmanaged(PackageMetadata),
    fn init(): PackageCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn registerPackageJson(_: auto, allocator: std.mem.Allocator, pkg_json_path: &[]u8, content: &[]u8): !&mut PackageMetadata;
    fn getPackage(pkg_json_path: &[]u8): PackageMetadata?;
    fn invalidate(_: auto, allocator: std.mem.Allocator, file_path: &[]u8);
    fn getPackageForModule(allocator: std.mem.Allocator, module_path: &[]u8): !PackageMetadata?;
}

export enum ResolutionKind {
    SourceFile = 0,
    AssetFiles = 1,
    EmptyModule = 2,
    VirtualModule = 3
}

export class ResolutionResult {
    kind: ResolutionKind,
    file_path: &[]u8,
    virtual_code: (&[]u8)?,
}

export class UnableToResolveInfo {
    origin_module_path: &[]u8,
    target_module_name: &[]u8,
    message: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class VirtualFileRecord {
    path: &[]u8,
    content: &[]u8,
    sha1: &[]u8,
    haste_name: (&[]u8)?,
}

export class DependencyGraph {
    project_root: &[]u8,
    source_exts: std.ArrayListUnmanaged([]const u8),
    asset_exts: std.ArrayListUnmanaged([]const u8),
    main_fields: std.ArrayListUnmanaged([]const u8),
    platforms: std.ArrayListUnmanaged([]const u8),
    node_modules_paths: std.ArrayListUnmanaged([]const u8),
    files: std.StringHashMapUnmanaged(VirtualFileRecord),
    haste_map: std.StringHashMapUnmanaged([]const u8),
    package_cache: PackageCache,
    tree_fs: TreeFS,
    has_tree_fs: bool,
    file_change_count: usize,
    fn init(allocator: std.mem.Allocator, project_root: &[]u8): !DependencyGraph;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addFile(_: auto, allocator: std.mem.Allocator, raw_path: &[]u8, content: &[]u8): !void;
    fn removeFile(_: auto, allocator: std.mem.Allocator, raw_path: &[]u8): !bool;
    fn hasFile(abs_path: &[]u8): bool;
    fn getFileContent(abs_path: &[]u8): (&[]u8)?;
    fn getSha1(abs_path: &[]u8): (&[]u8)?;
    fn getAllFiles(allocator: std.mem.Allocator): !std.ArrayListUnmanaged([]const u8);
    fn isAssetFile(file_path: &[]u8): bool;
    fn tryResolveFileWithExts(allocator: std.mem.Allocator, base_path: &[]u8, platform: (&[]u8)?): !([]u8)?;
    fn tryResolveDirectory(allocator: std.mem.Allocator, dir_path: &[]u8, platform: (&[]u8)?): !([]u8)?;
    fn resolveDependency(allocator: std.mem.Allocator, from_file: &[]u8, to_specifier: &[]u8, platform: (&[]u8)?): !ResolutionResult;
    fn matchFilesWithContext(allocator: std.mem.Allocator, dir_path: &[]u8, context: RequireContextParams): !std.ArrayListUnmanaged([]const u8);
}

export fn getTransformCacheKey(allocator: std.mem.Allocator, transformer_config: JsTransformerConfig, project_root: &[]u8, cache_version: &[]u8): ![]u8;
export class CachedTransformEntry {
    code: &[]u8,
    line_count: usize,
    output_type: ModuleOutputType,
    dep_names: std.ArrayListUnmanaged([]const u8),
    dep_async: std.ArrayListUnmanaged(bool),
    dep_optional: std.ArrayListUnmanaged(bool),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SharedTransformResults {
    entries: std.StringHashMapUnmanaged(CachedTransformEntry),
    hits: usize,
    misses: usize,
    fn init(): SharedTransformResults;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(_: auto, key: &[]u8): CachedTransformEntry?;
    fn put(_: auto, allocator: std.mem.Allocator, key: &[]u8, entry: CachedTransformEntry): !void;
    fn clear(_: auto, allocator: std.mem.Allocator);
}

export class TransformFileResult {
    output: std.ArrayListUnmanaged(MixedOutput),
    dependencies: std.ArrayListUnmanaged(GraphDependency),
    fn init(): TransformFileResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MetroTransformer {
    project_root: &[]u8,
    worker_config: JsTransformerConfig,
    cache: SharedTransformResults,
    cache_version: &[]u8,
    base_cache_key: &[]u8,
    max_workers: usize,
    transform_count: usize,
    fn init(allocator: std.mem.Allocator, project_root: &[]u8, worker_config: JsTransformerConfig, max_workers: usize): !MetroTransformer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn transformFile(_: auto, allocator: std.mem.Allocator, file_path: &[]u8, source_code: &[]u8, file_sha1: &[]u8, is_asset: bool, options: MetroTransformOptions): !TransformFileResult;
}

export fn mergeDeltas(allocator: std.mem.Allocator, delta1: DeltaResult, delta2: DeltaResult): !DeltaResult;
export class Graph {
    entry_points: std.ArrayListUnmanaged([]const u8),
    transform_options: MetroTransformOptions,
    dependencies: std.StringHashMapUnmanaged(GraphModule),
    import_bundle_nodes: std.StringHashMapUnmanaged(bool),
    virtual_sources: std.StringHashMapUnmanaged([]const u8),
    fn init(allocator: std.mem.Allocator, entry_points: &[]&[]u8, transform_options: MetroTransformOptions): !Graph;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isEntryPoint(path: &[]u8): bool;
    fn isWeakOrLazy(dep: GraphDependency, opts: GraphTraversalOptions): bool;
    fn traverseDependencies(_: auto, allocator: std.mem.Allocator, roots: &[]&[]u8, dep_graph: &mut DependencyGraph, transformer: &mut MetroTransformer, opts: GraphTraversalOptions): !DeltaResult;
    fn collectUnreachableCycles(_: auto, allocator: std.mem.Allocator, opts: GraphTraversalOptions): !std.ArrayListUnmanaged([]const u8);
    fn reorderGraph(allocator: std.mem.Allocator, opts: GraphTraversalOptions): !std.ArrayListUnmanaged([]const u8);
    fn dfsOrder(allocator: std.mem.Allocator, path: &[]u8, opts: GraphTraversalOptions, visited: &mut std.StringHashMapUnmanaged(bool), ordered: &mut std.ArrayListUnmanaged([]const u8)): !void;
}

export class DeltaCalculator {
    graph: Graph,
    modified_files: std.StringHashMapUnmanaged(bool),
    deleted_files: std.StringHashMapUnmanaged(bool),
    initialized: bool,
    traversal_options: GraphTraversalOptions,
    fn init(allocator: std.mem.Allocator, entry_points: &[]&[]u8, transform_options: MetroTransformOptions, traversal_options: GraphTraversalOptions): !DeltaCalculator;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn markFileChanged(_: auto, allocator: std.mem.Allocator, file_path: &[]u8): !void;
    fn markFileDeleted(_: auto, allocator: std.mem.Allocator, file_path: &[]u8): !void;
    fn getDelta(_: auto, allocator: std.mem.Allocator, dep_graph: &mut DependencyGraph, transformer: &mut MetroTransformer, reset: bool): !DeltaResult;
}

export fn isJsModule(mod: GraphModule): bool;
export fn getJsOutput(mod: GraphModule): !MixedOutput;
export fn injectDefineParams(allocator: std.mem.Allocator, code: &[]u8, module_id: i64, dep_ids: &[]i64, dev_path: (&[]u8)?): ![]u8;
export fn wrapModuleForBundle(allocator: std.mem.Allocator, mod: GraphModule, id_factory: &mut ModuleIdFactory, options: SerializerOptions): ![]u8;
export class ProcessedModule {
    module_path: &[]u8,
    module_id: i64,
    code: &[]u8,
    output: MixedOutput,
}

export fn processModules(allocator: std.mem.Allocator, modules: &[]GraphModule, id_factory: &mut ModuleIdFactory, options: SerializerOptions): !std.ArrayListUnmanaged(ProcessedModule);
export fn getInlineSourceMappingURL(allocator: std.mem.Allocator, source_map_json: &[]u8): ![]u8;
export fn getTransitiveDependencies(allocator: std.mem.Allocator, root_path: &[]u8, graph: Graph): !std.ArrayListUnmanaged([]const u8);
export class SourceMapModuleInfo {
    code: &[]u8,
    path: &[]u8,
    source: &[]u8,
    map: []RawMappingTuple,
    line_count: usize,
    is_ignored: bool,
}

export fn getSourceMapInfo(mod: GraphModule, wrapped_code: &[]u8, original_source: &[]u8, exclude_source: bool, should_ignore: bool): SourceMapModuleInfo;
export fn sourceMapObjectFromInfos(allocator: std.mem.Allocator, infos: &[]SourceMapModuleInfo): !BasicSourceMap;
export fn sourceMapString(allocator: std.mem.Allocator, pre: &[]GraphModule, graph: Graph, id_factory: &mut ModuleIdFactory, options: SerializerOptions): ![]u8;
export fn baseJSBundle(allocator: std.mem.Allocator, entry_point: &[]u8, pre: &[]GraphModule, graph: Graph, id_factory: &mut ModuleIdFactory, options: SerializerOptions): !SerializedBundle;
export fn buildLazyModuleSwitchBundle(allocator: std.mem.Allocator, entry_point: &[]u8, pre: &[]GraphModule, graph: Graph, id_factory: &mut ModuleIdFactory, options: SerializerOptions): ![]u8;
export fn plainJSBundle(allocator: std.mem.Allocator, entry_point: &[]u8, pre: &[]GraphModule, graph: Graph, id_factory: &mut ModuleIdFactory, options: SerializerOptions): ![]u8;
export fn hmrJSBundle(allocator: std.mem.Allocator, delta: DeltaResult, graph: Graph, id_factory: &mut ModuleIdFactory, revision_id: &[]u8, is_initial: bool, options: SerializerOptions): !HmrUpdatePayload;
export fn serializeHmrUpdateJson(allocator: std.mem.Allocator, payload: HmrUpdatePayload): ![]u8;
export fn getAllFiles(allocator: std.mem.Allocator, pre: &[]GraphModule, graph: Graph): !std.ArrayListUnmanaged([]const u8);
export fn getGraphAssetPaths(allocator: std.mem.Allocator, graph: Graph): !std.ArrayListUnmanaged([]const u8);
export class ExplodedSourceMapEntry {
    path: &[]u8,
    first_line_1based: usize,
    map: []RawMappingTuple,
}

export fn getExplodedSourceMap(allocator: std.mem.Allocator, pre: &[]GraphModule, graph: Graph, id_factory: &mut ModuleIdFactory, options: SerializerOptions): !std.ArrayListUnmanaged(ExplodedSourceMapEntry);
export fn getRamBundleInfo(allocator: std.mem.Allocator, entry_point: &[]u8, pre: &[]GraphModule, graph: Graph, id_factory: &mut ModuleIdFactory, preloaded_module_paths: &[]&[]u8, ram_group_heads: &[]&[]u8, options: SerializerOptions): !RamBundleInfo;
export fn createRamBundleGroups(allocator: std.mem.Allocator, group_root_ids: &[]i64, group_members: &[]RamModuleGroup): !std.AutoHashMapUnmanaged(i64, std.ArrayListUnmanaged(i64));
export fn generateAssetCodeFileJs(allocator: std.mem.Allocator, asset_registry_path: &[]u8, asset: MetroAssetData): ![]u8;
export class Bundler {
    project_root: &[]u8,
    dep_graph: DependencyGraph,
    transformer: MetroTransformer,
    dynamic_roots: DynamicRoots,
    is_ready: bool,
    is_ended: bool,
    fn init(allocator: std.mem.Allocator, project_root: &[]u8, worker_config: JsTransformerConfig, max_workers: usize): !Bundler;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getDependencyGraph(_: auto): &mut DependencyGraph;
    fn getDynamicRoots(): &[]&[]u8;
    fn transformFile(_: auto, allocator: std.mem.Allocator, file_path: &[]u8, options: MetroTransformOptions): !TransformFileResult;
    fn hasFile(file_path: &[]u8): bool;
    fn end(_: auto);
}

export class DeltaBundler {
    bundler: &mut Bundler,
    calculators: std.AutoHashMapUnmanaged(u64, *DeltaCalculator),
    next_graph_handle: u64,
    fn init(bundler: &mut Bundler): DeltaBundler;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn buildGraph(_: auto, allocator: std.mem.Allocator, entry_points: &[]&[]u8, transform_options: MetroTransformOptions, traversal_options: GraphTraversalOptions): !struct { handle: u64, delta: DeltaResult };
    fn getDelta(_: auto, allocator: std.mem.Allocator, handle: u64, reset: bool): !DeltaResult;
    fn getGraph(handle: u64): !&mut Graph;
    fn notifyFileChanged(_: auto, allocator: std.mem.Allocator, file_path: &[]u8): !void;
    fn notifyFileDeleted(_: auto, allocator: std.mem.Allocator, file_path: &[]u8): !void;
    fn endGraph(_: auto, allocator: std.mem.Allocator, handle: u64);
}

export class GraphRevision {
    id: &[]u8,
    graph_id: &[]u8,
    handle: u64,
    date_ms: i64,
    pre: std.ArrayListUnmanaged(GraphModule),
    entry_file: &[]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class IncrementalBundler {
    project_root: &[]u8,
    global_prefix: &[]u8,
    bundler: Bundler,
    delta_bundler: DeltaBundler,
    revisions_by_id: std.StringHashMapUnmanaged(GraphRevision),
    revisions_by_graph_id: std.StringHashMapUnmanaged([]const u8),
    next_revision_seq: u64,
    fn init(allocator: std.mem.Allocator, project_root: &[]u8, worker_config: JsTransformerConfig, max_workers: usize): !&mut IncrementalBundler;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getBundler(_: auto): &mut Bundler;
    fn getDeltaBundler(_: auto): &mut DeltaBundler;
    fn hasFile(file_path: &[]u8): bool;
    fn allocRevisionId(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn initializeGraph(_: auto, allocator: std.mem.Allocator, entry_file: &[]u8, transform_options: MetroTransformOptions, resolver_options: MetroResolverOptions, traversal_options: GraphTraversalOptions): !struct { revision_id: []const u8, delta: DeltaResult };
    fn updateGraph(_: auto, allocator: std.mem.Allocator, revision_id: &[]u8, reset: bool): !struct { revision_id: []const u8, delta: DeltaResult };
    fn getRevision(revision_id: &[]u8): GraphRevision?;
    fn getRevisionByGraphId(graph_id: &[]u8): GraphRevision?;
    fn getGraphForRevision(revision_id: &[]u8): !&mut Graph;
    fn end(_: auto);
}

export class MultipartResponse {
    boundary: &[]u8,
    buffer: std.ArrayListUnmanaged(u8),
    ended: bool,
    fn init(): MultipartResponse;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn contentTypeHeader(allocator: std.mem.Allocator): ![]u8;
    fn writeChunk(_: auto, allocator: std.mem.Allocator, headers: &[]KeyValue, data: &[]u8, is_last: bool): !void;
    fn writeProgressChunk(_: auto, allocator: std.mem.Allocator, done: usize, total: usize): !void;
}

export class SymbolicationResult {
    stack: std.ArrayListUnmanaged(SymbolicatedStackFrame),
    code_frame: ([]u8)?,
    fn init(): SymbolicationResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn symbolicateStack(allocator: std.mem.Allocator, frames: &[]InputStackFrame, source_map_json: &[]u8): !SymbolicationResult;
export fn serializeSymbolicationResultJson(allocator: std.mem.Allocator, res: SymbolicationResult): ![]u8;
export class MetroServer {
    project_root: &[]u8,
    server_root: &[]u8,
    incremental_bundler: &mut IncrementalBundler,
    id_factory: ModuleIdFactory,
    root_url_map: RootUrlMap,
    reporter: TerminalReporter,
    platforms: std.ArrayListUnmanaged([]const u8),
    next_build_id: u64,
    port: u16,
    fn init(allocator: std.mem.Allocator, project_root: &[]u8, incremental_bundler: &mut IncrementalBundler, port: u16): !MetroServer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getBundler(_: auto): &mut IncrementalBundler;
    fn resolveEntryFile(_: auto, allocator: std.mem.Allocator, options: BundleOptions): !&[]u8;
    fn getOrCreateRevision(_: auto, allocator: std.mem.Allocator, options: BundleOptions): !&[]u8;
    fn build(_: auto, allocator: std.mem.Allocator, options: BundleOptions): !struct { code: []u8, map: []u8, revision_id: []const u8 };
    fn getOrderedDependencyPaths(_: auto, allocator: std.mem.Allocator, options: BundleOptions): !std.ArrayListUnmanaged([]const u8);
    fn getRamBundleInfo(_: auto, allocator: std.mem.Allocator, options: BundleOptions, preloaded_paths: &[]&[]u8, ram_group_heads: &[]&[]u8): !RamBundleInfo;
    fn processRequest(_: auto, allocator: std.mem.Allocator, req: MetroHttpRequest): !MetroHttpResponse;
    fn handleAssetRequest(_: auto, allocator: std.mem.Allocator, pathname: &[]u8): !MetroHttpResponse;
    fn handleSymbolicateRequest(_: auto, allocator: std.mem.Allocator, body: &[]u8): !MetroHttpResponse;
    fn buildErrorResponse(allocator: std.mem.Allocator, status: u16, err_type: &[]u8, msg: &[]u8): !MetroHttpResponse;
}

export class HmrClientState {
    id: u64,
    opted_into_hmr: bool,
    revision_ids: std.ArrayListUnmanaged([]const u8),
    outbox: std.ArrayListUnmanaged([]u8),
    fn init(id: u64): HmrClientState;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn pushMessage(_: auto, allocator: std.mem.Allocator, json_msg: &[]u8): !void;
}

export class HmrServer {
    project_root: &[]u8,
    incremental_bundler: &mut IncrementalBundler,
    id_factory: &mut ModuleIdFactory,
    clients: std.AutoHashMapUnmanaged(u64, *HmrClientState),
    next_client_id: u64,
    platforms: &[]&[]u8,
    fn init(project_root: &[]u8, incremental_bundler: &mut IncrementalBundler, id_factory: &mut ModuleIdFactory): HmrServer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn onClientConnect(_: auto, allocator: std.mem.Allocator): !u64;
    fn onClientDisconnect(_: auto, allocator: std.mem.Allocator, client_id: u64);
    fn registerEntryPoint(_: auto, allocator: std.mem.Allocator, client_id: u64, request_url: &[]u8): !&[]u8;
    fn onFileChange(_: auto, allocator: std.mem.Allocator, file_path: &[]u8): !usize;
    fn getClientOutbox(client_id: u64): !&[][]u8;
}

export fn createBundleMeta(allocator: std.mem.Allocator, code: &[]u8): ![]u8;
export fn formatBundleName(entry_name: &[]u8, platform: (&[]u8)?, dev: bool): &[]u8;
export fn joinRamModules(allocator: std.mem.Allocator, modules: &[]RamModuleEntry): ![]u8;
export fn encodeIndexedRamBundle(allocator: std.mem.Allocator, info: RamBundleInfo): ![]u8;
export class RamAssetFile {
    relative_path: []u8,
    content: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RamAssetsBundleOutput {
    startup_code: []u8,
    magic_file_bytes: [4]u8,
    module_files: std.ArrayListUnmanaged(RamAssetFile),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn buildRamAssetsOutput(allocator: std.mem.Allocator, info: RamBundleInfo): !RamAssetsBundleOutput;
export enum MetroCliCommand {
    Serve = 0,
    Build = 1,
    Dependencies = 2,
    Help = 3
}

export class ParsedCliInvocation {
    command: MetroCliCommand,
    build_opts: RunBuildOptions,
    serve_opts: RunServerOptions,
    deps_opts: DependenciesCommandOptions,
}

export fn parseMetroCliArgs(argv: &[]&[]u8): !ParsedCliInvocation;
export class ConnectMiddleware {
    server: &mut MetroServer,
    hmr_server: HmrServer,
    fn init(server: &mut MetroServer): ConnectMiddleware;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn handleRequest(_: auto, allocator: std.mem.Allocator, req: MetroHttpRequest): !MetroHttpResponse;
    fn end(_: auto);
}

export fn runMetro(allocator: std.mem.Allocator, project_root: &[]u8, worker_config: JsTransformerConfig, options: RunServerOptions): !&mut MetroServer;
export fn createConnectMiddleware(allocator: std.mem.Allocator, project_root: &[]u8, worker_config: JsTransformerConfig, options: RunServerOptions): !ConnectMiddleware;
export fn runBuild(allocator: std.mem.Allocator, server: &mut MetroServer, options: RunBuildOptions): !BuildOutput;
export enum TransformProfile {
    Default = 0,
    HermesStable = 1,
    HermesCanary = 2
}

export fn parseTransformProfile(name: &[]u8): TransformProfile;
export fn transformProfileToString(profile: TransformProfile): &[]u8;
export class InlineRequiresConfig {
    enabled: bool,
    block_list: std.StringHashMapUnmanaged(bool),
    non_inlined_requires: std.ArrayListUnmanaged([]const u8),
    fn init(enabled: bool): InlineRequiresConfig;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addBlockedModule(_: auto, allocator: std.mem.Allocator, module_path: &[]u8): !void;
    fn isBlocked(module_path: &[]u8): bool;
    fn shouldInlineForModule(module_path: &[]u8): bool;
}

export class CalculatedTransformOptions {
    base: MetroTransformOptions,
    profile: TransformProfile,
    inline_requires_enabled: bool,
    preloaded_modules: std.ArrayListUnmanaged([]const u8),
    ram_groups: std.ArrayListUnmanaged([]const u8),
    enable_babel_runtime: bool,
    fn init(base: MetroTransformOptions): CalculatedTransformOptions;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn calcTransformerOptions(allocator: std.mem.Allocator, entry_files: &[]&[]u8, base_options: MetroTransformOptions, inline_cfg: InlineRequiresConfig, preloaded_modules: &[]&[]u8, ram_groups: &[]&[]u8): !CalculatedTransformOptions;
export fn resolveInlineRequiresForPath(base_options: MetroTransformOptions, inline_cfg: InlineRequiresConfig, file_path: &[]u8): MetroTransformOptions;
export fn resolveDependencyWithBundler(allocator: std.mem.Allocator, bundler: &mut Bundler, from_file: &[]u8, to_specifier: &[]u8, platform: (&[]u8)?, resolver_options: MetroResolverOptions): !ResolutionResult;
export fn transformFileWithHelpers(allocator: std.mem.Allocator, bundler: &mut Bundler, file_path: &[]u8, base_options: MetroTransformOptions, inline_cfg: InlineRequiresConfig): !&[]u8;
export enum WsOpcode {
    Continuation = 0,
    Text = 1,
    Binary = 2,
    Close = 8,
    Ping = 9,
    Pong = 10
}

export class WsFrame {
    fin: bool,
    opcode: WsOpcode,
    masked: bool,
    payload: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn computeWebSocketAcceptKey(allocator: std.mem.Allocator, client_key: &[]u8): ![]u8;
export fn buildWebSocketHandshakeResponse(allocator: std.mem.Allocator, client_key: &[]u8): ![]u8;
export fn encodeWebSocketFrame(allocator: std.mem.Allocator, opcode: WsOpcode, payload: &[]u8): ![]u8;
export fn decodeWebSocketFrame(allocator: std.mem.Allocator, raw: &[]u8): !WsFrame;
export class WebSocketEndpointRegistry {
    endpoints: std.StringHashMapUnmanaged(usize),
    total_connections: usize,
    active_connections: usize,
    fn init(): WebSocketEndpointRegistry;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn registerEndpoint(_: auto, allocator: std.mem.Allocator, path: &[]u8): !void;
    fn hasEndpoint(path: &[]u8): bool;
    fn recordConnect(_: auto, path: &[]u8): bool;
    fn recordDisconnect(_: auto, path: &[]u8);
}

export class WorkerTransformJob {
    filename: &[]u8,
    source_code: &[]u8,
    project_root: &[]u8,
    is_asset: bool,
    options: MetroTransformOptions,
}

export class WorkerTransformOutput {
    filename: &[]u8,
    code: &[]u8,
    line_count: usize,
    dependency_count: usize,
    sha1_hex: &[]u8,
    succeeded: bool,
    error_message: (&[]u8)?,
}

export class WorkerErrorInfo {
    error_type: &[]u8,
    message: &[]u8,
    filename: &[]u8,
    line_number: u32,
    column: u32,
}

export fn formatWorkerError(allocator: std.mem.Allocator, info: WorkerErrorInfo): ![]u8;
export fn executeWorkerJob(allocator: std.mem.Allocator, worker_config: JsTransformerConfig, job: WorkerTransformJob): !WorkerTransformOutput;
export class WorkerFarmStats {
    max_workers: usize,
    jobs_submitted: usize,
    jobs_completed: usize,
    jobs_failed: usize,
    is_ended: bool,
}

export class WorkerFarm {
    worker_config: JsTransformerConfig,
    stats: WorkerFarmStats,
    pending_jobs: std.ArrayListUnmanaged(WorkerTransformJob),
    fn init(worker_config: JsTransformerConfig, max_workers: usize): WorkerFarm;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn enqueue(_: auto, allocator: std.mem.Allocator, job: WorkerTransformJob): !void;
    fn transform(_: auto, allocator: std.mem.Allocator, job: WorkerTransformJob): !WorkerTransformOutput;
    fn drainAll(_: auto, allocator: std.mem.Allocator): !std.ArrayListUnmanaged(WorkerTransformOutput);
    fn end(_: auto);
}

export class RamSourceMapMetadata {
    version: u32,
    x_facebook_offsets: std.ArrayListUnmanaged(usize),
    x_metro_module_paths: std.ArrayListUnmanaged([]const u8),
    section_count: usize,
    json: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn buildRamSourcemapWithMetadata(allocator: std.mem.Allocator, info: RamBundleInfo, fix_wrapper_offset: bool): !RamSourceMapMetadata;
export fn computeResponseETag(allocator: std.mem.Allocator, body: &[]u8): ![]u8;
export fn checkIfNoneMatch(req: MetroHttpRequest, etag: &[]u8): bool;
export fn hasAllowedSourceSuffix(file_path: &[]u8): bool;
export fn isSafeProjectFilePath(allocator: std.mem.Allocator, project_root: &[]u8, requested_rel: &[]u8): !bool;
export class DevClientActionLog {
    reload_count: usize,
    opened_frames: std.ArrayListUnmanaged([]u8),
    broadcast_messages: std.ArrayListUnmanaged([]u8),
    fn init(): DevClientActionLog;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn handleDevInspectorVersion(allocator: std.mem.Allocator): !MetroHttpResponse;
export fn handleReloadEndpoint(allocator: std.mem.Allocator, log: &mut DevClientActionLog): !MetroHttpResponse;
export fn handleOpenStackFrameEndpoint(allocator: std.mem.Allocator, req: MetroHttpRequest, log: &mut DevClientActionLog): !MetroHttpResponse;
export fn handleBroadcastMessageEndpoint(allocator: std.mem.Allocator, req: MetroHttpRequest, log: &mut DevClientActionLog): !MetroHttpResponse;
export fn handleSourceFileRequest(allocator: std.mem.Allocator, server: &mut MetroServer, rel_file_path: &[]u8): !MetroHttpResponse;
export fn buildMultipartBundleResponse(allocator: std.mem.Allocator, server: &mut MetroServer, options: BundleOptions): !MetroHttpResponse;
export fn dispatchMetroHttpRequest(allocator: std.mem.Allocator, server: &mut MetroServer, req: MetroHttpRequest, dev_log: &mut DevClientActionLog): !MetroHttpResponse;
export enum ResolutionFailureKind {
    RelativeFileNotFound = 0,
    PackageNotFound = 1,
    HasteModuleNotFound = 2,
    AssetNotFound = 3,
    InvalidPackageJson = 4,
    BlockedByExclusionList = 5
}

export class ResolutionDiagnostic {
    kind: ResolutionFailureKind,
    origin_module_path: &[]u8,
    target_module_name: &[]u8,
    platform: (&[]u8)?,
    candidate_paths: std.ArrayListUnmanaged([]u8),
    hint: &[]u8,
    fn init(kind: ResolutionFailureKind, origin: &[]u8, target: &[]u8, platform: (&[]u8)?): ResolutionDiagnostic;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addCandidate(_: auto, allocator: std.mem.Allocator, candidate: &[]u8): !void;
    fn formatMessage(allocator: std.mem.Allocator): ![]u8;
}

export fn diagnoseResolutionFailure(allocator: std.mem.Allocator, dep_graph: DependencyGraph, from_file: &[]u8, to_specifier: &[]u8, platform: (&[]u8)?): !ResolutionDiagnostic;
export fn discoverAssetVariantsInGraph(allocator: std.mem.Allocator, dep_graph: DependencyGraph, asset_path: &[]u8): !std.ArrayListUnmanaged(AssetVariant);
export class FileMapConfigSummary {
    project_root: &[]u8,
    watch_folders_count: usize,
    extensions_count: usize,
    platforms_count: usize,
    enable_symlinks: bool,
    use_watchman: bool,
}

export fn summarizeFileMapConfig(dep_graph: DependencyGraph, watch_folders: &[]&[]u8, enable_symlinks: bool, use_watchman: bool): FileMapConfigSummary;
export enum ActionPhase {
    Start = 0,
    End = 1,
    Point = 2
}

export class ActionLogEntry {
    action_name: &[]u8,
    action_phase: ActionPhase,
    start_timestamp_ms: i64,
    duration_ms: i64,
    log_session: &[]u8,
    extra_info: &[]u8,
}

export class MetroActionLogger {
    session_id: &[]u8,
    entries: std.ArrayListUnmanaged(ActionLogEntry),
    logical_clock_ms: i64,
    fn init(session_id: &[]u8): MetroActionLogger;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn advanceClock(_: auto, delta_ms: i64);
    fn createActionStartEntry(_: auto, allocator: std.mem.Allocator, action_name: &[]u8, extra_info: &[]u8): !ActionLogEntry;
    fn createActionEndEntry(_: auto, allocator: std.mem.Allocator, start_entry: ActionLogEntry): !ActionLogEntry;
    fn count(): usize;
    fn serializeEntriesJson(allocator: std.mem.Allocator): ![]u8;
}

export class PerfPoint {
    name: &[]u8,
    timestamp_ms: i64,
}

export class PerfSpan {
    name: &[]u8,
    start_ms: i64,
    end_ms: i64,
    is_ended: bool,
    points: std.ArrayListUnmanaged(PerfPoint),
    annotations: std.ArrayListUnmanaged(KeyValue),
    fn start(name: &[]u8, start_ms: i64): PerfSpan;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn point(_: auto, allocator: std.mem.Allocator, point_name: &[]u8, ts_ms: i64): !void;
    fn annotate(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn end(_: auto, end_ms: i64);
    fn durationMs(): i64;
}

export class MetroBundleCache {
    entries: std.StringHashMapUnmanaged(CacheValue),
    max_entries: usize,
    hits: usize,
    misses: usize,
    writes: usize,
    fn init(max_entries: usize): MetroBundleCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn computeKey(allocator: std.mem.Allocator, namespace: &[]u8, descriptor: &[]u8): ![]u8;
    fn get(_: auto, key: &[]u8): (&[]u8)?;
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, payload: &[]u8): !void;
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn size(): usize;
    fn hitRate(): f64;
}

export fn toJscSafeUrl(allocator: std.mem.Allocator, url: &[]u8): ![]u8;
export fn toNormalUrl(allocator: std.mem.Allocator, jsc_url: &[]u8): ![]u8;
export fn extractSourceMappingUrl(code: &[]u8): (&[]u8)?;
export fn extractSourceUrl(code: &[]u8): (&[]u8)?;
export fn stripTrailingSourceMapComments(code: &[]u8): &[]u8;
export class BundleMetrics {
    total_bytes: usize,
    total_lines: usize,
    module_count: usize,
    has_inline_source_map: bool,
    has_external_source_map: bool,
}

export fn analyzeBundleMetrics(bundle_code: &[]u8): BundleMetrics;
