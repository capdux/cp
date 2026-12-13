// Type definitions for CP

export error ConfigError { UnsupportedExtension, YamlNotSupported, ConfigNotFound, InvalidJson, InvalidConfig, IoFailure, OutOfMemory }

export class TlsConfig {
    enabled: bool,
    key: (&[]u8)?,
    cert: (&[]u8)?,
    ca: (&[]u8)?,
}

export class KeyValueStr {
    key: &[]u8,
    value: &[]u8,
}

export class ResolverConfig {
    asset_exts: &[]&[]u8,
    asset_resolutions: &[]&[]u8,
    platforms: &[]&[]u8,
    source_exts: &[]&[]u8,
    block_list_pattern: &[]u8,
    dependency_extractor: (&[]u8)?,
    disable_hierarchical_lookup: bool,
    empty_module_path: &[]u8,
    enable_global_packages: bool,
    extra_node_modules: &[]KeyValueStr,
    haste_impl_module_path: (&[]u8)?,
    node_modules_paths: &[]&[]u8,
    resolver_main_fields: &[]&[]u8,
    unstable_allow_virtual_modules: bool,
    unstable_apply_browser_spec_after_exports: bool,
    unstable_condition_names: &[]&[]u8,
    unstable_enable_package_exports: bool,
    unstable_incremental_resolution: bool,
    unstable_resolve_exports_from_package_root: bool,
    use_watchman: bool,
}

export class SerializerConfig {
    polyfill_module_names: &[]&[]u8,
    unstable_inline_dependency_map: bool,
    unstable_lazily_define_modules: bool,
}

export class ServerConfig {
    forward_client_logs: bool,
    port: u16,
    unstable_middleware: &[]&[]u8,
    unstable_priority_middleware: &[]&[]u8,
    unstable_server_root: (&[]u8)?,
    use_global_hotkey: bool,
    verify_connections: bool,
    tls: TlsConfig,
}

export class SymbolicatorConfig {
    enabled: bool,
}

export class MinifierConfig {
    mangle_toplevel: bool,
    output_ascii_only: bool,
    output_quote_style: u8,
    output_wrap_iife: bool,
    source_map_include_sources: bool,
    toplevel: bool,
    compress_reduce_funcs: bool,
}

export class TransformerConfig {
    asset_plugins: &[]&[]u8,
    async_require_module_path: &[]u8,
    asset_registry_path: &[]u8,
    babel_transformer_path: &[]u8,
    dynamic_deps_in_packages: &[]u8,
    enable_babel_rc_lookup: bool,
    enable_babel_runtime: bool,
    global_prefix: &[]u8,
    hermes_parser: bool,
    minifier_config: MinifierConfig,
    minifier_path: &[]u8,
    optimization_size_limit: usize,
    public_path: &[]u8,
    allow_optional_dependencies: bool,
    unstable_allow_require_context: bool,
    unstable_dependency_map_reserved_name: (&[]u8)?,
    unstable_disable_module_wrapping: bool,
    unstable_disable_normalize_pseudo_globals: bool,
    unstable_compact_output: bool,
    unstable_disable_input_ast_cloning: bool,
    unstable_memoize_inline_requires: bool,
    unstable_share_transform_results: bool,
    unstable_worker_threads: bool,
}

export class HealthCheckConfig {
    enabled: bool,
    file_prefix: &[]u8,
    interval: u32,
    timeout: u32,
}

export class AutoSaveCacheConfig {
    enabled: bool,
    debounce_ms: u32,
}

export class WatchmanConfig {
    defer_states: &[]&[]u8,
}

export class WatcherConfig {
    additional_exts: &[]&[]u8,
    health_check: HealthCheckConfig,
    unstable_lazy_sha1: bool,
    unstable_auto_save_cache: AutoSaveCacheConfig,
    watchman: WatchmanConfig,
}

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

export class ResolverOverrides {
    asset_exts: (&[]&[]u8)?,
    asset_resolutions: (&[]&[]u8)?,
    platforms: (&[]&[]u8)?,
    source_exts: (&[]&[]u8)?,
    block_list_pattern: (&[]u8)?,
    dependency_extractor: (&[]u8)?,
    disable_hierarchical_lookup: bool?,
    empty_module_path: (&[]u8)?,
    enable_global_packages: bool?,
    haste_impl_module_path: (&[]u8)?,
    node_modules_paths: (&[]&[]u8)?,
    resolver_main_fields: (&[]&[]u8)?,
    unstable_enable_package_exports: bool?,
    use_watchman: bool?,
}

export class SerializerOverrides {
    polyfill_module_names: (&[]&[]u8)?,
    unstable_inline_dependency_map: bool?,
    unstable_lazily_define_modules: bool?,
}

export class ServerOverrides {
    forward_client_logs: bool?,
    port: u16?,
    unstable_middleware: (&[]&[]u8)?,
    unstable_priority_middleware: (&[]&[]u8)?,
    unstable_server_root: (&[]u8)?,
    use_global_hotkey: bool?,
    verify_connections: bool?,
    tls: TlsConfig?,
}

