// metro-config/src/types.cp — Metro configuration data types and error definitions
const std = @import("std");

pub err ConfigError {
    UnsupportedExtension,
    YamlNotSupported,
    ConfigNotFound,
    InvalidJson,
    InvalidConfig,
    IoFailure,
    OutOfMemory,
}

pub struct TlsConfig {
    pub enabled: bool = false,
    pub key: ([]const u8)? = null,
    pub cert: ([]const u8)? = null,
    pub ca: ([]const u8)? = null,
}

pub struct KeyValueStr {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct ResolverConfig {
    pub asset_exts: []const []const u8 = &.{},
    pub asset_resolutions: []const []const u8 = &.{},
    pub platforms: []const []const u8 = &.{},
    pub source_exts: []const []const u8 = &.{},
    pub block_list_pattern: []const u8 = "(/__tests__/.*)$",
    pub dependency_extractor: ([]const u8)? = null,
    pub disable_hierarchical_lookup: bool = false,
    pub empty_module_path: []const u8 = "metro:runtime/modules/empty-module",
    pub enable_global_packages: bool = false,
    pub extra_node_modules: []const KeyValueStr = &.{},
    pub haste_impl_module_path: ([]const u8)? = null,
    pub node_modules_paths: []const []const u8 = &.{},
    pub resolver_main_fields: []const []const u8 = &.{},
    pub unstable_allow_virtual_modules: bool = false,
    pub unstable_apply_browser_spec_after_exports: bool = true,
    pub unstable_condition_names: []const []const u8 = &.{},
    pub unstable_enable_package_exports: bool = true,
    pub unstable_incremental_resolution: bool = false,
    pub unstable_resolve_exports_from_package_root: bool = true,
    pub use_watchman: bool = true,
}

pub struct SerializerConfig {
    pub polyfill_module_names: []const []const u8 = &.{},
    pub unstable_inline_dependency_map: bool = false,
    pub unstable_lazily_define_modules: bool = false,
}

pub struct ServerConfig {
    pub forward_client_logs: bool = true,
    pub port: u16 = 8081,
    pub unstable_middleware: []const []const u8 = &.{},
    pub unstable_priority_middleware: []const []const u8 = &.{},
    pub unstable_server_root: ([]const u8)? = null,
    pub use_global_hotkey: bool = true,
    pub verify_connections: bool = false,
    pub tls: TlsConfig = TlsConfig{},
}

pub struct SymbolicatorConfig {
    pub enabled: bool = true,
}

pub struct MinifierConfig {
    pub mangle_toplevel: bool = false,
    pub output_ascii_only: bool = true,
    pub output_quote_style: u8 = 3,
    pub output_wrap_iife: bool = true,
    pub source_map_include_sources: bool = false,
    pub toplevel: bool = false,
    pub compress_reduce_funcs: bool = false,
}

pub struct TransformerConfig {
    pub asset_plugins: []const []const u8 = &.{},
    pub async_require_module_path: []const u8 = "metro:runtime/modules/asyncRequire",
    pub asset_registry_path: []const u8 = "missing-asset-registry-path",
    pub babel_transformer_path: []const u8 = "metro-babel-transformer",
    pub dynamic_deps_in_packages: []const u8 = "throwAtRuntime",
    pub enable_babel_rc_lookup: bool = true,
    pub enable_babel_runtime: bool = true,
    pub global_prefix: []const u8 = "",
    pub hermes_parser: bool = false,
    pub minifier_config: MinifierConfig = MinifierConfig{},
    pub minifier_path: []const u8 = "metro-minify-terser",
    pub optimization_size_limit: usize = 150 * 1024,
    pub public_path: []const u8 = "/assets",
    pub allow_optional_dependencies: bool = true,
    pub unstable_allow_require_context: bool = false,
    pub unstable_dependency_map_reserved_name: ([]const u8)? = null,
    pub unstable_disable_module_wrapping: bool = false,
    pub unstable_disable_normalize_pseudo_globals: bool = false,
    pub unstable_compact_output: bool = false,
    pub unstable_disable_input_ast_cloning: bool = true,
    pub unstable_memoize_inline_requires: bool = false,
    pub unstable_share_transform_results: bool = true,
    pub unstable_worker_threads: bool = false,
}

pub struct HealthCheckConfig {
    pub enabled: bool = false,
    pub file_prefix: []const u8 = ".metro-health-check",
    pub interval: u32 = 30000,
    pub timeout: u32 = 5000,
}

pub struct AutoSaveCacheConfig {
    pub enabled: bool = true,
    pub debounce_ms: u32 = 5000,
}

pub struct WatchmanConfig {
    pub defer_states: []const []const u8 = &.{},
}

pub struct WatcherConfig {
    pub additional_exts: []const []const u8 = &.{},
    pub health_check: HealthCheckConfig = HealthCheckConfig{},
    pub unstable_lazy_sha1: bool = true,
    pub unstable_auto_save_cache: AutoSaveCacheConfig = AutoSaveCacheConfig{},
    pub watchman: WatchmanConfig = WatchmanConfig{},
}

pub struct MetroConfig {
    pub resolver: ResolverConfig = ResolverConfig{},
    pub serializer: SerializerConfig = SerializerConfig{},
    pub server: ServerConfig = ServerConfig{},
    pub symbolicator: SymbolicatorConfig = SymbolicatorConfig{},
    pub transformer: TransformerConfig = TransformerConfig{},
    pub watcher: WatcherConfig = WatcherConfig{},
    pub cache_version: []const u8 = "1.0",
    pub project_root: []const u8 = "",
    pub sticky_workers: bool = true,
    pub watch_folders: []const []const u8 = &.{},
    pub transformer_path: []const u8 = "metro-transform-worker",
    pub unstable_hedge_cache_reads_after_ms: u32? = null,
    pub max_workers: u32 = 1,
    pub reset_cache: bool = false,
    pub verbose: bool = true,

