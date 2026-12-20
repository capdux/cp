// Type definitions for CP

import { cp_rolldown_version, cp_rolldown_bundle, cp_rolldown_free } from "./_rolldown.cp";
export error PluginPipelineError { OutOfMemory }

export class AliasEntry {
    find: &[]u8,
    replacement: &[]u8,
}

export fn resolveAliasPath(alloc: std.mem.Allocator, specifier: &[]u8, aliases: &[]AliasEntry): !([]u8)?;
export enum AssetQueryKind {
    None,
    Raw,
    Url,
    Inline
}

export class ParsedAssetQuery {
    base_path: &[]u8,
    kind: AssetQueryKind,
}

export fn parseAssetQuery(specifier: &[]u8): ParsedAssetQuery;
export fn guessAssetMimeType(path: &[]u8): &[]u8;
export fn transformAssetModule(alloc: std.mem.Allocator, kind: AssetQueryKind, path: &[]u8, content: &[]u8): ![]u8;
export class ManualChunkRule {
    chunk_name: &[]u8,
    pattern: &[]u8,
}

export fn assignManualChunk(module_id: &[]u8, rules: &[]ManualChunkRule): (&[]u8)?;
export class CssModuleEntry {
    module_id: []u8,
    css: []u8,
}

export class CssExtractCollector {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(CssModuleEntry),
    fn init(alloc: std.mem.Allocator): CssExtractCollector;
    fn deinit(_: auto);
    fn addCss(_: auto, module_id: &[]u8, css: &[]u8): !void;
    fn count(): usize;
    fn emitBundleCss(alloc: std.mem.Allocator): ![]u8;
}

export class RolldownPlugin {
    name: &[]u8,
    resolve_id_fn: ResolveIdFn?,
    load_fn: LoadFn?,
    transform_fn: TransformFn?,
    generate_bundle_fn: GenerateBundleFn?,
}

export class RolldownPluginPipeline {
    alloc: std.mem.Allocator,
    plugins: std.ArrayList(RolldownPlugin),
    aliases: std.ArrayList(AliasEntry),
    manual_chunks: std.ArrayList(ManualChunkRule),
    css: CssExtractCollector,
    fn init(alloc: std.mem.Allocator): RolldownPluginPipeline;
    fn deinit(_: auto);
    fn addPlugin(_: auto, plugin: RolldownPlugin): !void;
    fn addAlias(_: auto, find: &[]u8, replacement: &[]u8): !void;
    fn addManualChunk(_: auto, chunk_name: &[]u8, pattern: &[]u8): !void;
    fn runResolveId(alloc: std.mem.Allocator, source: &[]u8, importer: &[]u8): ![]u8;
    fn runLoad(alloc: std.mem.Allocator, id: &[]u8): ([]u8)?;
    fn runTransform(alloc: std.mem.Allocator, code: &[]u8, id: &[]u8): ![]u8;
    fn runGenerateBundle(alloc: std.mem.Allocator, chunk_name: &[]u8, code: &[]u8): ![]u8;
    fn resolveChunkName(module_id: &[]u8): (&[]u8)?;
}

export error RolldownError { BundleFailed, OutOfMemory }

export fn version(): &[]u8;
export fn bundle(alloc: std.mem.Allocator, config_json: &[]u8): ![]u8;
export fn bundleEntry(alloc: std.mem.Allocator, cwd: &[]u8, input: &[]u8, out_dir: &[]u8, minify: bool): ![]u8;
