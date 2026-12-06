// Type definitions for CP

export error ResolveError { MissingSpecifier, NoKnownConditions, InvalidPackageJson, OutOfMemory }

export class ResolveOptions {
    browser: bool,
    conditions: &[]&[]u8,
    require: bool,
    unsafe: bool,
}

export enum LegacyBrowserMode {
    Disabled,
    Enabled,
    Subpath
}

export class LegacyOptions {
    browser_mode: LegacyBrowserMode,
    browser_subpath: &[]u8,
    fields: &[]&[]u8,
}

export enum LegacyKind {
    NotFound,
    Path,
    FalseDisabled,
    BrowserObject
}

export class LegacyResult {
    kind: LegacyKind,
    path: []u8,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
}

export class ResolveResult {
    items: [][]u8,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
    fn len(): usize;
    fn get(idx: usize): (&[]u8)?;
}

export fn formatResolveError(alloc: std.mem.Allocator, is_condition_err: bool, pkg_name: &[]u8, specifier: &[]u8): ![]u8;
export fn toName(alloc: std.mem.Allocator, pkg_name: &[]u8, entry: &[]u8, is_legacy: bool): ![]u8;
export fn buildConditionSet(alloc: std.mem.Allocator, opts: ResolveOptions): !std.StringHashMap(void);
export fn appendUnique(alloc: std.mem.Allocator, out: &mut std.ArrayList([]u8), val: &[]u8): !void;
export fn loopTarget(alloc: std.mem.Allocator, val: std.json.Value, conditions: &std.StringHashMap(void), out: &mut std.ArrayList([]u8)): !bool;
export fn injectSubpath(alloc: std.mem.Allocator, items: [][]u8, sub: &[]u8): !void;
export fn walkMap(alloc: std.mem.Allocator, pkg_name: &[]u8, mapping: std.json.ObjectMap, entry: &[]u8, opts: ResolveOptions): !ResolveResult;
export fn getPkgName(pkg: std.json.ObjectMap): &[]u8;
export fn exportsValue(alloc: std.mem.Allocator, pkg_val: std.json.Value, entry: (&[]u8)?, opts: ResolveOptions): !ResolveResult?;
export fn importsValue(alloc: std.mem.Allocator, pkg_val: std.json.Value, entry: &[]u8, opts: ResolveOptions): !ResolveResult?;
export fn resolveValue(alloc: std.mem.Allocator, pkg_val: std.json.Value, entry: (&[]u8)?, opts: ResolveOptions): !ResolveResult?;
export fn normalizeLegacyPath(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn legacyValue(alloc: std.mem.Allocator, pkg_val: std.json.Value, opts: LegacyOptions): !LegacyResult;
export fn exports(alloc: std.mem.Allocator, pkg_json: &[]u8, entry: (&[]u8)?, opts: ResolveOptions): !ResolveResult?;
export fn imports(alloc: std.mem.Allocator, pkg_json: &[]u8, entry: &[]u8, opts: ResolveOptions): !ResolveResult?;
export fn resolve(alloc: std.mem.Allocator, pkg_json: &[]u8, entry: (&[]u8)?, opts: ResolveOptions): !ResolveResult?;
export fn legacy(alloc: std.mem.Allocator, pkg_json: &[]u8, opts: LegacyOptions): !LegacyResult;