    pub fn clone(): MetroConfig {
        return MetroConfig{
            resolver: _.resolver,
            serializer: _.serializer,
            server: _.server,
            symbolicator: _.symbolicator,
            transformer: _.transformer,
            watcher: _.watcher,
            cache_version: _.cache_version,
            project_root: _.project_root,
            sticky_workers: _.sticky_workers,
            watch_folders: _.watch_folders,
            transformer_path: _.transformer_path,
            unstable_hedge_cache_reads_after_ms: _.unstable_hedge_cache_reads_after_ms,
            max_workers: _.max_workers,
            reset_cache: _.reset_cache,
            verbose: _.verbose,
        };
    }
}

pub struct ResolverOverrides {
    pub asset_exts: ([]const []const u8)? = null,
    pub asset_resolutions: ([]const []const u8)? = null,
    pub platforms: ([]const []const u8)? = null,
    pub source_exts: ([]const []const u8)? = null,
    pub block_list_pattern: ([]const u8)? = null,
    pub dependency_extractor: ([]const u8)? = null,
    pub disable_hierarchical_lookup: bool? = null,
    pub empty_module_path: ([]const u8)? = null,
    pub enable_global_packages: bool? = null,
    pub haste_impl_module_path: ([]const u8)? = null,
    pub node_modules_paths: ([]const []const u8)? = null,
    pub resolver_main_fields: ([]const []const u8)? = null,
    pub unstable_enable_package_exports: bool? = null,
    pub use_watchman: bool? = null,
}

pub struct SerializerOverrides {
    pub polyfill_module_names: ([]const []const u8)? = null,
    pub unstable_inline_dependency_map: bool? = null,
    pub unstable_lazily_define_modules: bool? = null,
}

pub struct ServerOverrides {
    pub forward_client_logs: bool? = null,
    pub port: u16? = null,
    pub unstable_middleware: ([]const []const u8)? = null,
    pub unstable_priority_middleware: ([]const []const u8)? = null,
    pub unstable_server_root: ([]const u8)? = null,
    pub use_global_hotkey: bool? = null,
    pub verify_connections: bool? = null,
    pub tls: TlsConfig? = null,
}

pub struct TransformerOverrides {
    pub babel_transformer_path: ([]const u8)? = null,
    pub minifier_path: ([]const u8)? = null,
    pub global_prefix: ([]const u8)? = null,
    pub hermes_parser: bool? = null,
    pub optimization_size_limit: usize? = null,
    pub public_path: ([]const u8)? = null,
    pub allow_optional_dependencies: bool? = null,
    pub unstable_compact_output: bool? = null,
    pub unstable_worker_threads: bool? = null,
}

pub struct WatcherOverrides {
    pub additional_exts: ([]const []const u8)? = null,
    pub health_check: HealthCheckConfig? = null,
    pub unstable_lazy_sha1: bool? = null,
    pub unstable_auto_save_cache: AutoSaveCacheConfig? = null,
    pub watchman: WatchmanConfig? = null,
}

pub struct MetroConfigOverrides {
    pub resolver: ResolverOverrides? = null,
    pub serializer: SerializerOverrides? = null,
    pub server: ServerOverrides? = null,
    pub transformer: TransformerOverrides? = null,
    pub watcher: WatcherOverrides? = null,
    pub cache_version: ([]const u8)? = null,
    pub project_root: ([]const u8)? = null,
    pub sticky_workers: bool? = null,
    pub watch_folders: ([]const []const u8)? = null,
    pub transformer_path: ([]const u8)? = null,
    pub unstable_hedge_cache_reads_after_ms: u32? = null,
    pub max_workers: u32? = null,
    pub reset_cache: bool? = null,
    pub verbose: bool? = null,
}

pub struct ArgvInput {
    pub config: ([]const u8)? = null,
    pub cwd: ([]const u8)? = null,
    pub port: u16? = null,
    pub project_root: ([]const u8)? = null,
    pub watch_folders: ([]const []const u8)? = null,
    pub asset_exts: ([]const []const u8)? = null,
    pub source_exts: ([]const []const u8)? = null,
    pub platforms: ([]const []const u8)? = null,
    pub max_workers: u32? = null,
    pub transformer: ([]const u8)? = null,
    pub reset_cache: bool? = null,
    pub verbose: bool? = null,
}

pub struct ConfigResult {
    pub is_empty: bool,
    pub filepath: []const u8,
    pub overrides: MetroConfigOverrides,
}

pub struct PerfLogger {
    pub active_spans: usize = 0,

    pub fn start(*_, _name: []const u8) { _.active_spans += 1; }
    pub fn end(*_, _name: []const u8) {
        if (_.active_spans > 0) { _.active_spans -= 1; }
    }
    pub fn annotate(_key: []const u8, _val: []const u8) {}
    pub fn point(_name: []const u8) {}
    pub fn subSpan(*_): *PerfLogger { return _; }
}

pub struct ConfigValidationResult {
    pub valid: bool,
    pub warning_count: usize,
    pub error_message: ([]const u8)? = null,
}