export class TransformerOverrides {
    babel_transformer_path: (&[]u8)?,
    minifier_path: (&[]u8)?,
    global_prefix: (&[]u8)?,
    hermes_parser: bool?,
    optimization_size_limit: usize?,
    public_path: (&[]u8)?,
    allow_optional_dependencies: bool?,
    unstable_compact_output: bool?,
    unstable_worker_threads: bool?,
}

export class WatcherOverrides {
    additional_exts: (&[]&[]u8)?,
    health_check: HealthCheckConfig?,
    unstable_lazy_sha1: bool?,
    unstable_auto_save_cache: AutoSaveCacheConfig?,
    watchman: WatchmanConfig?,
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

export class ArgvInput {
    config: (&[]u8)?,
    cwd: (&[]u8)?,
    port: u16?,
    project_root: (&[]u8)?,
    watch_folders: (&[]&[]u8)?,
    asset_exts: (&[]&[]u8)?,
    source_exts: (&[]&[]u8)?,
    platforms: (&[]&[]u8)?,
    max_workers: u32?,
    transformer: (&[]u8)?,
    reset_cache: bool?,
    verbose: bool?,
}

export class ConfigResult {
    is_empty: bool,
    filepath: &[]u8,
    overrides: MetroConfigOverrides,
}

export class PerfLogger {
    active_spans: usize,
    fn start(_: auto, _name: &[]u8);
    fn end(_: auto, _name: &[]u8);
    fn annotate(_key: &[]u8, _val: &[]u8);
    fn point(_name: &[]u8);
    fn subSpan(_: auto): &mut PerfLogger;
}

export class ConfigValidationResult {
    valid: bool,
    warning_count: usize,
    error_message: (&[]u8)?,
}

export class ModuleIdFactory {
    map: std.StringHashMap(u32),
    next_id: u32,
    fn init(allocator: std.mem.Allocator): ModuleIdFactory;
    fn deinit(_: auto);
    fn getId(_: auto, module_path: &[]u8): !u32;
    fn count(): usize;
}

export fn defaultCreateModuleIdFactory(allocator: std.mem.Allocator): ModuleIdFactory;
export fn getMaxWorkers(workers: u32?, cores_override: u32?): u32;
export fn escapeRegExpPattern(allocator: std.mem.Allocator, pattern: &[]u8, sep: u8): ![]u8;
export fn exclusionList(allocator: std.mem.Allocator, additional_exclusions: &[]&[]u8): ![]u8;
export fn isExcludedPath(file_path: &[]u8, additional_exclusions: &[]&[]u8): bool;
export fn getRunModuleStatement(allocator: std.mem.Allocator, module_id: u32, global_prefix: &[]u8): ![]u8;
export fn isThirdPartyModule(module_path: &[]u8): bool;
export fn noopPerfLoggerFactory(): PerfLogger;
export fn getDefaultValues(project_root: &[]u8): MetroConfig;
export fn getDefaultConfig(root_path: &[]u8): MetroConfig;
export fn validConfig(): MetroConfig;
export fn hasAssetExt(ext: &[]u8): bool;
export fn hasSourceExt(ext: &[]u8): bool;
export fn isSupportedJsExt(ext: &[]u8): bool;
export fn isSupportedTsExt(ext: &[]u8): bool;
export fn isYamlExt(ext: &[]u8): bool;
export fn pathExtname(file_path: &[]u8): &[]u8;
export fn pathDirname(file_path: &[]u8): &[]u8;
export fn pathBasename(file_path: &[]u8): &[]u8;
export fn isExistingFile(file_path: &[]u8): bool;
export fn concatUnique(allocator: std.mem.Allocator, first: &[]&[]u8, second: &[]&[]u8): !&[]&[]u8;
export fn mergeConfigObjects(allocator: std.mem.Allocator, base: MetroConfig, overrides: MetroConfigOverrides): !MetroConfig;
export fn mergeConfig(allocator: std.mem.Allocator, base: MetroConfig, configs: &[]MetroConfigOverrides): !MetroConfig;
export fn overrideConfigWithArguments(allocator: std.mem.Allocator, config: MetroConfig, argv: ArgvInput): !MetroConfig;
export fn validateConfig(config: MetroConfig): ConfigValidationResult;
export fn parseConfigJson(allocator: std.mem.Allocator, content: &[]u8, from_package_json: bool): !MetroConfigOverrides;
export fn loadConfigFile(allocator: std.mem.Allocator, absolute_path: &[]u8): !ConfigResult;
export fn searchForConfigFile(allocator: std.mem.Allocator, start_dir: &[]u8, stop_dir: &[]u8): !([]u8)?;
export fn resolveConfig(allocator: std.mem.Allocator, file_path: (&[]u8)?, cwd: (&[]u8)?): !ConfigResult;
export fn loadConfig(allocator: std.mem.Allocator, argv: ArgvInput, default_overrides: MetroConfigOverrides): !MetroConfig;
