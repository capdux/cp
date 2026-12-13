// Type definitions for CP

export error TransformWorkerError { ReservedStringFound, InvalidDynamicDepsBehavior, MinifierLoadFailed, InvalidRequireCall, InvalidJson, OutOfMemory }

export enum DynamicDepsBehavior {
    Reject = 0,
    ThrowAtRuntime = 1
}

export class LineCountInfo {
    line_count: usize,
    last_line_column: usize,
}

export fn countLines(code: &[]u8): LineCountInfo;
export class TerminatedMapResult {
    line_count: usize,
    map: []RawMappingTuple,
}

export fn countLinesAndTerminateMap(allocator: std.mem.Allocator, code: &[]u8, mappings: &[]RawMappingTuple): !TerminatedMapResult;
export fn getDynamicDepsBehavior(in_packages: &[]u8, filename: &[]u8): !DynamicDepsBehavior;
export fn checkReservedStrings(source_code: &[]u8, custom_dep_map_name: (&[]u8)?): !void;
export enum MinifierKind {
    Terser = 0,
    Passthrough = 1
}

export fn getMinifier(minifier_path: &[]u8): !MinifierKind;
export fn runMinifier(allocator: std.mem.Allocator, minifier_path: &[]u8, code: &[]u8, filename: &[]u8, config: TerserConfig): !MinifierResult;
export class AssetData {
    name: &[]u8,
    type_ext: &[]u8,
    http_server_location: &[]u8,
    hash: &[]u8,
    width: u32,
    height: u32,
    scales: &[]f64,
}

export fn generateAssetCode(allocator: std.mem.Allocator, filename: &[]u8, src_bytes: &[]u8, asset_registry_path: &[]u8, public_path: &[]u8, url_path: (&[]u8)?): ![]u8;
export fn wrapModule(allocator: std.mem.Allocator, code: &[]u8, global_prefix: &[]u8, import_default: &[]u8, import_all: &[]u8, dep_map_name: &[]u8): ![]u8;
export fn wrapJson(allocator: std.mem.Allocator, json_code: &[]u8, global_prefix: &[]u8): ![]u8;
export fn wrapScript(allocator: std.mem.Allocator, code: &[]u8): ![]u8;
export enum TransformFileType {
    Module = 0,
    Script = 1,
    Asset = 2
}

export enum OutputType {
    JsModule = 0,
    JsModuleAsset = 1,
    JsScript = 2
}

export class JsTransformerConfig {
    asset_registry_path: &[]u8,
    async_require_module_path: &[]u8,
    babel_transformer_path: &[]u8,
    dynamic_deps_in_packages: &[]u8,
    enable_babel_rc_lookup: bool,
    enable_babel_runtime: bool,
    global_prefix: &[]u8,
    hermes_parser: bool,
    minifier_config: TerserConfig,
    minifier_path: &[]u8,
    optimization_size_limit: usize,
    public_path: &[]u8,
    allow_optional_dependencies: bool,
    unstable_dependency_map_reserved_name: (&[]u8)?,
    unstable_disable_module_wrapping: bool,
    unstable_disable_normalize_pseudo_globals: bool,
    unstable_compact_output: bool,
    unstable_allow_require_context: bool,
}

export class JsTransformOptions {
    dev: bool,
    experimental_import_support: bool,
    hot: bool,
    inline_platform: bool,
    inline_requires: bool,
    minify: bool,
    platform: &[]u8,
    file_type: TransformFileType,
    non_inlined_requires: &[]&[]u8,
    unstable_transform_profile: &[]u8,
}

export class TransformDependency {
    name: &[]u8,
    is_async: bool,
    is_optional: bool,
    line: u32,
}

export class TransformOutputData {
    code: []u8,
    line_count: usize,
    map: []RawMappingTuple,
    is_es_module: bool,
    has_cjs_exports: bool,
}

export class TransformOutput {
    output_type: OutputType,
    data: TransformOutputData,
}

export class TransformResult {
    dependencies: []TransformDependency,
    output: []TransformOutput,
}

export fn collectDependenciesFromSource(allocator: std.mem.Allocator, source: &[]u8, dynamic_behavior: DynamicDepsBehavior): ![]TransformDependency;
export fn transformJSON(allocator: std.mem.Allocator, config: JsTransformerConfig, filename: &[]u8, source_code: &[]u8, options: JsTransformOptions): !TransformResult;
export fn transformAsset(allocator: std.mem.Allocator, config: JsTransformerConfig, filename: &[]u8, data: &[]u8, options: JsTransformOptions, asset_url_path: (&[]u8)?): !TransformResult;
export fn transformJS(allocator: std.mem.Allocator, config: JsTransformerConfig, filename: &[]u8, source_code: &[]u8, options: JsTransformOptions): !TransformResult;
export fn transform(allocator: std.mem.Allocator, config: JsTransformerConfig, project_root: &[]u8, project_relative_path: &[]u8, data: &[]u8, options: JsTransformOptions, asset_url_path: (&[]u8)?): !TransformResult;
export fn getCacheKey(allocator: std.mem.Allocator, config: JsTransformerConfig, project_root: (&[]u8)?): ![]u8;
