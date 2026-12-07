// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
export class Loader {
    name: &[]u8,
    ext: (&[]u8)?,
    match_fn: MatchFn?,
    load_fn: LoaderFn,
    fn matches(filepath: &[]u8): bool;
}

export class JoyConOptions {
    files: &[]&[]u8,
    cwd: (&[]u8)?,
    stop_dir: (&[]u8)?,
    package_key: (&[]u8)?,
    use_cache: bool,
}

export class NormalizedOptions {
    files: &[]&[]u8,
    cwd: []u8,
    stop_dir: []u8,
    package_key: (&[]u8)?,
    use_cache: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class LoadResult {
    path: ([]u8)?,
    data: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn pathExistsSync(filepath: &[]u8): bool;
export fn readFileSync(alloc: std.mem.Allocator, filepath: &[]u8): ![]u8;
export fn extractPackageKeyJson(alloc: std.mem.Allocator, raw_json: &[]u8, key: &[]u8): !([]u8)?;
export fn getRootPath(alloc: std.mem.Allocator, p: &[]u8): ![]u8;
export class JoyCon {
    allocator: std.mem.Allocator,
    options: JoyConOptions,
    exists_cache: std.StringHashMapUnmanaged(bool),
    package_json_cache: std.StringHashMapUnmanaged([]u8),
    load_cache: std.StringHashMapUnmanaged([]u8),
    loaders: std.ArrayListUnmanaged(Loader),
    fn init(allocator: std.mem.Allocator, options: JoyConOptions): JoyCon;
    fn deinit(_: auto);
    fn addLoader(_: auto, loader: Loader): !void;
    fn removeLoader(_: auto, name: &[]u8);
    fn findLoader(filepath: &[]u8): Loader?;
    fn clearCache(_: auto);
    fn normalizeOptions(override: JoyConOptions): !NormalizedOptions;
    fn recursivelyResolveSync(_: auto, cur_dir: &[]u8, opts: NormalizedOptions): !([]u8)?;
    fn resolveSync(_: auto, override: JoyConOptions): !([]u8)?;
    fn resolve(_: auto, override: JoyConOptions): !([]u8)?;
    fn loadSync(_: auto, override: JoyConOptions): !LoadResult;
    fn load(_: auto, override: JoyConOptions): !LoadResult;
}

